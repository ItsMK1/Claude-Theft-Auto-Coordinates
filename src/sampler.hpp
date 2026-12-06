#pragma once
#include "position.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace xyz {
inline constexpr UINT readingMessage=WM_APP+1;
struct Reading {
    Status status=Status::Waiting;
    Position position{};
};

// The worker owns the reader. The window consumes the latest sample, so a busy
// desktop never builds a queue of old positions or blocks input on discovery.
class Sampler {
public:
    explicit Sampler(HWND window):worker(&Sampler::run,this,window) {}
    ~Sampler() {
        { std::lock_guard lock(mutex); stopping=true; }
        wake.notify_one();
        worker.join();
    }
    void select(DWORD pid) {
        std::lock_guard lock(mutex);
        target=pid;
        changed();
    }
    void requestFresh() {
        std::lock_guard lock(mutex);
        changed();
    }
    bool take(Reading& out) {
        std::lock_guard lock(mutex);
        posted=false;
        if(!valid) return false;
        out=latest;
        return true;
    }
private:
    void changed() {
        ++revision;
        valid=false;
        wake.notify_one();
    }
    void run(HWND window) {
        Reader reader;
        DWORD attached=0;
        std::unique_lock lock(mutex);
        while(!stopping) {
            if(!target) {
                reader.close(); attached=0;
                wake.wait(lock,[&]{return stopping || target;});
                continue;
            }
            const auto requested=revision;
            const auto pid=target;
            lock.unlock();
            if(attached!=pid) {reader.attach(pid); attached=pid;}
            Reading result;
            result.status=reader.sample(result.position);
            lock.lock();
            if(stopping || revision!=requested) continue;
            latest=result;
            valid=true;
            if(!posted) posted=PostMessageW(window,readingMessage,0,0)!=FALSE;
            const auto interval=result.status==Status::Ready?33:200;
            wake.wait_for(lock,std::chrono::milliseconds(interval),[&]{return stopping || revision!=requested;});
        }
    }
    std::mutex mutex;
    std::condition_variable wake;
    DWORD target=0;
    uint64_t revision=0;
    bool stopping=false,valid=false,posted=false;
    Reading latest;
    std::thread worker;
};
}
