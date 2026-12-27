// Original synthetic device test, linked against the production generic
// GPU3D bridge. The included archived test provides register-write helpers;
// no game code, assets, cartridge, firmware, audio or title patch enablement.
#define main archived_video_savestate_main
#include "video_savestate_test.cpp"
#undef main
#include <fstream>
#include <iostream>
#include <vector>

namespace {
constexpr unsigned Width = 256, Height = 192, Polygons = 96;
bool save_state(const char* path, const NdsGpu3dSaveState& s) {
    std::ofstream f(path, std::ios::binary);
    for (int i=0;i<8;++i) f.put(static_cast<char>(s.arm9_timestamp >> (i*8)));
    f.write(reinterpret_cast<const char*>(s.device.data()), s.device.size());
    return bool(f);
}
bool load_state(const char* path, NdsGpu3dSaveState& s) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    for (int i=0;i<8;++i) {
        const int b=f.get();
        if (b == EOF) return false;
        s.arm9_timestamp |= uint64_t(static_cast<unsigned char>(b)) << (i*8);
    }
    s.device.assign(std::istreambuf_iterator<char>(f), {});
    return !f.bad() && !s.device.empty();
}
bool render_grid() {
    uint64_t cycles = 0;
    nds_gpu3d_use_soft_renderer(false);
    nds_vram_reset();
    nds_gpu3d_reset();
    if (!nds_gpu3d_set_output_width(Width)) return false;
    nds_gpu3d_set_power((1u<<2)|(1u<<3));
    nds_gpu3d_write(0x04000354u, 0x7FFFu, 4u);
    gpu3d_run_for(cycles);
    gpu3d_cmd(0x60u, 0xBFFF0000u, cycles);
    constexpr int32_t identity[16] = {
        0x1000,0,0,0,0,0x1000,0,0,0,0,0x1000,0,0,0,0,0x1000};
    gpu3d_load_projection(identity, cycles);
    for (unsigned i=0; i<Polygons; ++i) {
        const int16_t x=-3300+int(i%12)*590, y=-3000+int(i/12)*800;
        gpu3d_cmd(0x29u, (31u<<16)|(1u<<6)|(1u<<7)|((i%63u)<<24), cycles);
        gpu3d_cmd(0x20u, (1+i%31)|((1+(i*7)%31)<<5)|((1+(i*13)%31)<<10), cycles);
        gpu3d_cmd(0x40u, 0u, cycles);
        for (auto xy : {std::pair<int16_t,int16_t>{x,y},
                        {int16_t(x+460),y},{int16_t(x+230),int16_t(y+620)}}) {
            gpu3d_fifo_write(0x23u, cycles);
            gpu3d_fifo_write(pack_i16(xy.first,xy.second), cycles);
            gpu3d_fifo_write(0u, cycles);
        }
        gpu3d_cmd(0x41u,0u,cycles);
    }
    gpu3d_cmd(0x50u,0u,cycles);
    gpu3d_run_for(cycles,32768u);
    nds_gpu3d_vblank();
    if (nds_gpu3d_render_polygon_count()!=Polygons) {
        std::cerr<<"Unexpected polygon count "<<nds_gpu3d_render_polygon_count()<<"\n";
        return false;
    }
    nds_gpu3d_vcount215();
    nds_gpu3d_start_frame();
    return true;
}
bool capture(const char* path) {
    std::ofstream f(path,std::ios::binary);
    std::vector<uint32_t> colors; colors.reserve(Width*Height);
    std::vector<uint32_t> attrs; attrs.reserve(Width*Height);
    for (unsigned y=0;y<Height;++y) {
        auto c=nds_gpu3d_line(y);
        if (!c) return false;
        colors.insert(colors.end(),c,c+Width);
        auto a=nds_gpu3d_wide_attr_line(y);
        if (!a) return false;
        attrs.insert(attrs.end(),a,a+Width);
    }
    const auto mm=std::minmax_element(colors.begin(),colors.end());
    if (*mm.first==*mm.second) {
        std::cerr<<"Unexpected uniform raster\n";
        return false;
    }
    // Explicit portable little-endian records; no padding or pointers.
    for (const auto* buf : {&colors,&attrs})
        for (uint32_t v : *buf) for (unsigned b=0;b<4;++b) f.put(static_cast<char>(v>>(8*b)));
    return bool(f);
}
}
int main(int argc,char** argv) {
    if (argc==2 && std::string(argv[1])=="upstream") return archived_video_savestate_main();
    if (argc!=5) {
        std::cerr<<"Usage: create|restore INPUT_STATE OUTPUT_STATE OUTPUT_PIXELS\n";
        return 2;
    }
    NdsGpu3dSaveState s{}, reexport{};
    std::string error;
    bool ok=false;
    if (std::string(argv[1])=="create") {
        ok=render_grid()&&capture(argv[4])&&gpu3d_savestate_export(&s,&error)&&save_state(argv[3],s);
    } else if (std::string(argv[1])=="restore") {
        nds_vram_reset();
        nds_gpu3d_use_soft_renderer(false);
        nds_gpu3d_reset();
        if (!load_state(argv[2],s)) return 1;
        // Exercise the actual bridge with the renderer worker enabled. The
        // initial render's synchronization point precedes the state import.
        nds_gpu3d_set_threaded(true);
        nds_gpu3d_vcount144();
        ok=gpu3d_savestate_import(s,&error)&&nds_gpu3d_render_polygon_count()==Polygons
            &&capture(argv[4]);
        if (ok) ok=gpu3d_savestate_export(&reexport,&error)&&save_state(argv[3],reexport);
        nds_gpu3d_use_soft_renderer(false);
    }
    if (!ok) std::cerr<<"FAIL: bridge roundtrip "<<error<<"\n";
    return ok?0:1;
}
