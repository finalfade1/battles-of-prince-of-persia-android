#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>

// Host-only index for a 192-line raster. It preserves the original polygon
// visitation order and y-edge rule, including horizontal polygons. The array
// of linked start/stop events is independent of all guest-visible state.
namespace melonDS {

class NdsScanlineSchedule {
public:
    static constexpr unsigned Height = 192;
    static constexpr unsigned MaxPolygons = 2048;
    static constexpr unsigned Words = MaxPolygons / 64;
    static constexpr uint16_t None = std::numeric_limits<uint16_t>::max();

    NdsScanlineSchedule() noexcept { heads_.fill(None); active_.fill(0); }

    // Register each nondegenerate polygon once in compact renderer-list order.
    // Offscreen or reversed spans must never be visited.
    bool add(unsigned index, int32_t top, int32_t bottom) noexcept {
        if (index >= MaxPolygons) return false;
        if (bottom < top) return true;
        const int64_t exclusive = bottom == top
            ? static_cast<int64_t>(top) + 1 : static_cast<int64_t>(bottom);
        const int start = std::clamp(top, int32_t{0}, int32_t{Height});
        const int stop = static_cast<int>(
            std::clamp(exclusive, int64_t{0}, int64_t{Height}));
        if (start >= stop) return true;
        if (used_ + 2 > events_.size()) return false;
        insert(static_cast<unsigned>(start), index);
        insert(static_cast<unsigned>(stop), index);
        coverage_ += static_cast<unsigned>(stop - start);
        return true;
    }

    // A dense scene or tiny list is better served by the existing linear
    // scan; avoid bit iteration overhead where nearly all polygons are active.
    bool prefer_indexed(unsigned count) const noexcept {
        return count >= 64 && count <= MaxPolygons &&
            coverage_ <= count * Height / 2;
    }

    template<class Visitor>
    void visit_line(unsigned y, unsigned count, Visitor&& visit) noexcept {
        // Caller visits every line in increasing order exactly once.
        for (uint16_t e = heads_[y]; e != None; e = events_[e].next) {
            const unsigned p = events_[e].polygon;
            active_[p / 64] ^= uint64_t{1} << (p % 64);
        }
        const unsigned words = (count + 63) / 64;
        for (unsigned w = 0; w < words; ++w) {
            uint64_t bits = active_[w];
            while (bits) {
                const unsigned bit = static_cast<unsigned>(__builtin_ctzll(bits));
                visit(w * 64 + bit);
                bits &= bits - 1;
            }
        }
    }

private:
    struct Event { uint16_t polygon; uint16_t next; };
    void insert(unsigned y, unsigned polygon) noexcept {
        const auto e = static_cast<uint16_t>(used_++);
        events_[e] = {static_cast<uint16_t>(polygon), heads_[y]};
        heads_[y] = e;
    }
    std::array<uint16_t, Height + 1> heads_;
    std::array<uint64_t, Words> active_;
    std::array<Event, MaxPolygons * 2> events_;
    unsigned used_ = 0;
    unsigned coverage_ = 0;
};

}  // namespace melonDS
