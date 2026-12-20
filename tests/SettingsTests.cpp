// Tests exercise the production dialog without touching volume or real preferences.
#define wWinMain EdgeVolumeEntry
#include "../src/EdgeVolume.cpp"
#undef wWinMain
#include <string>
#include <cstdio>
int main() {
    auto parent=HKEY_CURRENT_USER;
    auto name=std::wstring(L"Software\\EdgeVolume-Test-")+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
    HKEY temp=nullptr; DWORD create=0;
    if(RegCreateKeyExW(parent,name.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_ALL_ACCESS,nullptr,&temp,&create)!=ERROR_SUCCESS ||
       create!=REG_CREATED_NEW_KEY) return 1;
    if(RegOverridePredefKey(HKEY_CURRENT_USER,temp)!=ERROR_SUCCESS) return 2;
    instance=GetModuleHandleW(nullptr);
    auto open=[] { return CreateDialogParamW(instance,MAKEINTRESOURCEW(IDD_SETTINGS),nullptr,SettingsProc,0); };
    int result=[&]() {
        if(!LogicTests()) return 3;
        auto h=open(); if(!h) return 4;
        if(IsDlgButtonChecked(h,IDC_REVERSE)!=BST_CHECKED ||
           GetDlgItemInt(h,IDC_WIDTH,nullptr,FALSE)!=5 || GetDlgItemInt(h,IDC_STEP,nullptr,FALSE)!=3) return 5;
        for(auto id:{IDC_LEFT,IDC_RIGHT,IDC_TOP,IDC_BOTTOM})
            if(IsDlgButtonChecked(h,id)!=BST_CHECKED) return 6;
        CheckDlgButton(h,IDC_TOP,BST_UNCHECKED); CheckDlgButton(h,IDC_RIGHT,BST_UNCHECKED);
        CheckDlgButton(h,IDC_REVERSE,BST_UNCHECKED);
        SetDlgItemInt(h,IDC_WIDTH,26,FALSE); SetDlgItemInt(h,IDC_STEP,11,FALSE);
        SendMessageW(h,WM_COMMAND,IDOK,0);
        if(IsWindow(h)||settings.load()!=Encode(Left|Bottom,26,11,false)) return 7;
        settings.store(Defaults); LoadSettings();
        if(settings.load()!=Encode(Left|Bottom,26,11,false)) return 8;
        h=open(); if(!h || IsDlgButtonChecked(h,IDC_TOP)!=BST_UNCHECKED || GetDlgItemInt(h,IDC_STEP,nullptr,FALSE)!=11) return 9;
        SetDlgItemInt(h,IDC_WIDTH,65,FALSE); SendMessageW(h,WM_COMMAND,IDOK,0);
        if(!IsWindow(h) || settings.load()!=Encode(Left|Bottom,26,11,false)) return 10;
        SendMessageW(h,WM_COMMAND,IDC_RESET,0);
        if(GetDlgItemInt(h,IDC_WIDTH,nullptr,FALSE)!=5) return 11;
        SendMessageW(h,WM_COMMAND,IDCANCEL,0); if(IsWindow(h)) return 12;
        settings.store(Defaults); LoadSettings();
        if(settings.load()!=Encode(Left|Bottom,26,11,false)) return 13;
        return 0;
    }();
    if(settingsWnd) DestroyWindow(settingsWnd);
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);
    RegCloseKey(temp);
    RegDeleteTreeW(parent,name.c_str());
    puts(result==0?"Edge Volume settings test: PASS":"Edge Volume settings test: FAIL");
    return result;
}