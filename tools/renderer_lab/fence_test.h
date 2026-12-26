#pragma once
#include "NdsScanlineFence.h"
#include <array>
#include <atomic>
#include <thread>
#include <string>

// Actual concurrent payload visibility checks, not just token arithmetic.
inline std::string test_scanline_fence() {
    constexpr int H=melonDS::NdsScanlineFence::Height;
    melonDS::NdsScanlineFence fence;
    std::array<int,H> rows{};
    std::atomic<bool> bad{false};
    unsigned requests=0;
    // 96 reset/publish generations, out-of-order and duplicate targets,
    // four simultaneous waiters, some publications jumping to last row.
    for(int generation=1; generation<=96; ++generation) {
        fence.Reset();
        std::array<std::thread,4> consumers;
        for(unsigned t=0;t<consumers.size();++t) {
            consumers[t]=std::thread([&,t,generation]{
                const std::array<int,8> target={1,97,7,97,191,32,192,192};
                for(unsigned i=0;i<target.size();++i) {
                    int row=target[(i+t)%target.size()];
                    fence.Wait(row);
                    for(int j=0;j<row;++j) if(rows[j]!=generation*H+j) bad.store(true);
                }
            });
        }
        requests+=4*8;
        for(int row=0;row<H;++row) {
            rows[row]=generation*H+row;
            if(generation%4!=0 || row==H-1) fence.Publish(row+1);
            if((row+generation)%13==0) std::this_thread::yield();
        }
        for(auto& c: consumers)c.join();
        if(bad.load())return "FAIL: scanline fence payload visibility";
    }
    // No-consumer fast path must emit zero notifications.
    const auto before=fence.LabWakeCount();
    fence.Reset();
    for(int row=1;row<=H;++row)fence.Publish(row);
    if(fence.LabWakeCount()!=before)return "FAIL: idle line fence woke unnecessarily";
    return "PASS: scanline fence 96 generations, "+std::to_string(requests)+
      " concurrent/repeated/out-of-order requests, no-consumer wake count=0\n";
}
