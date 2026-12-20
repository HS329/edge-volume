// Exercise the production dialog using only a private registry key and temp folder.
#define wWinMain EdgeVolumeEntry
#include "../src/EdgeVolume.cpp"
#undef wWinMain
#include <string>
#include <cstdio>
namespace {
Startup::Location sandbox;
bool SandboxStartup(Startup::Location& out) { out=sandbox; return true; }
bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES; }
std::vector<Startup::Item> Entries() {
    std::vector<Startup::Item> r;
    if(!Startup::Inspect(sandbox,r)) r.push_back({L"<error>",true}); return r;
}
}
int main() {
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 1;
    wchar_t tempDir[MAX_PATH]{},me[MAX_PATH]{};
    if(!GetTempPathW(MAX_PATH,tempDir) || !GetModuleFileNameW(nullptr,me,MAX_PATH)) return 2;
    auto unique=std::wstring(L"EdgeVolume-Test-")+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    sandbox={std::wstring(tempDir)+unique,me};
    if(!CreateDirectoryW(sandbox.folder.c_str(),nullptr)) return 3;
    auto parent=HKEY_CURRENT_USER;
    auto name=std::wstring(L"Software\\")+unique;
    HKEY temp=nullptr; DWORD create=0;
    if(RegCreateKeyExW(parent,name.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_ALL_ACCESS,nullptr,&temp,&create)!=ERROR_SUCCESS ||
       create!=REG_CREATED_NEW_KEY) return 4;
    if(RegOverridePredefKey(HKEY_CURRENT_USER,temp)!=ERROR_SUCCESS) return 5;
    instance=GetModuleHandleW(nullptr);
    startupLocation=SandboxStartup;
    auto open=[] { return CreateDialogParamW(instance,MAKEINTRESOURCEW(IDD_SETTINGS),nullptr,SettingsProc,0); };
    auto click=[](HWND h,int id){SendMessageW(h,WM_COMMAND,id,0);};
    auto selectLanguage=[](HWND h,int i) {
        SendDlgItemMessageW(h,IDC_LANGUAGE,CB_SETCURSEL,i,0);
        SendMessageW(h,WM_COMMAND,MAKEWPARAM(IDC_LANGUAGE,CBN_SELCHANGE),reinterpret_cast<LPARAM>(GetDlgItem(h,IDC_LANGUAGE)));
    };
    auto dlgText=[](HWND h,int id=0) {
        wchar_t text[256]{};
        if(id) GetDlgItemTextW(h,id,text,256); else GetWindowTextW(h,text,256);
        return std::wstring(text);
    };
    const auto foreign=Startup::Child(sandbox,L"Edge Volume.lnk");
    const auto chosen=Startup::Child(sandbox,L"Edge Volume (2).lnk");
    const auto legacy=Startup::Child(sandbox,L"Previously named shortcut.lnk");
    int result=[&]() {
        if(!LogicTests()) return 6;
        auto h=open(); if(!h) return 7;
        if(!IsWindowEnabled(GetDlgItem(h,IDC_STARTUP)) || IsDlgButtonChecked(h,IDC_STARTUP)!=BST_UNCHECKED ||
           IsDlgButtonChecked(h,IDC_REVERSE)!=BST_CHECKED ||
           GetDlgItemInt(h,IDC_WIDTH,nullptr,FALSE)!=5 || GetDlgItemInt(h,IDC_STEP,nullptr,FALSE)!=3) return 8;
        for(auto id:{IDC_LEFT,IDC_RIGHT,IDC_TOP,IDC_BOTTOM})
            if(IsDlgButtonChecked(h,id)!=BST_CHECKED) return 9;
        if(DialogJapanese(h) || dlgText(h)!=L"Edge Volume Settings" || dlgText(h,IDOK)!=L"Save") return 30;
        selectLanguage(h,1);
        if(!DialogJapanese(h) || dlgText(h)!=L"Edge Volume 設定" || dlgText(h,IDCANCEL)!=L"キャンセル") return 31;
        SetDlgItemInt(h,IDC_WIDTH,65,FALSE); click(h,IDOK);
        if(!IsWindow(h) || dlgText(h,IDC_STATUS).find(L"反応する幅")==std::wstring::npos) return 32;
        click(h,IDCANCEL);
        h=open(); if(DialogJapanese(h) || IsJapanese() || dlgText(h,IDC_STARTUP)!=L"Start when I sign in to Windows") return 33;
        selectLanguage(h,1); click(h,IDOK);
        if(IsWindow(h) || !IsJapanese() || !Entries().empty()) return 34;
        settings.store(Defaults); LoadSettings();
        h=open();
        if(!IsJapanese() || !DialogJapanese(h) || dlgText(h,IDC_RIGHT)!=L"右" ||
           GetDlgItemInt(h,IDC_WIDTH,nullptr,FALSE)!=5 || GetDlgItemInt(h,IDC_STEP,nullptr,FALSE)!=3) return 35;
        click(h,IDC_RESET);
        if(!DialogJapanese(h)) return 36;
        selectLanguage(h,0);
        if(dlgText(h,IDC_WHEEL_TITLE)!=L"Wheel" || dlgText(h,IDC_STARTUP_TITLE)!=L"Startup") return 37;
        SetDlgItemInt(h,IDC_STEP,101,FALSE); click(h,IDOK);
        if(dlgText(h,IDC_STATUS).find(L"volume step")==std::wstring::npos) return 38;
        SetDlgItemInt(h,IDC_STEP,3,FALSE); click(h,IDOK);
        settings.store(Encode(15,5,3,true,true)); LoadSettings();
        h=open(); if(IsJapanese() || dlgText(h,IDC_RESET)!=L"Reset defaults") return 39;
        CheckDlgButton(h,IDC_TOP,BST_UNCHECKED); CheckDlgButton(h,IDC_RIGHT,BST_UNCHECKED);
        CheckDlgButton(h,IDC_REVERSE,BST_UNCHECKED);
        SetDlgItemInt(h,IDC_WIDTH,26,FALSE); SetDlgItemInt(h,IDC_STEP,11,FALSE);
        click(h,IDOK);
        if(IsWindow(h)||settings.load()!=Encode(Left|Bottom,26,11,false)) return 10;
        settings.store(Defaults); LoadSettings();
        if(settings.load()!=Encode(Left|Bottom,26,11,false)) return 11;
        h=open(); if(!h || IsDlgButtonChecked(h,IDC_TOP)!=BST_UNCHECKED || GetDlgItemInt(h,IDC_STEP,nullptr,FALSE)!=11) return 12;
        CheckDlgButton(h,IDC_STARTUP,BST_CHECKED);
        SetDlgItemInt(h,IDC_WIDTH,65,FALSE); click(h,IDOK);
        if(!IsWindow(h) || settings.load()!=Encode(Left|Bottom,26,11,false) || !Entries().empty()) return 13;
        click(h,IDC_RESET); if(GetDlgItemInt(h,IDC_WIDTH,nullptr,FALSE)!=5) return 14;
        click(h,IDCANCEL); if(IsWindow(h) || !Entries().empty()) return 15;
        settings.store(Defaults); LoadSettings();
        if(settings.load()!=Encode(Left|Bottom,26,11,false)) return 16;
        // Name collision: another program already owns the conventional filename.
        wchar_t sys[MAX_PATH]{}; GetSystemDirectoryW(sys,MAX_PATH);
        Startup::Location other{sandbox.folder,std::wstring(sys)+L"\\notepad.exe"};
        if(!Startup::WriteLink(other,foreign)) return 17;
        h=open(); CheckDlgButton(h,IDC_STARTUP,BST_CHECKED); click(h,IDOK);
        if(IsWindow(h) || !Startup::Ours(foreign,other) || !Startup::Ours(chosen,sandbox) || Entries().size()!=1) return 18;
        // Adopt a matching, previously renamed legacy shortcut instead of duplicating it.
        if(!MoveFileW(chosen.c_str(),legacy.c_str())) return 19;
        h=open(); if(IsDlgButtonChecked(h,IDC_STARTUP)!=BST_CHECKED) return 20;
        selectLanguage(h,1);
        click(h,IDC_RESET); if(IsDlgButtonChecked(h,IDC_STARTUP)!=BST_CHECKED || !DialogJapanese(h)) return 21;
        click(h,IDOK);
        if(IsWindow(h) || Entries().size()!=1 || !Exists(legacy) || Exists(chosen)) return 22;
        h=open(); CheckDlgButton(h,IDC_STARTUP,BST_UNCHECKED); click(h,IDCANCEL);
        if(Entries().size()!=1) return 23;
        h=open(); CheckDlgButton(h,IDC_STARTUP,BST_UNCHECKED); click(h,IDOK);
        if(IsWindow(h) || !Entries().empty() || !Startup::Ours(foreign,other)) return 24;
        // Respect a separate Windows Startup Apps block; never turn it on indirectly.
        if(!Startup::WriteLink(sandbox,legacy)) return 25;
        BYTE block[12]{3};
        if(RegSetKeyValueW(HKEY_CURRENT_USER,Startup::ApprovalKey(),L"Previously named shortcut.lnk",
                           REG_BINARY,block,sizeof(block))!=ERROR_SUCCESS) return 26;
        h=open();
        if(IsDlgButtonChecked(h,IDC_STARTUP)!=BST_UNCHECKED) return 27;
        CheckDlgButton(h,IDC_STARTUP,BST_CHECKED); click(h,IDOK);
        if(!IsWindow(h) || Entries().size()!=1 || Startup::Active(Entries()) || Exists(chosen)) return 28;
        click(h,IDCANCEL);
        return 0;
    }();
    if(settingsWnd) DestroyWindow(settingsWnd);
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr); RegCloseKey(temp);
    RegDeleteTreeW(parent,name.c_str());
    for(auto& f:{foreign,chosen,legacy}) DeleteFileW(f.c_str());
    if(!RemoveDirectoryW(sandbox.folder.c_str()) && result==0) result=29;
    CoUninitialize();
    printf("Settings and Startup folder tests: %s (%d)\n",result?"FAIL":"PASS",result);
    return result;
}
