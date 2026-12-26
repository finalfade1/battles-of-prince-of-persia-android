// Test-only bridge: the renderer receives synthetic flat texture data directly.
// No guest CPU, firmware, cartridge, or title-specific code is involved.
#include "NDS.h"
#include "GPU.h"
#include "GPU3D_Soft.h"
#include "Platform.h"
#include <condition_variable>
#include <cstdarg>
#include <mutex>
#include <thread>
#include <utility>

namespace melonDS {
bool GPU::MakeVRAMFlat_TextureCoherent(
    NonStupidBitField<512*1024/VRAMDirtyGranularity>&) noexcept { return false; }
bool GPU::MakeVRAMFlat_TexPalCoherent(
    NonStupidBitField<128*1024/VRAMDirtyGranularity>&) noexcept { return false; }
namespace Platform {
void Log(LogLevel, const char*, ...) {}
struct Thread { std::thread t; };
Thread* Thread_Create(std::function<void()> f) { return new Thread{std::thread(std::move(f))}; }
void Thread_Wait(Thread* p) { if (p && p->t.joinable()) p->t.join(); }
void Thread_Free(Thread* p) { delete p; }
struct Semaphore { std::mutex m; std::condition_variable cv; int count=0; uint64_t posts=0; };
Semaphore* Semaphore_Create() { return new Semaphore(); }
void Semaphore_Free(Semaphore* p) { delete p; }
void Semaphore_Reset(Semaphore* p) { std::lock_guard<std::mutex> lock(p->m); p->count=0; }
void Semaphore_Wait(Semaphore* p) {
    std::unique_lock<std::mutex> lock(p->m);
    p->cv.wait(lock,[p]{return p->count>0;}); --p->count;
}
uint64_t LabPostCount(Semaphore* p) { std::lock_guard<std::mutex> lock(p->m); return p->posts; }
void Semaphore_Post(Semaphore* p, int n) {
    std::lock_guard<std::mutex> lock(p->m); p->count+=n; ++p->posts; p->cv.notify_all();
}
}
}
