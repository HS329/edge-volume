// Edge Volume - Windows 10/11 x64; no drivers or external runtime required.
// Build using build.cmd. --self-test never injects input or sets audio volume.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <atomic>
#include <algorithm>
#include <cmath>
#include <cwchar>
#include "resource.h"
#include "Startup.h"
using Microsoft::WRL::ComPtr;

namespace {
constexpr wchar_t Name[] = L"Edge Volume";
constexpr wchar_t Class[] = L"EdgeVolume.Window.8B749192";
constexpr wchar_t Id[] = L"Local\\EdgeVolume.8B749192";
enum Side : unsigned { Left=1, Right=2, Top=4, Bottom=8 };
constexpr unsigned Encode(unsigned mask, unsigned width, unsigned step, bool reversed, bool japanese=false) {
    return mask | (width<<4) | (step<<11) | (unsigned(reversed)<<18) | (unsigned(japanese)<<19);
}
constexpr unsigned Defaults = Encode(15,5,3,true);
unsigned Width(unsigned v) { return (v>>4)&127; }
unsigned StepPct(unsigned v) { return (v>>11)&127; }
bool Valid(unsigned v) { return (v>>20)==0 && Width(v)>=1 && Width(v)<=64 &&
                                  StepPct(v)>=1 && StepPct(v)<=100; }
std::atomic<unsigned> settings{Defaults};
bool IsJapanese() { return (settings.load(std::memory_order_relaxed)&(1u<<19))!=0; }
const wchar_t* Text(const wchar_t* en,const wchar_t* ja,bool japanese=IsJapanese()) {
    return japanese?ja:en;
}
bool DialogJapanese(HWND h) {
    return SendDlgItemMessageW(h,IDC_LANGUAGE,CB_GETCURSEL,0,0)==1;
}
void LocalizeDialog(HWND h) {
    bool ja=DialogJapanese(h);
    SetWindowTextW(h,Text(L"Edge Volume Settings",L"Edge Volume 設定",ja));
    struct Label {int id; const wchar_t* en; const wchar_t* ja;};
    constexpr Label labels[]{
        {IDC_INFO,L"Scroll at a monitor edge to adjust volume.",L"画面の端でホイールを回して音量を調整します。"},
        {IDC_EDGES_TITLE,L"Active edges",L"有効にする辺"},
        {IDC_TOP,L"Top",L"上"},{IDC_BOTTOM,L"Bottom",L"下"},{IDC_LEFT,L"Left",L"左"},{IDC_RIGHT,L"Right",L"右"},
        {IDC_WHEEL_TITLE,L"Wheel",L"ホイール操作"},
        {IDC_WIDTH_LABEL,L"Edge width",L"端から反応する幅"},
        {IDC_STEP_LABEL,L"Volume per notch",L"1 目盛りの音量変化"},
        {IDC_REVERSE,L"Reverse direction (scroll up to lower volume)",L"方向を反転する（上で音量を下げる）"},
        {IDC_STARTUP_TITLE,L"Startup",L"スタートアップ"},
        {IDC_STARTUP,L"Start when I sign in to Windows",L"Windows サインイン時に自動起動する"},
        {IDC_RESET,L"Reset defaults",L"初期値に戻す"},{IDOK,L"Save",L"保存"},{IDCANCEL,L"Cancel",L"キャンセル"}
    };
    for(auto& label:labels) SetDlgItemTextW(h,label.id,Text(label.en,label.ja,ja));
}
constexpr wchar_t RegKey[]=L"Software\\EdgeVolume";
void LoadSettings() {
    DWORD val=0, size=sizeof(val);
    if (RegGetValueW(HKEY_CURRENT_USER,RegKey,L"SettingsV1",RRF_RT_REG_DWORD,
                     nullptr,&val,&size)==ERROR_SUCCESS && Valid(val)) settings.store(val);
}
bool SaveSettings(unsigned val) {
    if (!Valid(val) || RegSetKeyValueW(HKEY_CURRENT_USER,RegKey,L"SettingsV1",
                 REG_DWORD,&val,sizeof(val))!=ERROR_SUCCESS) return false;
    settings.store(val);
    return true;
}
constexpr UINT OpenSettings=WM_APP+10;
bool showAtLaunch;
HWND settingsWnd;
constexpr UINT Tray = WM_APP + 1, Wheel = WM_APP + 2, Rehook = WM_APP + 3,
               Test = WM_APP + 4, Done = WM_APP + 5, HookStatus = WM_APP + 6;
constexpr UINT TimerHud = 1, TimerHook = 2, TimerTest = 3, TimerTray = 4;
constexpr UINT CmdPause = 101, CmdRefresh = 102, CmdExit = 103;
constexpr UINT TrayID = 1;
constexpr int Radius = 20;
HINSTANCE instance;
HWND window, popup;
DWORD hookTid;
HANDLE hookThread, started;
HHOOK hook;
std::atomic<bool> paused{false};
bool dry, hookOK, trayOK;
UINT taskbarCreated;
HICON icon;
int testEvents, testUp, testDown, testFail;
int shownLevel;
bool shownMute;
HMONITOR lastScreen;
DWORD lastWheel;
int remainder;

bool OnEdge(POINT p, const RECT& r) {
    const auto cfg=settings.load(std::memory_order_relaxed);
    const int e=static_cast<int>(Width(cfg));
    return p.x >= r.left && p.x < r.right && p.y >= r.top && p.y < r.bottom &&
       (((cfg&Left) && p.x < r.left+e) || ((cfg&Right) && p.x >= r.right-e) ||
        ((cfg&Top) && p.y < r.top+e) || ((cfg&Bottom) && p.y >= r.bottom-e));
}
int Ticks(int delta, int& partial) {
    partial += delta;
    const int t = partial / WHEEL_DELTA;
    partial %= WHEEL_DELTA;
    return t;
}
float NewLevel(float before, int ticks) {
    auto cfg=settings.load(std::memory_order_relaxed);
    float step=static_cast<float>(StepPct(cfg))/100.f;
    return std::clamp(before + ((cfg&(1u<<18)) ? -step : step)*static_cast<float>(ticks), 0.f, 1.f);
}
bool Adjust(int ticks, int& percent, bool& muted) {
    // Query the current output every time, including after hotplug or service restart.
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioEndpointVolume> volume;
    float before = 0.f;
    BOOL isMuted = FALSE;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&enumerator))) ||
        FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) ||
        FAILED(device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(volume.GetAddressOf()))) ||
        FAILED(volume->GetMasterVolumeLevelScalar(&before)) || !std::isfinite(before))
        return false;
    const float target = NewLevel(before, ticks);
    if (dry) {
        // Simulate the four edges and a corner with alternating physical wheel up/down.
        // Check the actual routed target and respect the endpoint's min/max.
        constexpr float Step=.03f;
        const float expected = testEvents % 2 == 0 ? std::max(0.f,before-Step) :
                                                     std::min(1.f,before+Step);
        if (std::abs(target-expected) > .00001f) testFail = 19;
    }
    if (!dry && before != target && FAILED(volume->SetMasterVolumeLevelScalar(target, nullptr)))
        return false;
    // A muted device stays muted. Do not blindly unmute speakers.
    volume->GetMute(&isMuted);
    muted = isMuted != FALSE;
    percent = static_cast<int>(std::lround(target * 100.f));
    return true;
}

// Dedicated hook thread: only identify wheel events near monitor edges, then enqueue.
// No audio, renderer, shell, file I/O, synthetic input or waiting inside the hook.
bool Route(WPARAM kind, POINT p, DWORD data) {
    if (kind != WM_MOUSEWHEEL || paused.load()) return false;
    int delta = static_cast<short>(HIWORD(data));
    if (!delta) return false;
    HMONITOR screen = MonitorFromPoint(p, MONITOR_DEFAULTTONULL);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!screen || !GetMonitorInfoW(screen, &mi) || !OnEdge(p, mi.rcMonitor)) return false;
    return PostMessageW(window, Wheel, static_cast<WPARAM>(delta),
                        reinterpret_cast<LPARAM>(screen)) != FALSE;
}
LRESULT CALLBACK MouseProc(int code, WPARAM event, LPARAM data) {
    if (code == HC_ACTION && !dry && event == WM_MOUSEWHEEL) {
        auto m = reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
        if (Route(event, m->pt, m->mouseData)) return 1;
    }
    return CallNextHookEx(nullptr, code, event, data);
}
bool Install() {
    HHOOK fresh = SetWindowsHookExW(WH_MOUSE_LL, MouseProc, instance, 0);
    if (!fresh) return false;
    if (hook) UnhookWindowsHookEx(hook);
    hook = fresh;
    return true;
}
bool LogicTests() {
    RECT r{-1800, -1080, 120, 0};
    if (!OnEdge({-1800,-500},r) || !OnEdge({-1796,-500},r) ||
        !OnEdge({115,-500},r) || !OnEdge({119,-500},r) ||
        !OnEdge({0,-1076},r) || !OnEdge({0,-5},r) ||
        !OnEdge({-1800,-1080},r) || !OnEdge({119,-1},r) ||
        OnEdge({-1795,-500},r) || OnEdge({114,-500},r) ||
        OnEdge({0,-1075},r) || OnEdge({0,-6},r) ||
        OnEdge({120,-500},r) || OnEdge({0,0},r) || OnEdge({-1801,-1},r))
        return false;
    settings.store(Encode(Top|Left,1,7,false));
    bool subset=OnEdge({-1800,-500},r) && !OnEdge({-1799,-500},r) && OnEdge({0,-1080},r) &&
                !OnEdge({0,-1079},r) && !OnEdge({119,-500},r) && !OnEdge({0,-1},r) &&
                std::abs(NewLevel(.5f,1)-.57f)<.00001f;
    settings.store(Encode(0,64,100,true));
    bool none=!OnEdge({-1800,-1080},r);
    settings.store(Defaults);
    if(!subset || !none || !Valid(Defaults) || Valid(Encode(1,65,3,true)) ||
       Valid(Encode(1,1,101,true)) || Valid(0)) return false;
    int rem = 0;
    return Ticks(30,rem) == 0 && Ticks(30,rem) == 0 && Ticks(60,rem) == 1 &&
           Ticks(-240,rem) == -2 && Ticks(-60,rem) == 0 && Ticks(60,rem) == 0 &&
           rem == 0 && NewLevel(.99f,-1) == 1.f && NewLevel(.01f,1) == 0.f &&
           std::abs(NewLevel(.5f,1) - .47f) < .00001f &&
           std::abs(NewLevel(.5f,-1) - .53f) < .00001f;
}
bool Simulate() {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY), &mi)) return false;
    auto r = mi.rcMonitor;
    LONG x = (r.left+r.right)/2, y = (r.top+r.bottom)/2;
    constexpr DWORD up = 120u << 16, down = 0xFF88u << 16;
    paused.store(true);
    if (Route(WM_MOUSEWHEEL,{r.left,y},up)) return false;
    paused.store(false);
    return !Route(WM_MOUSEWHEEL,{x,y},up) && !Route(WM_MOUSEHWHEEL,{r.left,y},down) &&
           !Route(WM_MOUSEWHEEL,{r.left,y},0) &&
           !Route(WM_MOUSEWHEEL,{r.left+5,y},up) && !Route(WM_MOUSEWHEEL,{r.right-6,y},down) &&
           !Route(WM_MOUSEWHEEL,{x,r.top+5},up) && !Route(WM_MOUSEWHEEL,{x,r.bottom-6},down) &&
           Route(WM_MOUSEWHEEL,{r.left+4,y},up) && Route(WM_MOUSEWHEEL,{r.right-5,y},down) &&
           Route(WM_MOUSEWHEEL,{x,r.top+4},up) && Route(WM_MOUSEWHEEL,{x,r.bottom-5},down) &&
           Route(WM_MOUSEWHEEL,{r.left,r.top},up);
}
DWORD WINAPI HookLoop(void*) {
    MSG m{};
    PeekMessageW(&m, nullptr, 0, 0, PM_NOREMOVE);
    hookOK = Install();
    SetEvent(started);
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == Rehook) {
            bool ok = Install();
            PostMessageW(window, HookStatus, ok, 0);
        } else if (m.message == Test && dry) {
            bool ok = Simulate();
            PostMessageW(window, Done, ok, 0);
        } else {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (hook) UnhookWindowsHookEx(hook);
    return 0;
}

// Nonactivating, click-through volume meter on the monitor under the wheel.
void DrawMeter(HDC target, int width, int height) {
    HDC dc = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target,width,height);
    auto old = SelectObject(dc,bitmap);
    int state = SaveDC(dc);
    auto scale = [=](int n) { return MulDiv(n,height,56); };
    HBRUSH b = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
    SelectObject(dc,b);
    SelectObject(dc,GetStockObject(NULL_PEN));
    RECT full{0,0,width,height};
    SetDCBrushColor(dc,RGB(21,39,53));
    FillRect(dc,&full,b);
    HFONT f = CreateFontW(-scale(17),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
                          DEFAULT_PITCH,L"Segoe UI");
    SelectObject(dc,f);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(245,249,253));
    if (shownLevel < 0) {
        DrawTextW(dc,Text(L"Cannot change volume",L"音量を変更できません"),-1,&full,DT_SINGLELINE|DT_VCENTER|DT_CENTER);
    } else {
        const int x = scale(20), w = width-scale(96), y = height/2;
        SetDCBrushColor(dc,RGB(62,82,97));
        RoundRect(dc,x,y-scale(4),x+w,y+scale(4),scale(8),scale(8));
        int fill = MulDiv(w,shownLevel,100);
        if (fill) {
            SetDCBrushColor(dc,shownMute ? RGB(146,162,177) : RGB(90,236,195));
            RoundRect(dc,x,y-scale(4),x+fill,y+scale(4),scale(8),scale(8));
        }
        wchar_t label[24];
        swprintf_s(label,shownMute ? L"× %d" : L"%d%%",shownLevel);
        RECT text{x+w+scale(4),0,width-scale(10),height};
        DrawTextW(dc,label,-1,&text,DT_SINGLELINE|DT_VCENTER|DT_CENTER);
    }
    BitBlt(target,0,0,width,height,dc,0,0,SRCCOPY);
    RestoreDC(dc,state);
    SelectObject(dc,old);
    DeleteObject(f);
    DeleteObject(bitmap);
    DeleteDC(dc);
}
LRESULT CALLBACK HudProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        RECT r{};
        HDC dc = BeginPaint(hwnd,&ps);
        GetClientRect(hwnd,&r);
        DrawMeter(dc,r.right,r.bottom);
        EndPaint(hwnd,&ps);
        return 0;
    }
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void Meter(HMONITOR screen, int percent, bool muted) {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(screen,&mi)) return;
    shownMute = muted;
    shownLevel = percent;
    auto r = mi.rcWork;
    int x = (r.left+r.right)/2;
    if (MonitorFromWindow(popup,MONITOR_DEFAULTTONULL) != screen) {
        ShowWindow(popup,SW_HIDE);
        SetWindowPos(popup,nullptr,x,r.top+1,1,1,SWP_NOACTIVATE|SWP_NOZORDER);
    }
    auto scale = [dpi=static_cast<int>(GetDpiForWindow(popup))](int n){return MulDiv(n,dpi,96);};
    int w = scale(246), h = scale(56);
    if (dry) return;
    SetWindowPos(popup,HWND_TOPMOST,x-w/2,r.bottom-h-scale(36),w,h,SWP_NOACTIVATE);
    HRGN region = CreateRoundRectRgn(0,0,w+1,h+1,scale(Radius),scale(Radius));
    if (region && !SetWindowRgn(popup,region,FALSE)) DeleteObject(region);
    InvalidateRect(popup,nullptr,FALSE);
    ShowWindow(popup,SW_SHOWNOACTIVATE);
    SetTimer(window,TimerHud,850,nullptr);
}
void Consume(int delta, HMONITOR screen) {
    if (paused.load()) return;
    DWORD now = GetTickCount();
    // Discard stale backlog rather than changing sound later than the input.
    if (!dry && now - static_cast<DWORD>(GetMessageTime()) > 750u) return;
    if (screen != lastScreen || now - lastWheel > 1000u) remainder = 0;
    lastScreen = screen;
    lastWheel = now;
    int ticks = Ticks(delta,remainder);
    if (!ticks) return;
    int percent = -1;
    bool muted = false;
    bool ok = Adjust(ticks,percent,muted);
    if (dry) {
        ++testEvents;
        if (ticks > 0) ++testUp;
        if (ticks < 0) ++testDown;
        if (!ok) testFail = 14;
    }
    Meter(screen,percent,muted);
}
bool TrayIcon(DWORD operation) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window;
    n.uID = TrayID;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    n.hIcon = icon;
    n.uCallbackMessage = Tray;
    wcscpy_s(n.szTip, paused.load() ? Text(L"Edge Volume: paused",L"Edge Volume ・ 一時停止中") :
                        hookOK ? Text(L"Edge Volume: scroll at an edge to change volume",L"Edge Volume ・ 画面の端で音量調整") :
                                 Text(L"Edge Volume: waiting to reconnect",L"Edge Volume ・ 再接続待ち"));
    return Shell_NotifyIconW(operation,&n) != FALSE;
}
void RegisterTray() {
    trayOK = TrayIcon(NIM_ADD) || TrayIcon(NIM_MODIFY);
    if (trayOK) KillTimer(window,TimerTray);
    else SetTimer(window,TimerTray,5000,nullptr);
}
void FillSettings(HWND h, unsigned v) {
    const int ids[]{IDC_LEFT,IDC_RIGHT,IDC_TOP,IDC_BOTTOM};
    for (unsigned i=0;i<4;i++)
        CheckDlgButton(h,ids[i],(v&(1u<<i))?BST_CHECKED:BST_UNCHECKED);
    SetDlgItemInt(h,IDC_WIDTH,Width(v),FALSE);
    SetDlgItemInt(h,IDC_STEP,StepPct(v),FALSE);
    CheckDlgButton(h,IDC_REVERSE,(v&(1u<<18))?BST_CHECKED:BST_UNCHECKED);
}
bool ReadNumber(HWND h,int id,int max,unsigned& out) {
    wchar_t buf[16]{};
    int n=GetDlgItemTextW(h,id,buf,16);
    unsigned v=0;
    if(n<1 || n>3) return false;
    for(int i=0;i<n;i++){
        if(buf[i]<L'0'||buf[i]>L'9') return false;
        v=v*10+static_cast<unsigned>(buf[i]-L'0');
    }
    if(v<1 || v>static_cast<unsigned>(max)) return false;
    out=v; return true;
}
// The startup checkbox reflects Windows, not a second preference in the registry.
auto startupLocation = Startup::CurrentLocation;
Startup::Location settingsLocation;
bool startupReadable, startupAtOpen, startupBlocked;
void ShowDialogHint(HWND h) {
    const bool ja=DialogJapanese(h);
    const wchar_t* hint=!startupReadable ? Text(L"Startup status unavailable. You can still save other settings.",L"自動起動の状態を確認できません。他の設定は保存できます。",ja) :
        startupBlocked ? Text(L"Windows has disabled Edge Volume under Startup apps.",L"自動起動は Windows の「スタートアップ アプリ」で無効になっています。",ja) :
        Text(L"Click Save to apply your changes.",L"保存するとすぐに反映されます。",ja);
    SetDlgItemTextW(h,IDC_STATUS,hint);
}
void ReadStartupControl(HWND h) {
    std::vector<Startup::Item> items; settingsLocation={};
    startupReadable=startupLocation(settingsLocation) && Startup::Inspect(settingsLocation,items);
    startupAtOpen=startupReadable && Startup::Active(items);
    startupBlocked=startupReadable && !startupAtOpen && !items.empty();
    CheckDlgButton(h,IDC_STARTUP,startupAtOpen?BST_CHECKED:BST_UNCHECKED);
    EnableWindow(GetDlgItem(h,IDC_STARTUP),startupReadable?TRUE:FALSE);
    ShowDialogHint(h);
}
INT_PTR CALLBACK SettingsProc(HWND h,UINT msg,WPARAM wp,LPARAM) {
    if(msg==WM_INITDIALOG) {
        settingsWnd=h;
        SendMessageW(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(icon));
        SendDlgItemMessageW(h,IDC_WIDTH,EM_SETLIMITTEXT,3,0);
        SendDlgItemMessageW(h,IDC_STEP,EM_SETLIMITTEXT,3,0);
        SendDlgItemMessageW(h,IDC_LANGUAGE,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"English"));
        SendDlgItemMessageW(h,IDC_LANGUAGE,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"日本語"));
        SendDlgItemMessageW(h,IDC_LANGUAGE,CB_SETCURSEL,IsJapanese()?1:0,0);
        LocalizeDialog(h);
        FillSettings(h,settings.load());
        ReadStartupControl(h);
        return TRUE;
    }
    if(msg==WM_CLOSE) { DestroyWindow(h); return TRUE; }
    if(msg==WM_NCDESTROY) { settingsWnd=nullptr; return FALSE; }
    if(msg!=WM_COMMAND) return FALSE;
    switch(LOWORD(wp)) {
    case IDC_LANGUAGE:
        if(HIWORD(wp)==CBN_SELCHANGE) { LocalizeDialog(h); ShowDialogHint(h); }
        return TRUE;
    case IDC_RESET: FillSettings(h,Defaults); return TRUE;
    case IDCANCEL: DestroyWindow(h); return TRUE;
    case IDOK: {
        unsigned width=0,step=0,mask=0;
        bool widthOK=ReadNumber(h,IDC_WIDTH,64,width);
        if(!widthOK || !ReadNumber(h,IDC_STEP,100,step)) {
            SetDlgItemTextW(h,IDC_STATUS,widthOK ? Text(L"Enter a volume step from 1 to 100%.",L"音量は 1 ～ 100 % で指定してください。",DialogJapanese(h)) :
                                                    Text(L"Enter an edge width from 1 to 64 px.",L"反応する幅は 1 ～ 64 px で指定してください。",DialogJapanese(h)));
            HWND bad=GetDlgItem(h,widthOK?IDC_STEP:IDC_WIDTH);
            SetFocus(bad); SendMessageW(bad,EM_SETSEL,0,-1); return TRUE;
        }
        const int ids[]{IDC_LEFT,IDC_RIGHT,IDC_TOP,IDC_BOTTOM};
        for(unsigned i=0;i<4;i++) if(IsDlgButtonChecked(h,ids[i])==BST_CHECKED) mask|=1u<<i;
        bool wantStartup=IsDlgButtonChecked(h,IDC_STARTUP)==BST_CHECKED;
        bool startupChanged=startupReadable && wantStartup!=startupAtOpen;
        if(startupChanged) {
            auto result=Startup::Set(settingsLocation,wantStartup);
            if(result!=Startup::Result::ok) {
                SetDlgItemTextW(h,IDC_STATUS,result==Startup::Result::windowsDisabled ?
                    Text(L"Enable Edge Volume in Windows Settings > Apps > Startup.",L"Windows 設定の「スタートアップ アプリ」で Edge Volume を有効にしてください。",DialogJapanese(h)) :
                    Text(L"Could not change startup. Settings were not saved.",L"自動起動を変更できませんでした。設定は保存されていません。",DialogJapanese(h)));
                return TRUE;
            }
            startupAtOpen=wantStartup;
        }
        if(!SaveSettings(Encode(mask,width,step,IsDlgButtonChecked(h,IDC_REVERSE)==BST_CHECKED,DialogJapanese(h)))) {
            if(startupChanged) {
                SetDlgItemTextW(h,IDC_STATUS,Text(L"Startup changed, but the other settings could not be saved.",L"自動起動を変更しましたが、ホイール設定を保存できませんでした。",DialogJapanese(h)));
                return TRUE;
            }
            SetDlgItemTextW(h,IDC_STATUS,Text(L"Could not save settings.",L"設定を保存できませんでした。",DialogJapanese(h))); return TRUE;
        }
        if(trayOK && !TrayIcon(NIM_MODIFY)) RegisterTray();
        remainder=0; lastScreen=nullptr;
        DestroyWindow(h); return TRUE;
    }
    }
    return FALSE;
}
void ShowSettingsWindow() {
    if(!settingsWnd) {
        HWND dlg=CreateDialogParamW(instance,MAKEINTRESOURCEW(IDD_SETTINGS),nullptr,SettingsProc,0);
        if(!dlg) { MessageBoxW(nullptr,Text(L"Could not open Settings.",L"設定画面を開けませんでした。"),Name,MB_OK|MB_ICONERROR); return; }
    }
    ShowWindow(settingsWnd,IsIconic(settingsWnd)?SW_RESTORE:SW_SHOW);
    SetForegroundWindow(settingsWnd);
}
void Menu() {
    POINT where{};
    GetCursorPos(&where);
    HMENU m = CreatePopupMenu();
    if (!m) return;
    AppendMenuW(m,MF_STRING|MF_GRAYED,0,L"Edge Volume");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,IDC_SETTINGS,Text(L"Settings…",L"設定…"));
    SetMenuDefaultItem(m,IDC_SETTINGS,FALSE);
    AppendMenuW(m,MF_STRING,CmdPause,paused.load() ? Text(L"Resume",L"再開") : Text(L"Pause",L"一時停止"));
    AppendMenuW(m,MF_STRING,CmdRefresh,Text(L"Reconnect wheel",L"ホイールを再接続"));
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,MF_STRING,CmdExit,Text(L"Exit",L"終了"));
    SetForegroundWindow(window);
    auto cmd = TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,
                              where.x,where.y,0,window,nullptr);
    PostMessageW(window,WM_NULL,0,0);
    DestroyMenu(m);
    if (cmd == IDC_SETTINGS) ShowSettingsWindow();
    else if (cmd == CmdPause) {
        paused.store(!paused.load());
        remainder = 0;
        TrayIcon(NIM_MODIFY);
        ShowWindow(popup,SW_HIDE);
        if (!paused.load()) PostThreadMessageW(hookTid,Rehook,0,0);
    } else if (cmd == CmdRefresh) PostThreadMessageW(hookTid,Rehook,0,0);
    else if (cmd == CmdExit) PostMessageW(window,WM_CLOSE,0,0);
}
LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (taskbarCreated && msg == taskbarCreated && window) {
        RegisterTray();
        return 0;
    }
    switch (msg) {
    case Tray:
        if (!dry && lp == WM_RBUTTONUP) Menu();
        if (!dry && lp == WM_LBUTTONUP) ShowSettingsWindow();
        return 0;
    case OpenSettings:
        if (!dry) ShowSettingsWindow();
        return 0;
    case Wheel:
        Consume(static_cast<int>(wp),reinterpret_cast<HMONITOR>(lp));
        return 0;
    case HookStatus:
        hookOK = wp != 0;
        if (!TrayIcon(NIM_MODIFY)) RegisterTray();
        return 0;
    case Done:
        if (dry) {
            if (!wp || testEvents != 5 || testUp != 3 || testDown != 2) testFail = 15;
            PostQuitMessage(testFail);
        }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
            PostThreadMessageW(hookTid,Rehook,0,0);
        return TRUE;
    case WM_DISPLAYCHANGE:
        PostThreadMessageW(hookTid,Rehook,0,0);
        return 0;
    case WM_TIMER:
        if (wp == TimerHud) {
            KillTimer(hwnd,TimerHud);
            ShowWindow(popup,SW_HIDE);
        } else if (wp == TimerHook) PostThreadMessageW(hookTid,Rehook,0,0);
        else if (wp == TimerTray) RegisterTray();
        else if (wp == TimerTest && dry) PostQuitMessage(16);
        return 0;
    case WM_CLOSE:
        PostQuitMessage(dry ? 17 : 0);
        return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int Run() {
    if (dry && !LogicTests()) return 10;
    if (!dry) LoadSettings();
    icon = static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,
                                      GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0));
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.hIcon = icon;
    wc.lpszClassName = Class;
    wc.lpfnWndProc = MainProc;
    if (!icon || !RegisterClassW(&wc)) return 11;
    window = CreateWindowExW(WS_EX_TOOLWINDOW,Class,Name,WS_POPUP,0,0,0,0,
                             nullptr,nullptr,instance,nullptr);
    wc.lpszClassName = L"EdgeVolume.Hud.8B749192";
    wc.lpfnWndProc = HudProc;
    if (!window || !RegisterClassW(&wc)) return 11;
    popup = CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,
                            wc.lpszClassName,nullptr,WS_POPUP,0,0,1,1,nullptr,nullptr,instance,nullptr);
    if (!popup) return 11;
    SetLayeredWindowAttributes(popup,0,246,LWA_ALPHA);
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    started = CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if (!started) return 12;
    hookThread = CreateThread(nullptr,0,HookLoop,nullptr,0,&hookTid);
    if (!hookThread || WaitForSingleObject(started,5000) != WAIT_OBJECT_0 || !hookOK)
        return 12;
    RegisterTray();
    if (showAtLaunch) PostMessageW(window,OpenSettings,0,0);
    if (!trayOK && dry) return 13;
    if (dry) {
        SetTimer(window,TimerTest,8000,nullptr);
        PostThreadMessageW(hookTid,Test,0,0);
    } else {
        // The OS may silently discard a low-level hook. Refresh it independently
        // of activity, in addition to immediately after sleep/display changes.
        SetTimer(window,TimerHook,60000,nullptr);
    }
    MSG msg{};
    BOOL got;
    while ((got = GetMessageW(&msg,nullptr,0,0)) > 0) {
        if (settingsWnd && IsDialogMessageW(settingsWnd,&msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return got == 0 ? static_cast<int>(msg.wParam) : 18;
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR args, int) {
    instance = inst;
    dry = (_wcsicmp(args,L"--self-test") == 0);
    if (_wcsicmp(args,L"--exit") == 0) {
        HWND h = FindWindowW(Class,Name);
        if (h) PostMessageW(h,WM_CLOSE,0,0);
        return 0;
    }
    showAtLaunch=(_wcsicmp(args,L"--settings")==0);
    if (!dry && !showAtLaunch && *args) return 1;
    HANDLE singleton = CreateMutexW(nullptr,FALSE,Id);
    DWORD error = GetLastError();
    if (!singleton) return 2;
    if (error == ERROR_ALREADY_EXISTS) {
        CloseHandle(singleton);
        if(dry) return 3;
        // A competing first launch may be between CreateMutex and CreateWindow.
        HWND h=nullptr;
        for(int i=0;i<50&&!h;i++) {
            h=FindWindowW(Class,Name); if(!h) Sleep(20);
        }
        if(!h) return 5;
        DWORD pid=0;
        GetWindowThreadProcessId(h,&pid);
        if(pid) AllowSetForegroundWindow(pid);
        return PostMessageW(h,OpenSettings,0,0)?0:5;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 4;
    int result = Run();
    paused.store(true);
    if (hookThread) {
        PostThreadMessageW(hookTid,WM_QUIT,0,0);
        WaitForSingleObject(hookThread,3000);
        CloseHandle(hookThread);
    }
    if (started) CloseHandle(started);
    if (trayOK) TrayIcon(NIM_DELETE);
    if (settingsWnd) DestroyWindow(settingsWnd);
    if (popup) DestroyWindow(popup);
    if (window) DestroyWindow(window);
    if (icon) DestroyIcon(icon);
    CoUninitialize();
    CloseHandle(singleton);
    if (result && !dry) MessageBoxW(nullptr,Text(L"Edge Volume could not start.",L"Edge Volume を開始できませんでした。"),Name,MB_OK|MB_ICONERROR);
    return result;
}

