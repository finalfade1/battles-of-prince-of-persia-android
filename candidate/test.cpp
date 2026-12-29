#include "decode_cache.h"
#include "interpreter.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <algorithm>
using namespace armv4t;
static thread_local ff048::DecodeCache cache;
Instr direct(uint32_t pc,uint32_t raw,bool thumb) {
    return thumb?ThumbDecoder::decode(raw,pc):ArmDecoder::decode(raw,pc);
}
void check(uint32_t pc,uint32_t raw,bool thumb){
    Instr a=direct(pc,raw,thumb);
    for(int j=0;j<2;j++){
        Instr b=cache.get(pc,raw,thumb);
        if(std::memcmp(&a,&b,sizeof a)) {std::fprintf(stderr,"Mismatch at %x %x\n",pc,raw);std::abort();}
    }
}
struct Ram:Bus {
 uint8_t read8(uint32_t) override{return 0;}
 uint16_t read16(uint32_t) override{return 0;}
 uint32_t read32(uint32_t) override{return 0;}
 void write8(uint32_t,uint8_t) override{}
 void write16(uint32_t,uint16_t) override{}
 void write32(uint32_t,uint32_t) override{}
};
template<bool use> double bench(unsigned n, uint64_t& out){
    CPUState cpu{};Ram ram;uint64_t sum=0;
    auto t=std::chrono::steady_clock::now();
    for(unsigned i=0;i<(1u<<20);i++){
        unsigned k=i&(n-1),pc=0x2000000+4*k,raw=0xe2800000|(k&255);
        auto ins=use?cache.get(pc,raw,false):direct(pc,raw,false);
        uint32_t cycles=0;cpu.R[15]=pc;
        auto status=Interpreter::step(cpu,ram,ins,&cycles);
        sum+=cycles+cpu.R[0]+cpu.R[15]+static_cast<unsigned>(status);
    }
    out=sum;
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
}
int main(){
    std::mt19937 gen(48);
    for(unsigned i=0;i<65536;i++) check(0x2000000,i,true);
    for(unsigned i=0;i<500000;i++){
        uint32_t pc=0x2000000+4*(gen()%4096),w=gen();
        check(pc,w,false);check(pc,w^1,false);check(pc,w&65535,true);
        check(pc+1024,w,false);check(pc,w,false);
    }
    puts("Decode parity passed. 5,131,072 comparisons.");
    for(unsigned n:{32u,256u,1024u,4096u}){
        double a[9],b[9];uint64_t x=0,y=0;
        for(int j=0;j<9;j++){
            if(j%2){a[j]=bench<false>(n,x);b[j]=bench<true>(n,y);}
            else {b[j]=bench<true>(n,y);a[j]=bench<false>(n,x);}
            if(x!=y)std::abort();
        }
        std::sort(a,a+9);std::sort(b,b+9);
        printf("%u addresses: baseline %.2f ms, cached %.2f ms, change %+.1f%%\n",n,a[4],b[4],100*(b[4]/a[4]-1));
    }
}
