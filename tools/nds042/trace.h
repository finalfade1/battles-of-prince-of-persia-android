// Original diagnostic-only phase collector. Generic Linux/POSIX host.
// No timing or scheduling policy changes; no per-frame output or allocations.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
namespace nds042 {
constexpr unsigned capacity=2048;
enum Phase : unsigned { Line, Barrier, TwoD, PhaseCount };
struct Stamp { uint64_t wall=0,cpu=0; bool valid=false; };
inline uint64_t ns(const timespec& t) {return uint64_t(t.tv_sec)*1000000000ull+uint64_t(t.tv_nsec);}
inline Stamp now() {
    timespec w{},c{};
    if(clock_gettime(CLOCK_MONOTONIC,&w)!=0 || clock_gettime(CLOCK_THREAD_CPUTIME_ID,&c)!=0)return {};
    return {ns(w),ns(c),true};
}
inline bool enabled() {
    static const bool v=[] {const char* p=std::getenv("NDS_ATTR042");return p&&std::strcmp(p,"1")==0;}();
    return v;
}
struct Bucket {uint64_t wall=0,cpu=0;unsigned calls=0;};
struct Frame {uint64_t id=0; Stamp start{},end{}; std::array<Bucket,PhaseCount> phases{}; bool valid=false;};
struct Worker {Stamp start{},end{};bool identical=false;};
inline std::array<Frame,capacity> frames{};
inline std::array<Worker,capacity> workers{};
inline unsigned count=0;
inline std::atomic<unsigned> worker_count{0};
inline std::atomic<bool> overflow{false};
inline thread_local Frame current{};
inline thread_local bool active=false,in_wait=false;
inline bool valid_span(Stamp a,Stamp b) {return a.valid&&b.valid&&b.wall>=a.wall&&b.cpu>=a.cpu;}
inline void begin(uint64_t id){
    if(!enabled())return;
    if(active||count>=capacity){overflow.store(true,std::memory_order_relaxed);return;}
    current={}; current.id=id; current.start=now();current.valid=current.start.valid;active=true;
}
inline void end(){
    if(!active)return;
    current.end=now(); current.valid=current.valid&&valid_span(current.start,current.end)&&!in_wait;
    if(count>=capacity)overflow.store(true,std::memory_order_relaxed);else frames[count++]=current;
    active=false;
}
struct Scope {
    Phase phase;Stamp start{};bool on;
    explicit Scope(Phase p):phase(p),on(active&&!in_wait){
        if(active&&in_wait)current.valid=false;
        if(on){in_wait=true;start=now();}
    }
    ~Scope(){finish();}
    void finish(){
        if(!on)return;
        const auto stop=now();on=false;in_wait=false;
        if(!valid_span(start,stop)){current.valid=false;return;}
        auto& b=current.phases[phase];b.wall+=stop.wall-start.wall;b.cpu+=stop.cpu-start.cpu;++b.calls;
    }
    Scope(const Scope&)=delete;Scope& operator=(const Scope&)=delete;
};
// Exactly one producer (the generic software renderer's worker). Completed
// records become immutable, synchronized by a release/acquire publication.
inline void record_worker(Stamp start,Stamp end,bool identical){
    const auto i=worker_count.load(std::memory_order_relaxed);
    if(i>=capacity){overflow.store(true,std::memory_order_relaxed);return;}
    workers[i]={start,end,identical};
    worker_count.store(i+1,std::memory_order_release);
}
inline void dump(FILE* f){
    if(!enabled())return;
    const auto n=worker_count.load(std::memory_order_acquire);
    std::fprintf(f,"[nds042-meta] frames=%u workers=%u overflow=%u\n",count,n,unsigned(overflow.load(std::memory_order_relaxed)));
    for(unsigned i=0;i<count;++i){
        const auto& a=frames[i];
        std::fprintf(f,"[nds042-frame] %llu %llu %llu %llu %u",
          (unsigned long long)a.id,(unsigned long long)a.start.wall,(unsigned long long)a.end.wall,
          (unsigned long long)(a.end.cpu>=a.start.cpu?a.end.cpu-a.start.cpu:0),unsigned(a.valid));
        for(auto p:a.phases)std::fprintf(f," %llu %llu %u",(unsigned long long)p.wall,(unsigned long long)p.cpu,p.calls);
        std::fputc('\n',f);
    }
    for(unsigned i=0;i<n;++i){
        const auto& a=workers[i];
        std::fprintf(f,"[nds042-worker] %u %llu %llu %llu %u %u\n",i+1,
          (unsigned long long)a.start.wall,(unsigned long long)a.end.wall,
          (unsigned long long)(a.end.cpu>=a.start.cpu?a.end.cpu-a.start.cpu:0),unsigned(a.identical),
          unsigned(valid_span(a.start,a.end)));
    }
}
}
