#pragma once

#include <cstdint>
#include <array>

namespace por::mobile {

// AB2P alternates two expansions of the same five-bit color. The resulting
// six-bit channels 2*n and 2*n+1 differ by four after conversion to ARGB8888.
// Display the same full-range 5-to-8 expansion in either case, preserving alpha.
// No prior-frame data, so even animation on consecutive frames stays sharp.
constexpr uint32_t stable_argb(uint32_t argb) {
    return (argb & 0xfff8f8f8u) | ((argb >> 5) & 0x00070707u);
}

// Storage belongs to the presentation thread. Never modify a guest framebuffer
// or process non-native (adaptive or high-resolution) surfaces.
struct DisplayPanel {
    std::array<uint32_t,256*192> pixels;
    const uint32_t* prepare(const uint32_t* src, int width, int height) {
        if (!src || width!=256 || height!=192) return src;
        for (std::size_t i=0;i<pixels.size();++i) pixels[i]=stable_argb(src[i]);
        return pixels.data();
    }
};

} // namespace por::mobile
