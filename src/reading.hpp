#pragma once
#include "position.hpp"
#include <cwchar>
#include <string>

namespace xyz {
inline std::wstring formatReading(const Position& p,bool withHeading,bool clipboard) {
    wchar_t buffer[160];
    swprintf_s(buffer,clipboard?L"%.3f, %.3f, %.3f":L"X %.2f    Y %.2f    Z %.2f",p.x,p.y,p.z);
    std::wstring text=buffer;
    if(!withHeading) return text;
    if(!p.heading) return clipboard?L"":text+L"    H —";
    const double h=*p.heading;
    swprintf_s(buffer,clipboard?L", %.6f":L"    H %.3f rad",h==0.0?0.0:h);
    return text+buffer;
}
}
