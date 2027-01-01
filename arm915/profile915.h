#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>

namespace arm915 {
constexpr unsigned first=6, count=4;
enum End { Full, Branch, Fallback, Poll, Boundary, Exit, Ends };
struct Window {
    unsigned area=0,pc=0,length=0;
    bool active=false;
    using Clock=std::chrono::steady_clock;
    Clock::time_point begin{};
    void start(unsigned region,unsigned address){
        area=region-first;pc=address;length=0;active=true;
        begin=Clock::now();
    }
};
struct Profile {
    uint64_t ends[Ends]{},ops=0,ns=0,slowOps=0,slowNs=0,quiet=0,quietNs=0;
    uint64_t calls573=0,calls570=0,back=0;
    unsigned starts[64]{};
    void add(const Profile& p,bool handsOff){
        for(unsigned i=0;i<Ends;++i)ends[i]+=p.ends[i];
        for(unsigned i=0;i<64;++i)starts[i]+=p.starts[i];
        ops+=p.ops;ns+=p.ns;slowOps+=p.slowOps;slowNs+=p.slowNs;
        calls573+=p.calls573;calls570+=p.calls570;back+=p.back;
        if(handsOff){quiet+=p.ops;quietNs+=p.ns;}
    }
    void finish(Window& w,End reason){
        ++ends[reason];
        if(reason==Full)++starts[(w.pc&255u)>>2];
        w.active=false;
    }
    // Time only the first instruction, from retirement bookkeeping through
    // cycle commit. Follow up to seven more steps without further clock reads.
    void observe(Window& w,bool fallback,bool transfer,bool poll){
        if(!w.length){
            auto dt=std::chrono::duration_cast<std::chrono::nanoseconds>(Window::Clock::now()-w.begin).count();
            ++ops;ns+=dt;
            if(fallback){++slowOps;slowNs+=dt;}
        }
        ++w.length;
        if(fallback)finish(w,Fallback);
        else if(transfer)finish(w,Branch);
        else if(w.length==8)finish(w,Full);
        else if(poll)finish(w,Poll);
        else if((w.pc&255u)+4*w.length>=256)finish(w,Boundary);
    }
    void report(FILE* out,uint64_t frame,const char* band,unsigned base)const{
        auto u=[](uint64_t v){return (unsigned long long)v;};
        unsigned best=0;
        for(unsigned j=1;j<64;++j)if(starts[j]>starts[best])best=j;
        std::fprintf(out,"[arm915] end_frame=%llu band=%s region=%08x timed_ops=%llu step_ns_sum=%llu fallback_samples=%llu fallback_ns_sum=%llu quiet_samples=%llu quiet_ns_sum=%llu full8=%llu branch=%llu fallback=%llu poll=%llu boundary=%llu exit=%llu calls573=%llu calls570=%llu back_edges=%llu",
            u(frame),band,base,u(ops),u(ns),u(slowOps),u(slowNs),u(quiet),u(quietNs),
            u(ends[Full]),u(ends[Branch]),u(ends[Fallback]),u(ends[Poll]),u(ends[Boundary]),u(ends[Exit]),
            u(calls573),u(calls570),u(back));
        if(starts[best])std::fprintf(out," candidate_pc=%08x hits=%u",base+4*best,starts[best]);
        std::fputc('\n',out);
    }
};
}
