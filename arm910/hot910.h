#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
namespace arm910 {
// The interpreter and frame collector share the scheduler thread. No code
// bytes, registers or memory contents go into the runtime log.
struct Sample { uint32_t pc; bool thumb, mapped; };
struct Sampler {
    unsigned next=1009,seed=12347,count=0,lost=0;
    std::array<Sample,1024> data{};
    void take(uint32_t pc,bool thumb,bool mapped){
        if(count<data.size()) data[count++]={pc,thumb,mapped};
        else ++lost;
        seed=seed*1664525u+1013904223u;
        next=1024u+(seed>>21);
    }
};
inline Sampler sampler;
struct Hist {
    struct Bin {uint32_t id=0,n=0,example=0;};
    std::array<Bin,1024> bins{};
    unsigned samples=0,mapped=0,lost=0,collisions=0;
    uint64_t instructions=0,entries=0;
    double ms=0;
    void add(const Sample& s){
        ++samples; mapped+=s.mapped;
        const uint32_t id=(s.pc & ~255u)|uint32_t(s.thumb);
        unsigned pos=((id ^ (id>>8))*2654435761u)>>22;
        for(unsigned j=0;j<8;j++){
            auto& b=bins[(pos+j)&1023];
            if(!b.n || b.id==id){
                if(!b.n){b.id=id;b.example=s.pc;}
                ++b.n;return;
            }
        }
        ++collisions;
    }
    void report(FILE* out,uint64_t frame,const char* band){
        if(!instructions&&!samples&&!lost)return;
        Bin top[4]{};
        for(auto b:bins)if(b.n)for(auto& k:top)if(b.n>k.n){auto old=k;k=b;b=old;}
        std::fprintf(out,"[arm910] end_frame=%llu band=%s t3_ms=%.3f insn=%llu entries=%llu samples=%u direct=%u lost=%u collisions=%u",
            (unsigned long long)frame,band,ms,(unsigned long long)instructions,
            (unsigned long long)entries,samples,mapped,lost,collisions);
        for(auto b:top)if(b.n)std::fprintf(out," region=%08x/%c hits=%u example_pc=%08x",
            unsigned(b.id & ~255u),(b.id&1)?'T':'A',b.n,unsigned(b.example));
        std::fputc('\n',out);
        *this={};
    }
};
struct Totals {
    Hist normal{},slow{},severe{};
    void push(unsigned band,uint64_t insn,uint64_t entries,double ms){
        auto& h=band==2?severe:band==1?slow:normal;
        h.instructions+=insn;h.entries+=entries;h.ms+=ms;
        for(unsigned j=0;j<sampler.count;++j) h.add(sampler.data[j]);
        h.lost+=sampler.lost;
        sampler.lost=sampler.count=0;
    }
    void report(FILE* out,uint64_t frame){
        normal.report(out,frame,"le25");slow.report(out,frame,"25to50");severe.report(out,frame,"gt50");
    }
};
}
