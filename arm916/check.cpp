#include "loops916.h"
#include "arm_decode.h"
#include <random>
#include <cassert>
#include <cstring>
using namespace armv4t;
using namespace arm916;
struct BusTest: Bus {
    uint32_t data[64]{};
    unsigned reads=0,writes=0,last=0,width=0;
    mutable uint32_t cost=0;
    uint32_t read32(uint32_t a) override{last=a;++reads;width=4;return data[(a>>2)&63];}
    uint16_t read16(uint32_t a) override{auto v=read32(a);width=2;return uint16_t(v);}
    uint8_t read8(uint32_t a) override{auto v=read32(a);width=1;return uint8_t(v);}
    void write32(uint32_t a,uint32_t v) override{last=a;++writes;width=4;data[(a>>2)&63]=v;}
    void write16(uint32_t a,uint16_t v) override{write32(a,v);width=2;}
    void write8(uint32_t a,uint8_t v) override{write32(a,v);width=1;}
    uint32_t access_cycles(uint32_t a,uint8_t w,bool s)const override{
        cost+=(a>>27)+w+s; return (a>>27)+w+s;
    }
};
int main(){
    unsigned address,word,live=0,steps=0;
    struct Plan{unsigned start;const Step* code;unsigned length;};
    Plan plans[]={{enemy+4,think.data(),std::size(think)},{battle+4,setup.data(),std::size(setup)},{status+4,transfer.data(),std::size(transfer)}};
    while(scanf("%x%x",&address,&word)==2)for(auto p:plans)
        if(address>=p.start && address<p.start+p.length*4){
            assert(p.code[(address-p.start)/4].encoding(address)==word);++live;
        }
    assert(!live || live==46);
    std::mt19937 gen(916);
    for(auto p:plans){
        unsigned finished=0,deadline=0,changed=0,alignment=0;
        for(unsigned trial=0;trial<40000;++trial){
            CPUState x{};BusTest a,b;
            bool align=trial%5!=0;
            for(auto& v:x.R)v=align?gen()&~3u:gen();
            for(auto& v:a.data)v=align?gen()&~3u:gen();
            b=a;
            x.cpsr.v=gen()&1;x.cpsr.c=gen()&1;x.cpsr.z=gen()&1;
            if(trial%2)x.R[0]&=~0x8000u;
            unsigned start=trial%3?gen()%p.length:0;
            x.R[15]=p.start+4*start;
            CPUState y;std::memcpy(&y,&x,sizeof x);
            unsigned limit=gen()%(p.length+2)+1,replace=gen()%(p.length+2),n=0;
            bool taken=false;
            auto result=run(x,a,p.code+start,p.length-start,[&](unsigned pc,unsigned raw){
                assert(pc==y.R[15] && raw==p.code[start+n].encoding(pc));
                return n==replace?Changed:Finished;
            },[&](unsigned pc,IrOp op,arm912::Path path){
                auto i=ArmDecoder::decode(p.code[start+n].encoding(pc),pc);
                assert(op==i.op);
                uint32_t cycles=0;
                auto r=Interpreter::step(y,b,i,&cycles);
                taken=r==Interpreter::Result::Branched;
                assert((path==arm912::Branch)==taken);
                assert(!std::memcmp(&x,&y,sizeof x));
                assert(a.cost==b.cost && a.reads==b.reads && a.writes==b.writes);
                assert(a.last==b.last && a.width==b.width && !std::memcmp(a.data,b.data,sizeof a.data));
                ++steps;return ++n==limit;
            });
            assert(result.ops==n && result.taken==taken && !std::memcmp(&x,&y,sizeof x));
            if(result.stop==Finished){++finished;assert(taken||start+n==p.length);}
            if(result.stop==Changed){++changed;assert(n==replace);}
            if(result.stop==Limit){++deadline;assert(n==limit);}
            if(result.stop==Unaligned)++alignment;
        }
        assert(finished && deadline && changed && alignment);
    }
    printf("120000 sequence comparisons passed, %u steps, %u live guards checked\n",steps,live);
}
