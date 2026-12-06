#include "../src/position.hpp"
#include "../src/hotkey.hpp"
#include <cstdio>
#include <cwchar>
#include <cstring>

// In image mode, only the test process maps the supplied cache file. The
// title never runs. Seed its otherwise empty player slot with a local fixture.
int wmain(int argc,wchar_t** argv) {
    if(argc==2 && !wcscmp(argv[1],L"--hotkeys")) {
        struct Case { const wchar_t* name; UINT expected; };
        const Case cases[]={{L"Period",VK_OEM_PERIOD},{L".",VK_OEM_PERIOD},{L"f10",VK_F10},
            {L"F24",VK_F24},{L"z",'Z'},{L"Off",0},{L"0",0},{L"0xBE",VK_OEM_PERIOD},
            {L"121",VK_F10},{L"",VK_OEM_PERIOD},{L"F25",VK_OEM_PERIOD},{L"0xFF",VK_OEM_PERIOD}};
        for(const auto& c:cases) if(xyz::parseHudKey(c.name)!=c.expected) return 9;
        puts("Hotkey configuration checks passed.");
        return 0;
    }
    if(argc!=3) return 2;
    xyz::Reader reader;
    xyz::Position p{};
    if(wcscmp(argv[1],L"--pid")==0) {
        reader.attach(wcstoul(argv[2],nullptr,10));
        auto status=reader.sample(p);
        wprintf(L"%ls",xyz::description(status));
        if(status==xyz::Status::Ready) wprintf(L"   %.3f, %.3f, %.3f",p.x,p.y,p.z);
        puts("");
        return status==xyz::Status::Ready?0:1;
    }
    auto module=LoadLibraryExW(argv[2],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    if(!module) return 3;
    reader.attach(GetCurrentProcessId());
    auto status=reader.sample(p);
    if(wcscmp(argv[1],L"--unsupported")==0) return status==xyz::Status::Unsupported?0:4;
    if(wcscmp(argv[1],L"--image") || status!=xyz::Status::NoPlayer) return 5;
    alignas(16) BYTE ped[0x80]{};
    float identity=1.f,translation[]{0.5f,-1.25f,3.75f};
    int16_t sectors[]{-67,89};
    for(int i=0;i<3;++i) memcpy(ped+0x40+20*i,&identity,4);
    memcpy(ped+0x70,translation,sizeof(translation));
    memcpy(ped+0x7c,sectors,sizeof(sectors));
    auto slot=reinterpret_cast<BYTE**>(reinterpret_cast<BYTE*>(module)+0x0ab56e38);
    *slot=ped;
    if(reader.sample(p)!=xyz::Status::Ready || p.x!=-2143.5f || p.y!=2846.75f || p.z!=3.75f) return 6;
    memset(ped+0x40,0,16);
    if(reader.sample(p)!=xyz::Status::NoPlayer) return 7;
    *slot=nullptr;
    if(reader.sample(p)!=xyz::Status::NoPlayer) return 8;
    reader.close();FreeLibrary(module);
    puts("Verified title identity, loading state, signed-sector XYZ, invalid transform and player removal.");
    return 0;
}
