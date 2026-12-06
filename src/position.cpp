#include "position.hpp"
#include <tlhelp32.h>
#include <array>
#include <cmath>
#include <cstring>

namespace xyz {
namespace {
// Scarlett 1.0.2.1: PE timestamp, mapped image size, CodeView GUID/age and
// local-player getter all agree in the three launchers' cached images.
constexpr DWORD stamp=0x6af783d4, imageSize=0x0b06d000, getterRva=0x004b0330;
constexpr BYTE codeView[]{0x52,0x53,0x44,0x53,0xba,0x12,0x69,0x2a,0x4f,0xeb,0x7f,0x42,
    0x4c,0x4c,0x44,0x20,0x50,0x44,0x42,0x2e,1,0,0,0};
constexpr BYTE getter[]{0x84,0xc9,0x75,8,0x48,0x8b,5,0xfd,0x6a,0x6a,0x0a,0xc3};
constexpr DWORD pedSlot=getterRva+11+0x0a6a6afd;
static_assert(pedSlot==0x0ab56e38);
template<class T> bool read(HANDLE process,uintptr_t where,T& value) {
    SIZE_T count=0;
    return ReadProcessMemory(process,reinterpret_cast<const void*>(where),&value,sizeof(value),&count) && count==sizeof(value);
}
template<class T> T unpack(const BYTE* bytes) {
    T value;
    std::memcpy(&value,bytes,sizeof(value));
    return value;
}
bool inside(DWORD rva,DWORD bytes,DWORD size) {return rva && rva<=size && bytes<=size-rva;}
enum class Match { Other, Title, Supported };
// GET_ENTITY_HEADING on Scarlett 1.0.2.1 resolves a seated ped's reference
// transform before reading its basis. XYZ always comes from the ped itself.
bool headingBasis(HANDLE process,uintptr_t image,const BYTE* entity,float& rightY,float& forwardY) {
    if(entity[0x30]!=3) return true;
    const auto id=unpack<uint32_t>(entity+0x9c);
    if((id&0x3e0000)!=0x60000) return true;
    uint32_t stride{};
    uintptr_t indices{},pools{};
    if(!read(process,image+0xabbeecc,stride) || !read(process,image+0xabbeed8,indices) || !indices) return false;
    const uint32_t index=(id&0x1ffff)*stride+0x47;
    uint16_t slot{};
    if(!read(process,indices+sizeof(slot)*uintptr_t(index),slot)) return false;
    if(slot==0xffff) return true;
    struct Pool { uintptr_t base,stride; } pool{};
    if(!read(process,image+0xabbeee8,pools) || !pools || !read(process,pools+0x470,pool) || !pool.base) return false;
    const uintptr_t component=pool.base+slot*pool.stride;
    BYTE flags{};
    if(!read(process,component+0x10,flags)) return false;
    if(!(flags&0x20)) return true;
    uintptr_t seated{};
    if(!read(process,component+0x898,seated)) return false;
    if(!seated) return true;
    float rows[5]{};
    if(!read(process,seated+0x44,rows)) return false;
    rightY=rows[0];
    forwardY=rows[4];
    return true;
}
Match identify(HANDLE process,uintptr_t base,DWORD size) {
    IMAGE_DOS_HEADER dos{};
    if(!read(process,base,dos) || dos.e_magic!=IMAGE_DOS_SIGNATURE || dos.e_lfanew<=0 ||
       !inside(dos.e_lfanew,sizeof(IMAGE_NT_HEADERS64),size)) return Match::Other;
    IMAGE_NT_HEADERS64 nt{};
    if(!read(process,base+dos.e_lfanew,nt) || nt.Signature!=IMAGE_NT_SIGNATURE ||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC || nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64 ||
       nt.OptionalHeader.NumberOfRvaAndSizes<=IMAGE_DIRECTORY_ENTRY_DEBUG) return Match::Other;
    const auto dir=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if(!inside(dir.VirtualAddress,dir.Size,size) || dir.Size>65536) return Match::Other;
    for(DWORD off=0;off+sizeof(IMAGE_DEBUG_DIRECTORY)<=dir.Size;off+=sizeof(IMAGE_DEBUG_DIRECTORY)) {
        IMAGE_DEBUG_DIRECTORY entry{};
        if(!read(process,base+dir.VirtualAddress+off,entry) || entry.Type!=IMAGE_DEBUG_TYPE_CODEVIEW ||
           entry.SizeOfData<25 || entry.SizeOfData>4096 || !inside(entry.AddressOfRawData,entry.SizeOfData,size)) continue;
        char record[4096]{}; SIZE_T n=0;
        if(!ReadProcessMemory(process,reinterpret_cast<void*>(base+entry.AddressOfRawData),record,entry.SizeOfData,&n) ||
           n!=entry.SizeOfData || std::memcmp(record,"RSDS",4) || !std::memchr(record+24,0,n-24)) continue;
        const char* name=record+24;
        for(const char* c=name;*c;++c) if(*c=='/' || *c=='\\') name=c+1;
        if(_stricmp(name,"game_scarlett_master.pdb")) continue;
        BYTE actual[sizeof(getter)];
        if(size==imageSize && nt.OptionalHeader.SizeOfImage==imageSize && nt.FileHeader.TimeDateStamp==stamp &&
           !std::memcmp(record,codeView,sizeof(codeView)) && read(process,base+getterRva,actual) &&
           !std::memcmp(actual,getter,sizeof(getter))) return Match::Supported;
        return Match::Title;
    }
    return Match::Other;
}
Status findImage(DWORD pid,HANDLE process,uintptr_t& image) {
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid);
    if(snapshot==INVALID_HANDLE_VALUE) return GetLastError()==ERROR_ACCESS_DENIED?Status::AccessDenied:Status::Waiting;
    Status state=Status::Waiting;
    HANDLE probe=nullptr;
    MODULEENTRY32W m{sizeof(m)};
    if(Module32FirstW(snapshot,&m)) do {
        if(!process) {
            // During auto-detection check module metadata first. Read headers
            // only for candidates of the supported title's mapped size.
            if(m.modBaseSize!=imageSize) continue;
            if(!probe) probe=OpenProcess(PROCESS_VM_READ,FALSE,pid);
            if(!probe) break;
        }
        auto address=reinterpret_cast<uintptr_t>(m.modBaseAddr);
        auto match=identify(process?process:probe,address,m.modBaseSize);
        if(match==Match::Title) state=Status::Unsupported;
        if(match==Match::Supported) {image=address;break;}
    } while(Module32NextW(snapshot,&m));
    if(probe) CloseHandle(probe);
    CloseHandle(snapshot);
    return state;
}
}
bool hasSupportedImage(DWORD pid) {
    uintptr_t found=0;
    if(pid) findImage(pid,nullptr,found);
    return found!=0;
}
void Reader::close() {
    if(process) CloseHandle(process);
    process=nullptr; pid=0; image=0; nextScan=0; state=Status::Waiting;
}
void Reader::attach(DWORD target) {
    close();
    pid=target;
    if(!target) return;
    process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ|SYNCHRONIZE,FALSE,target);
    if(!process) state=GetLastError()==ERROR_ACCESS_DENIED?Status::AccessDenied:Status::Exited;
}
Status Reader::sample(Position& out) {
    if(!process) return state;
    if(WaitForSingleObject(process,0)!=WAIT_TIMEOUT) {close();return state=Status::Exited;}
    if(!image) {
        if(GetTickCount64()<nextScan) return state;
        nextScan=GetTickCount64()+1500;
        state=findImage(pid,process,image);
        if(!image) return state;
    }
    uintptr_t ped=0,after=0;
    if(!read(process,image+pedSlot,ped)) {image=0;return state=Status::Waiting;}
    std::array<BYTE,0xa0> entity{};
    if(!ped || ped>UINTPTR_MAX-entity.size() || !read(process,ped,entity)) return state=Status::NoPlayer;
    const BYTE* matrix=entity.data()+0x40;
    for(int row=0;row<3;++row) {
        float norm=0;
        for(int i=0;i<3;++i) {float v=unpack<float>(&matrix[row*16+i*4]); norm+=v*v;}
        if(!(norm>0.90f && norm<1.11f)) return state=Status::NoPlayer;
    }
    Position p{unpack<float>(&matrix[48])+32.f*unpack<int16_t>(&matrix[60]),
               unpack<float>(&matrix[52])+32.f*unpack<int16_t>(&matrix[62]),unpack<float>(&matrix[56]),{}};
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)) return state=Status::NoPlayer;
    float rightY=unpack<float>(matrix+4),forwardY=unpack<float>(matrix+20);
    if(headingBasis(process,image,entity.data(),rightY,forwardY) && std::isfinite(rightY) && std::isfinite(forwardY)) {
        constexpr float turn=6.283185307179586f;
        float angle=std::atan2(rightY,forwardY);
        if(angle<0) angle+=turn;
        p.heading=angle;
    }
    if(!read(process,image+pedSlot,after) || after!=ped) return state=Status::NoPlayer;
    out=p;
    return state=Status::Ready;
}
const wchar_t* description(Status s) {
    switch(s) {
        case Status::Ready: return L"Player position";
        case Status::NoPlayer: return L"Game recognized. Waiting for the player in free roam.";
        case Status::Unsupported: return L"Game revision unsupported. Supported title: Scarlett 1.0.2.1.";
        case Status::AccessDenied: return L"Access denied. Run the game and tool at the same permission level.";
        case Status::Exited: return L"Game closed. Refresh and select the new game window.";
        default: return L"Waiting for a supported game image in the selected process.";
    }
}
}
