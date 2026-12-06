#pragma once
#include <windows.h>
#include <cwchar>

namespace xyz {
inline UINT parseHudKey(const wchar_t* name) {
    if (!_wcsicmp(name,L"Off")) return 0;
    if (!_wcsicmp(name,L"Period") || !wcscmp(name,L".")) return VK_OEM_PERIOD;
    if ((name[0]==L'F' || name[0]==L'f') && name[1]>=L'1' && name[1]<=L'9') {
        wchar_t* end=nullptr;
        long index=wcstol(name+1,&end,10);
        if (!*end && index<=24) return VK_F1+static_cast<UINT>(index-1);
    }
    if (name[0]>=L'A' && name[0]<=L'Z' && !name[1]) return name[0];
    if (name[0]>=L'a' && name[0]<=L'z' && !name[1]) return name[0]-L'a'+L'A';
    if (name[0]>=L'0' && name[0]<=L'9') {
        wchar_t* end=nullptr;
        int base=(name[0]==L'0' && (name[1]==L'x' || name[1]==L'X')) ? 16 : 10;
        unsigned long code=wcstoul(name,&end,base);
        if (!*end && code<=254) return static_cast<UINT>(code);
    }
    return VK_OEM_PERIOD;
}
}
