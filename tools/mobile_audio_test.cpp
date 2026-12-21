#include "mobile_audio.h"
#include <cstdlib>
#include <iostream>

static void require(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}

// An output trace independent of the policy: a 120 ms scheduling stall,
// then a burst-sized output pull. No game execution or benchmark run.
static unsigned gaps(uint32_t reserve,uint32_t quantum){
    constexpr uint32_t rate=33513982/1024;
    unsigned empty=0;
    uint32_t queued=reserve;
    const uint32_t during_stall=(rate*120/1000+quantum-1)/quantum;
    for(uint32_t i=0;i<during_stall;++i){
        if(queued<quantum){++empty;queued=0;}else queued-=quantum;
    }
    return empty;
}
int main(){
    constexpr uint32_t rate=33513982/1024;
    BpopMobileAudioPolicy audio(rate);
    require(gaps(2048,1024)>0,"trace must expose the previous small reserve");
    require(gaps(audio.steady_frames(),1024)==0,"120 ms stall must fit the phone reserve");
    require(audio.restart_frames()==audio.steady_frames(),"resume uses the initial pacing target");
    audio.set_quantum(8192);
    require(gaps(audio.steady_frames(),8192)==0,"large device pulls must fit the reserve");
    require(audio.steady_frames()>=8192*4,"keep several complete large pulls");
    require(audio.restart_frames()<65536,"resume target must fit ring capacity");
    BpopMobileAudioPolicy recovery(rate);
    auto initial=recovery.steady_frames();
    require(recovery.observe_underruns(6),"first underrun burst triggers recovery");
    require(recovery.steady_frames()==initial,"recovery must not ratchet up latency");
    require(!recovery.observe_underruns(6),"same burst must not cause repeated refills");
    for(unsigned i=7;i<70;++i)recovery.observe_underruns(i);
    require(recovery.steady_frames()==initial,"adaptive reserve remains bounded");
    require(recovery.restart_frames()<65536,"repeated gaps cannot make refill impossible");
    BpopMobileAudioPolicy display(rate);
    require(!display.skip_present(3072,true),"preserve video with three pulls queued");
    for(int i=0;i<3;++i){
        require(display.skip_present(0,true),"low queue skips the first drawing pass");
        require(display.skip_present(0,true),"low queue skips the second drawing pass");
        require(!display.skip_present(0,true),"display still updates every third frame");
    }
    require(!display.skip_present(display.steady_frames(),true),"healthy audio preserves every display frame");
    require(!display.skip_present(0,false),"no device/prebuffer does not suppress display");
    std::cout<<"Audio scheduling-stall, large-pull, refill, and bounded-drawing checks passed.\n";
}
