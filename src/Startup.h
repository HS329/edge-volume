#pragma once
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <string>
#include <vector>

// Only manage per-user shortcuts that run this exact EXE with no arguments.
// Never resolve links (which may show UI), execute them or change other programs.
namespace Startup {
using Microsoft::WRL::ComPtr;
struct Location { std::wstring folder, exe; };
struct Item { std::wstring name; bool blocked; };
inline const wchar_t* ApprovalKey() {
    return L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\StartupFolder";
}
inline bool CurrentLocation(Location& loc) {
    PWSTR folder=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_Startup,0,nullptr,&folder))) return false;
    loc.folder=folder; CoTaskMemFree(folder);
    std::wstring exe(32768,L'\0');
    DWORD n=GetModuleFileNameW(nullptr,exe.data(),static_cast<DWORD>(exe.size()));
    if(!n || n>=exe.size()) return false;
    exe.resize(n); loc.exe=std::move(exe);
    return true;
}
inline std::wstring Child(const Location& loc,const std::wstring& name) {
    return loc.folder+L"\\"+name;
}
inline bool SamePath(const wchar_t* a,const wchar_t* b) {
    return CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL;
}
inline bool Ours(const std::wstring& path,const Location& loc) {
    ComPtr<IShellLinkW> link; ComPtr<IPersistFile> file;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link))) ||
       FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(),STGM_READ))) return false;
    std::vector<wchar_t> target(32768), expanded(32768);
    std::vector<wchar_t> args(32768);
    if(FAILED(link->GetPath(target.data(),static_cast<int>(target.size()),nullptr,SLGP_RAWPATH)) ||
       FAILED(link->GetArguments(args.data(),static_cast<int>(args.size()))) || args[0]!=L'\0' || !target[0]) return false;
    if(SamePath(target.data(),loc.exe.c_str())) return true;
    DWORD n=ExpandEnvironmentStringsW(target.data(),expanded.data(),static_cast<DWORD>(expanded.size()));
    return n && n<=expanded.size() && SamePath(expanded.data(),loc.exe.c_str());
}
// Do not re-enable an entry disabled by Task Manager behind the user's back.
// If Windows blocks a matching entry, keep it intact and point to Startup apps.
inline bool Approval(const std::wstring& name,bool& blocked) {
    blocked=false;
    BYTE bytes[64]{}; DWORD size=sizeof(bytes);
    auto e=RegGetValueW(HKEY_CURRENT_USER,ApprovalKey(),name.c_str(),RRF_RT_REG_BINARY,nullptr,bytes,&size);
    if(e==ERROR_FILE_NOT_FOUND || e==ERROR_PATH_NOT_FOUND) return true;
    if(e!=ERROR_SUCCESS || size<4) return false;
    DWORD state=0; CopyMemory(&state,bytes,sizeof(state));
    if(state!=2 && state!=3 && state!=6 && state!=7) return false;
    blocked=(state==3 || state==7); return true;
}
inline bool Inspect(const Location& loc,std::vector<Item>& items) {
    items.clear(); WIN32_FIND_DATAW d{};
    HANDLE h=FindFirstFileW(Child(loc,L"*.lnk").c_str(),&d);
    if(h==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_FILE_NOT_FOUND;
    bool ok=true;
    do {
        if(d.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if(!Ours(Child(loc,d.cFileName),loc)) continue;
        bool blocked=false;
        if(!Approval(d.cFileName,blocked)) { ok=false; break; }
        items.push_back({d.cFileName,blocked});
    } while(FindNextFileW(h,&d));
    DWORD e=GetLastError(); FindClose(h);
    return ok && e==ERROR_NO_MORE_FILES;
}
inline bool Active(const std::vector<Item>& items) {
    for(auto& i:items) if(!i.blocked) return true;
    return false;
}
enum class Result { ok, failure, windowsDisabled };
inline bool WriteLink(const Location& loc,const std::wstring& path) {
    ComPtr<IShellLinkW> link; ComPtr<IPersistFile> file;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link))) ||
       FAILED(link.As(&file)) || FAILED(link->SetPath(loc.exe.c_str()))) return false;
    const auto pos=loc.exe.find_last_of(L"\\/");
    if(pos!=std::wstring::npos && FAILED(link->SetWorkingDirectory(loc.exe.substr(0,pos).c_str()))) return false;
    if(FAILED(link->SetDescription(L"Start Edge Volume at sign-in")) ||
       FAILED(link->SetShowCmd(SW_SHOWNORMAL))) return false;
    return SUCCEEDED(file->Save(path.c_str(),TRUE));
}
inline Result Set(const Location& loc,bool enable) {
    std::vector<Item> items; if(!Inspect(loc,items)) return Result::failure;
    if(enable && !items.empty())
        return Active(items) ? Result::ok : Result::windowsDisabled;
    if(!enable) {
        for(auto& i:items) {
            const auto path=Child(loc,i.name);
            if(!Ours(path,loc) || !DeleteFileW(path.c_str())) return Result::failure;
        }
        return Result::ok;
    }
    // Reserve a fresh file; rename without overwrite after the shortcut is valid.
    GUID id{}; wchar_t gid[40]{};
    if(FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id,gid,40)) return Result::failure;
    const auto tmp=Child(loc,std::wstring(L".edge-volume-")+gid+L".tmp");
    HANDLE temp=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(temp==INVALID_HANDLE_VALUE) return Result::failure;
    CloseHandle(temp);
    bool saved=WriteLink(loc,tmp);
    bool moved=false;
    // Do not clobber similarly named foreign links, or reuse Windows-blocked names.
    for(unsigned n=1;saved && n<=99;++n) {
        auto name=n==1?std::wstring(L"Edge Volume.lnk"):L"Edge Volume ("+std::to_wstring(n)+L").lnk";
        bool blocked=false;
        if(!Approval(name,blocked)) break;
        if(blocked) continue;
        if(MoveFileExW(tmp.c_str(),Child(loc,name).c_str(),MOVEFILE_WRITE_THROUGH)) { moved=true; break; }
        auto e=GetLastError();
        if(e!=ERROR_ALREADY_EXISTS && e!=ERROR_FILE_EXISTS) break;
    }
    if(!moved) DeleteFileW(tmp.c_str());
    return moved?Result::ok:Result::failure;
}
} // namespace Startup
