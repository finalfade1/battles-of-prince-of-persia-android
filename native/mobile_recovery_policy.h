#pragma once
#include <algorithm>
#include <cstdint>

// Experimental model-only choices. The existing reserve/restart policy is
// unchanged. No guest timing, sample-rate conversion, or audio discard.
class NdsRecoveryCandidate {
public:
    // Permit one callback of high-water slack, but do not sleep for cadence
    // while the buffer is refilling or below its low-water mark.
    static uint32_t high_water(uint32_t steady,uint32_t quantum,uint32_t capacity) {
        return static_cast<uint32_t>(std::min<uint64_t>(capacity,
            uint64_t(steady)+quantum));
    }
    static bool cadence_allowed(uint32_t queued,uint32_t steady,uint32_t quantum) {
        return queued>=std::max(uint64_t(2)*quantum,uint64_t(steady));
    }
    bool skip(bool legacy,bool playing,bool recovering,uint32_t queued,
              uint32_t quantum,uint64_t core_us,uint64_t draw_us,uint64_t period_us) {
        bool decision=legacy;
        const bool headroom=core_us<=period_us && draw_us<=period_us-core_us;
        const bool critical=uint64_t(queued)<uint64_t(2)*quantum;
        if(!playing&&!recovering) decision=false;
        // During paused refill there is no callback drain. Fast frames can
        // remain visible. While playing, protect two complete output pulls.
        else if(headroom&&(!playing||!critical)) decision=false;
        else if(!critical&&consecutive_>=1) decision=false;
        if(consecutive_>=2) decision=false;
        consecutive_=decision?consecutive_+1:0;
        return decision;
    }
private:
    unsigned consecutive_=0;
};
