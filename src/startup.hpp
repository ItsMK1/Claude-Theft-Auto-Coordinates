#pragma once
#include <windows.h>
#include <string>

namespace xyz::startup {
inline constexpr wchar_t key[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t name[]=L"Claude Theft Auto Coordinates";
inline std::wstring command(const std::wstring& exe) {return L"\""+exe+L"\" --watch";}

inline bool registered(const std::wstring& exe,HKEY account=HKEY_CURRENT_USER) {
    wchar_t value[261]{};
    DWORD bytes=sizeof(value);
    return RegGetValueW(account,key,name,RRF_RT_REG_SZ,nullptr,value,&bytes)==ERROR_SUCCESS &&
        _wcsicmp(value,command(exe).c_str())==0;
}
inline LSTATUS configure(const std::wstring& exe,bool enable,HKEY account=HKEY_CURRENT_USER) {
    if(!enable) {
        if(!registered(exe,account)) return ERROR_SUCCESS;
        auto result=RegDeleteKeyValueW(account,key,name);
        return result==ERROR_FILE_NOT_FOUND?ERROR_SUCCESS:result;
    }
    auto value=command(exe);
    if(value.size()>=260) return ERROR_FILENAME_EXCED_RANGE;
    return RegSetKeyValueW(account,key,name,REG_SZ,value.c_str(),
        static_cast<DWORD>((value.size()+1)*sizeof(wchar_t)));
}
}
