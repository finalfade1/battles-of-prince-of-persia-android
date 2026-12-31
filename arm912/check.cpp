#include "native912.h"
#include "arm_decode.h"
#include <random>
#include <cassert>
#include <cstring>
#include <string>
using namespace armv4t;
struct Memory: Bus {
    unsigned reads=0,last=0;
    uint32_t read32(uint32_t a) override {++reads;last=a;return a*31337u;}
    uint8_t read8(uint32_t a) override {return read32(a);}
    uint16_t read16(uint32_t) override {abort();}
    void write8(uint32_t,uint8_t) override {abort();}
    void write16(uint32_t,uint16_t) override {abort();}
    void write32(uint32_t,uint32_t) override {abort();}
    uint32_t access_cycles(uint32_t a,uint8_t w,bool seq) const override {return (a>>26)+w+seq;}
};
int main(){
    using namespace arm912;
    std::mt19937 gen(912);
    unsigned counts[Outside]{};
    auto check=[&](unsigned pc,unsigned word){
        assert(region(pc)<4);
        auto i=ArmDecoder::decode(word,pc);
        CPUState x{};
        for(auto& v:x.R) v=gen() & ((gen()&1)?~3u:~0u);
        x.R[15]=pc;
        x.cpsr.n=gen()&1;x.cpsr.z=gen()&1;x.cpsr.c=gen()&1;x.cpsr.v=gen()&1;
        CPUState y; std::memcpy(&y,&x,sizeof x);
        Memory a,b;
        uint32_t t=0,u=0;
        Interpreter::Result r;
        bool passed=Interpreter::cond_passes(i.cond,x.cpsr);
        assert(step(x,a,i,passed,true,t,r)==Trace);
        auto path=step(x,a,i,passed,false,t,r);
        ++counts[path];
        if(path<Other){
            auto ref=Interpreter::step(y,b,i,&u);
            assert(ref==r && t==u);
        }
        assert(a.reads==b.reads && a.last==b.last);
        assert(std::memcmp(&x,&y,sizeof x)==0);
    };
    assert(region(0x02057100)==4 && region(0x01ffde00)==4);
    for(unsigned j=0;j<300000;++j)check(0x02057300+(j%64)*4,gen());
    for(unsigned j=0;j<=Skipped;++j)assert(counts[j]>500);
    std::printf("300000 synthetic checks passed\n");
    std::memset(counts,0,sizeof counts);
    unsigned pc,w;
    while(scanf("%x%x",&pc,&w)==2)for(int j=0;j<256;++j)check(pc,w);
    for(auto n:counts)std::printf("%u ",n);
    arm910::Totals h;
    auto& s=arm910::sampler;
    for(unsigned band=0;band<3;++band){
        s.take(0x020573c4,false,true,1,Load);
        s.take(0x01ffdc04,false,false,2,Shift);
        s.counts.path[Load]=band+1;s.counts.path[Shift]=1;
        h.push(band,100,1,0.4);
        assert(!s.count && !s.counts.path[Load]);
    }
    FILE* out=tmpfile();assert(out);
    h.report(out,11);long size=ftell(out);h.report(out,12);assert(size==ftell(out));
    rewind(out);std::string log;char buf[4096];while(fgets(buf,sizeof buf,out))log+=buf;
    fclose(out);
    for(auto n:{"band=le25 fast=1 fallback=1","band=25to50 fast=2 fallback=1","band=gt50 fast=3 fallback=1",
                "pc=020573c4 samples=1 last_op=1 last_path=load","pc=01ffdc04 samples=1 last_op=2 last_path=shift"})
        assert(log.find(n)!=std::string::npos);
    puts("diagnostic bands and reset passed");
}
