#include "mobile_audio.h"
#include "mobile_stretch.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    constexpr unsigned rate=32728, capacity=65536, frames=1024;
    BpopMobileAudioPolicy policy(rate);
    policy.set_quantum(frames);
    for (unsigned i=1; i<=22; ++i) {
        assert(policy.observe_underruns(i));
        assert(!policy.observe_underruns(i));
        assert(policy.steady_frames() == 8192);
        assert(policy.refill_frames() == 4096);
        assert(policy.restart_frames() == 8192);
    }
    std::array<int16_t,capacity*2> samples{};
    std::array<int16_t,frames*2> block{};
    for(unsigned i=0; i<capacity; ++i) {
        // Stereo polarity makes cross-channel mixing detectable. An exact
        // period of 128 also lets us check that a best-match splice is exact.
        samples[2*i]=static_cast<int16_t>(28000*std::sin(i%128*6.283185307179586/128));
        samples[2*i+1]=-samples[2*i];
    }
    BpopStretch stretch{};
    const unsigned wrap = capacity - 300;
    assert(stretch.process(samples.data(),capacity,wrap,8192,block.data(),frames)==0);
    assert(stretch.process(samples.data(),capacity,wrap,256,block.data(),frames)==0);
    const auto used = stretch.process(samples.data(),capacity,wrap,5632,block.data(),frames);
    assert(used==896);
    for(unsigned i=0; i<frames; ++i){
        assert(block[i*2] == samples[2*((wrap+i)%capacity)]);
        assert(block[i*2+1] == -block[i*2]);
    }
    // Protect a single DS frame of queued stereo audio. Poison unused
    // ring entries differently and require byte-for-byte identical results.
    for (unsigned available : {544u,547u,548u,639u,640u,767u,768u,1023u}) {
        auto other = samples;
        for (unsigned i=available; i<frames; ++i) {
            other[2*((wrap+i)%capacity)] = 32767;
            other[2*((wrap+i)%capacity)+1] = -32768;
        }
        auto check = block;
        check.fill(123);
        BpopStretch a{}, b{};
        unsigned n = a.process(samples.data(),capacity,wrap,available,block.data(),frames);
        assert(n > 0 && n <= available);
        assert(n == b.process(other.data(),capacity,wrap,available,check.data(),frames));
        assert(block == check);
        assert(block[2*frames-2] == samples[2*((wrap+n-1)%capacity)]);
        for(unsigned i=0; i<frames; ++i) assert(block[i*2] == -block[i*2+1]);
    }
    assert(stretch.process(samples.data(),capacity,wrap,543,block.data(),frames)==0);
    // With regular 50 fps production, periodically drop to 41 fps for
    // two seconds. No device, game data or private logs are required.
    {
        BpopStretch slow{};
        unsigned cursor=wrap, pending=8192, clock=0;
        for (unsigned t=0; t<rate*60/frames; ++t) {
            unsigned n=slow.process(samples.data(),capacity,cursor,pending,block.data(),frames);
            if (!n) n=frames;
            assert(n <= pending && n > 0);
            pending-=n;
            cursor=(cursor+n)%capacity;
            const unsigned fps = t%320 < 64 ? 41 : 50;
            clock+=frames*fps;
            pending+=547*(clock/rate);
            clock%=rate;
            assert(pending < capacity);
        }
        assert(slow.process(samples.data(),capacity,cursor,8192,block.data(),frames)==0);
        assert(slow.credit==0);
    }
    // Synthetic ten seconds with a slow producer. Use the device's actual
    // callback size and frequency. No game or phone runtime is simulated.
    unsigned read=wrap, queued=8192, starved=0, raw_queue=queued, raw_starved=0;
    for(unsigned t=0; t<320; ++t) {
        unsigned n=stretch.process(samples.data(),capacity,read,queued,block.data(),frames);
        if (n) {
            assert(n >= frames*5/8 && n < frames && n<=queued);
            for (unsigned i=0; i<frames; ++i) assert(block[i*2] == -block[i*2+1]);
        } else {
            if(queued<frames) ++starved;
            n=std::min(queued,frames);
        }
        read=(read+n)%capacity;
        queued-=n;
        if(raw_queue < frames) ++raw_starved;
        raw_queue-=std::min(raw_queue,frames);
        // Approximately 54 frames per second compared with 59.8 nominal.
        const unsigned added = (t%3==0) ? 547 : 1094;
        queued+=added;
        raw_queue+=added;
        assert(queued < capacity);
    }
    assert(starved == 0 && raw_starved > 0);
    std::cout << "Stereo splice, ring wrap and refill bounds passed. Synthetic short pulls "
              << raw_starved << " unadjusted, " << starved << " adjusted." << std::endl;
}
