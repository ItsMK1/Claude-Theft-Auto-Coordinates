#pragma once
#include <windows.h>
#include <cstdint>
#include <optional>

namespace xyz {
struct Position { float x,y,z; std::optional<float> heading; };
enum class Status { Waiting, Ready, NoPlayer, Unsupported, AccessDenied, Exited };

// A read-only attachment to one game process. Discovery uses the loaded
// title's identity; the Windows host and the module may have any filename.
class Reader {
public:
    Reader()=default;
    Reader(const Reader&)=delete;
    Reader& operator=(const Reader&)=delete;
    ~Reader(){close();}
    void attach(DWORD pid);
    void close();
    Status sample(Position& out);
private:
    HANDLE process=nullptr;
    DWORD pid=0;
    uintptr_t image=0;
    ULONGLONG nextScan=0;
    Status state=Status::Waiting;
};
const wchar_t* description(Status status);
bool hasSupportedImage(DWORD pid);
}
