#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
namespace arm912 {
enum Path : uint8_t { Alu, Load, Branch, Skipped, Other, Pc, Address, Shift, Flags, Trace, Thumb, Outside };
inline unsigned region(uint32_t pc){
    switch(pc>>8){
    case 0x020570:return 0;
    case 0x020573:return 1;
    case 0x01ffdc:return 2;
    case 0x01ffdd:return 3;
    default:return 4;
    }
}
struct Counts {
    uint64_t path[Outside]{};
    void add(const Counts& other){
        for(unsigned j=0;j<Outside;++j) path[j]+=other.path[j];
    }
};
}
namespace arm910 {
// The interpreter and frame collector share the scheduler thread. No code
// bytes, registers or memory contents go into the runtime log.
struct Sample { uint32_t pc; bool thumb, mapped; unsigned op; arm912::Path route; };
struct Sampler {
    arm912::Counts counts{};
    unsigned next=1009,seed=12347,count=0,lost=0;
    std::array<Sample,1024> data{};
    void take(uint32_t pc,bool thumb,bool mapped,unsigned op=0,arm912::Path route=arm912::Outside){
        if(count<data.size()) data[count++]={pc,thumb,mapped,op,route};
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
    arm912::Counts counts{};
    struct Site {unsigned pc=0,hits=0,op=0; arm912::Path route=arm912::Outside;};
    // Per halfword, with separate lists so short fallback tails stay visible.
    Site sites[2][512]{};
    void detail(FILE* out,uint64_t frame,const char* band){
        using namespace arm912;
        static const char* names[]={"alu","load","branch","cond_skip","other","pc","address","shift","flags","trace","thumb"};
        uint64_t fast=0,ref=0;
        for(unsigned j=0;j<Outside;++j) (j<Other?fast:ref)+=counts.path[j];
        std::fprintf(out,"[arm912] end_frame=%llu band=%s fast=%llu fallback=%llu",
            (unsigned long long)frame,band,(unsigned long long)fast,(unsigned long long)ref);
        for(unsigned j=0;j<Outside;++j) std::fprintf(out," %s=%llu",names[j],(unsigned long long)counts.path[j]);
        for(auto& list:sites){
            Site best[4]{};
            for(auto s:list) if(s.hits) for(auto& k:best) if(s.hits>k.hits){auto tmp=k;k=s;s=tmp;}
            for(auto s:best) if(s.hits) std::fprintf(out," pc=%08x samples=%u last_op=%u last_path=%s",s.pc,s.hits,s.op,names[s.route]);
        }
        std::fputc('\n',out);
    }
    void add(const Sample& s){
        if(s.route!=arm912::Outside && arm912::region(s.pc)<4){
            auto& k=sites[s.route>=arm912::Other][arm912::region(s.pc)*128+((s.pc&255)>>1)];
            k={s.pc,k.hits+1,s.op,s.route};
        }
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
        detail(out,frame,band);
        *this={};
    }
};
struct Totals {
    Hist normal{},slow{},severe{};
    void push(unsigned band,uint64_t insn,uint64_t entries,double ms){
        auto& h=band==2?severe:band==1?slow:normal;
        h.counts.add(sampler.counts);sampler.counts={};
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
