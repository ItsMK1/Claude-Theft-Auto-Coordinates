#include "../src/position.hpp"
#include "../src/hotkey.hpp"
#include "../src/reading.hpp"
#include "../src/startup.hpp"
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cstring>

// In image mode, only the test process maps the supplied cache file. The
// title never runs. Seed its otherwise empty player slot with a local fixture.
int wmain(int argc,wchar_t** argv) {
    if(argc==2 && !wcscmp(argv[1],L"--startup")) {
        std::wstring scratch=L"Software\\CTAC-Startup-Test-"+std::to_wstring(GetCurrentProcessId());
        HKEY account=nullptr;
        DWORD disposition=0;
        if(RegCreateKeyExW(HKEY_CURRENT_USER,scratch.c_str(),0,nullptr,0,KEY_ALL_ACCESS,nullptr,&account,&disposition)!=ERROR_SUCCESS) return 20;
        if(disposition!=REG_CREATED_NEW_KEY) {RegCloseKey(account);return 21;}
        const std::wstring app=L"C:\\XYZ test folder\\Coordinates.exe";
        wchar_t stored[261]{};
        DWORD bytes=sizeof(stored);
        bool ok=!xyz::startup::registered(app,account) && xyz::startup::configure(app,true,account)==ERROR_SUCCESS &&
            xyz::startup::registered(app,account) &&
            RegGetValueW(account,xyz::startup::key,xyz::startup::name,RRF_RT_REG_SZ,nullptr,stored,&bytes)==ERROR_SUCCESS &&
            stored==L"\""+app+L"\" --watch" && xyz::startup::configure(app,false,account)==ERROR_SUCCESS &&
            !xyz::startup::registered(app,account);
        RegCloseKey(account);
        if(RegDeleteTreeW(HKEY_CURRENT_USER,scratch.c_str())!=ERROR_SUCCESS || !ok) return 22;
        puts("Opt-in sign-in registration, quoted paths and removal passed in a disposable test key.");
        return 0;
    }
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
        if(status==xyz::Status::Ready) wprintf(L"   %ls",xyz::formatReading(p,true,false).c_str());
        puts("");
        return status==xyz::Status::Ready?0:1;
    }
    if(xyz::hasSupportedImage(GetCurrentProcessId())) return 15;
    auto module=LoadLibraryExW(argv[2],nullptr,DONT_RESOLVE_DLL_REFERENCES);
    if(!module) return 3;
    reader.attach(GetCurrentProcessId());
    auto status=reader.sample(p);
    bool detected=xyz::hasSupportedImage(GetCurrentProcessId());
    if(wcscmp(argv[1],L"--unsupported")==0) return !detected && status==xyz::Status::Unsupported?0:4;
    if(!detected) return 16;
    if(wcscmp(argv[1],L"--image") || status!=xyz::Status::NoPlayer) return 5;
    alignas(16) BYTE ped[0xa0]{};
    float identity=1.f,translation[]{0.5f,-1.25f,3.75f};
    int16_t sectors[]{-67,89};
    for(int i=0;i<3;++i) memcpy(ped+0x40+20*i,&identity,4);
    memcpy(ped+0x70,translation,sizeof(translation));
    memcpy(ped+0x7c,sectors,sizeof(sectors));
    auto slot=reinterpret_cast<BYTE**>(reinterpret_cast<BYTE*>(module)+0x0ab56e38);
    *slot=ped;
    if(reader.sample(p)!=xyz::Status::Ready || p.x!=-2143.5f || p.y!=2846.75f || p.z!=3.75f) return 6;
    struct Direction {float rightY,forwardY,radians;};
    for(auto dir:{Direction{0,1,0},Direction{1,0,1.5707963f},Direction{0,-1,3.1415927f},Direction{-1,0,4.712389f}}) {
        float right[]{dir.forwardY,dir.rightY,0},forward[]{-dir.rightY,dir.forwardY,0};
        memcpy(ped+0x40,right,sizeof(right));memcpy(ped+0x50,forward,sizeof(forward));
        if(reader.sample(p)!=xyz::Status::Ready || !p.heading || std::abs(*p.heading-dir.radians)>0.000001) return 10;
    }
    if(xyz::formatReading(p,false,true)!=L"-2143.500, 2846.750, 3.750" ||
       xyz::formatReading(p,true,true)!=L"-2143.500, 2846.750, 3.750, 4.712389") return 11;
    // A banked basis distinguishes the native right.y input from -forward.x.
    float banked[][4]={{0,0.6f,0.8f,0},{-1,0,0,0},{0,-0.8f,0.6f,0}};
    // Rotate this basis about world Z so both atan2 arguments are nonzero.
    for(auto& row:banked) {
        const float x=row[0],y=row[1];
        row[0]=0.8f*x-0.6f*y; row[1]=0.6f*x+0.8f*y;
    }
    memcpy(ped+0x40,banked,sizeof(banked));
    if(reader.sample(p)!=xyz::Status::Ready || !p.heading || std::abs(*p.heading-2.4668517)>0.00001) return 12;
    auto base=reinterpret_cast<BYTE*>(module);
    alignas(16) BYTE parent[0x60]{},component[0x8a0]{},pools[0x480]{};
    uint16_t indices[0x48]{};
    auto put=[](BYTE* dst,auto value){memcpy(dst,&value,sizeof(value));};
    ped[0x30]=3; put(ped+0x9c,uint32_t{0x60000});
    put(base+0xabbeed8,indices);put(base+0xabbeee8,pools);put(pools+0x470,component);
    component[0x10]=0x20; put(component+0x898,parent);
    put(parent+0x44,1.f); put(parent+0x54,0.f);
    if(reader.sample(p)!=xyz::Status::Ready || !p.heading || std::abs(*p.heading-1.5707963)>0.000001 || p.x!=-2143.5f) return 13;
    put(component+0x898,uintptr_t{1});
    if(reader.sample(p)!=xyz::Status::Ready || p.heading || !xyz::formatReading(p,true,true).empty()) return 14;
    memset(ped+0x40,0,16);
    if(reader.sample(p)!=xyz::Status::NoPlayer) return 7;
    *slot=nullptr;
    if(reader.sample(p)!=xyz::Status::NoPlayer) return 8;
    reader.close();FreeLibrary(module);
    puts("Passed XYZ, native cardinal and tilted headings, seated heading, clipboard formats and invalid/loading states.");
    return 0;
}
