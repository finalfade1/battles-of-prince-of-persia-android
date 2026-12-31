#pragma once
#include <cstdint>
#include <cstdio>

namespace render211 {
// Scheduler-thread observations only. A new polygon list may be visually
// identical. Reasons can overlap and are never used to suppress drawing.
struct Decisions {
    unsigned submits=0,reuse=0,lists=0,state=0,texture=0,palette=0,other=0,polys=0;
    bool newList=false,settings=false;
    void submit(bool identical,bool tex,bool pal,unsigned polygons){
        ++submits;
        reuse+=identical;
        if(!identical){
            lists+=newList;state+=settings;texture+=tex;palette+=pal;
            other+=!(newList||settings||tex||pal);
            polys+=polygons;
        }
        newList=settings=false;
    }
};
inline thread_local Decisions current;
struct Window {
    unsigned frames=0,slow=0,skips=0,empty=0,waiting=0,jobs=0;
    double wall=0,scan=0,done=0,worker=0,cpu=0;
    Decisions sum{};
    void push(const Decisions& d,double core,double line,double barrier,double work,double busy,
              unsigned count,bool skip,unsigned gaps){
        ++frames;slow+=core>25.;skips+=skip;empty+=gaps;waiting+=line+barrier>5.;
        jobs+=count;wall+=core;scan+=line;done+=barrier;worker+=work;cpu+=busy;
        sum.submits+=d.submits;sum.reuse+=d.reuse;sum.lists+=d.lists;sum.state+=d.state;
        sum.texture+=d.texture;sum.palette+=d.palette;sum.other+=d.other;sum.polys+=d.polys;
    }
    void write(FILE* out,uint64_t end,bool quiet){
        if(!frames)return;
        std::fprintf(out,"[render211] end_frame=%llu quiet=%u frames=%u over25=%u skip=%u empty=%u wait5=%u emu_ms=%.3f scan_wait_ms=%.3f done_wait_ms=%.3f worker_jobs=%u worker_wall_sum_ms=%.3f worker_cpu_sum_ms=%.3f submits=%u reuse=%u new_list=%u settings=%u texture=%u palette=%u other=%u drawn_polys=%u\n",
            (unsigned long long)end,unsigned(quiet),frames,slow,skips,empty,waiting,
            wall/frames,scan/frames,done/frames,jobs,worker,cpu,sum.submits,sum.reuse,sum.lists,
            sum.state,sum.texture,sum.palette,sum.other,sum.polys);
        *this={};
    }
};
struct Report {
    Window group[2]{};
    uint64_t last=0,activity=0,empty=0;
    unsigned fingers=0;
    bool mouse=false,touched=true;
    void input(){touched=true;}
    void reset(){fingers=0;mouse=false;touched=true;last=0;}
    void flush(FILE* out,uint64_t frame){
        group[0].write(out,frame,false);group[1].write(out,frame,true);
    }
    template<class Snapshot>
    void record(FILE* out,uint64_t frame,uint64_t now,uint64_t hz,uint64_t emu,
                const Snapshot& a,const Snapshot& b,bool keys,bool skip,uint64_t pulls){
        if(touched||keys||fingers||mouse||!last||now<last)activity=now;
        touched=false;
        const bool quiet=now>=activity && now-activity>=2*hz;
        auto ms=[](uint64_t lo,uint64_t hi){return hi>=lo?(hi-lo)/1e6:0.;};
        group[quiet].push(current,emu*1000./hz,ms(a.fence3d.elapsed_ns,b.fence3d.elapsed_ns),
            ms(a.fence3d.done_ns,b.fence3d.done_ns),ms(a.worker.wall,b.worker.wall),
            ms(a.worker.cpu,b.worker.cpu),unsigned(b.worker.jobs-a.worker.jobs),
            skip,pulls>=empty?unsigned(pulls-empty):0u);
        empty=pulls;
        if(!last)last=now;
        if(now-last>=hz){flush(out,frame);last=now;}
    }
};
}
