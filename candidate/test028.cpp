// Build with -std=c++20 -Inative and arm-recomp-core/common (arm_decode,
// thumb_decode, arm_ir). Both reference decoders zero the full object.
#include "decode_cache.h"
#include "recovery.h"
#include "mobile_audio.h"
#include <cassert>
#include <random>
#include <cstring>
#include <cstdio>
int main(){
    static ff048::DecodeCache c;
    std::mt19937 rng(28);
    unsigned count=0;
    auto check=[&](uint32_t address,uint32_t raw,bool thumb){
        auto reference=thumb ? armv4t::ThumbDecoder::decode(raw,address)
                             : armv4t::ArmDecoder::decode(raw,address);
        for(int i=0;i<2;i++){
            auto actual=c.get(address,raw,thumb);
            assert(!std::memcmp(&actual,&reference,sizeof(actual)));
            ++count;
        }
    };
    for(unsigned i=0;i<65536;i++){
        check(0,i,true);
        check(0,i,false);
        check(0xfffffffcu,rng(),false);
        check(0xfffffffeu,i,true);
    }
    for(unsigned i=0;i<200000;i++)check(rng()&~3u,rng(),false);
    for(unsigned i=0;i<4096;i++)c.get(4,i,false);
    assert(c.bypass==16384);
    for(unsigned i=0;i<9000;i++)check(i*4,rng(),false);
    BpopRetry r;
    const char* gpu="Cannot save state slot 1: savestate GPU3D command state is invalid";
    assert(r.take(1,false)==1 && r.retry(1,false,gpu));
    assert(!r.take(0,false));
    assert(r.take(0,true)==1 && r.retry(1,false,gpu));
    assert(r.take(0,true)==1 && !r.retry(1,false,gpu));
    assert(!r.take(0,true));
    assert(r.take(1,true)==1 && !r.retry(1,false,"storage error"));
    assert(r.take(1,true)==1 && r.retry(1,false,gpu));
    assert(r.take(2,true)==2 && !r.take(0,true));
    BpopMobileAudioPolicy a(32728);
    a.observe_underruns(1);
    a.observe_underruns(2);
    assert(a.skip_present(3072,true) && !a.skip_present(3072,true));
    assert(a.skip_present(0,true) && a.skip_present(0,true) && !a.skip_present(0,true));
    assert(!a.skip_present(0,false));
    printf("%u decode comparisons, save retry and draw cadence passed\n",count);
}
