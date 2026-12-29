#include <pthread.h>
#include <sys/resource.h>
#include <atomic>
static std::atomic<unsigned> signals{};
extern "C" void __real__ZNSt18condition_variable10notify_oneEv(void*);
extern "C" void __wrap__ZNSt18condition_variable10notify_oneEv(void* c){
    ++signals;
    return __real__ZNSt18condition_variable10notify_oneEv(c);
}
#include "gpu2d.h"
#include "vram.h"
#include "emu_profile.h"
#include "host_profile.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <cstring>
#include <array>
namespace nds_emu_detail {NdsEmuProfile g_profile{}; uint8_t g_cur{}; uint64_t g_last{};}
namespace nds_dispatch_timing_detail {uint64_t g_overhead_ticks{};}
void nds_hostprof_register_current_thread(NdsHostProfRole){}
void nds_hostprof_unregister_current_thread(){}
uint16_t nds_powercontrol9(){return 0x8000;}
uint32_t nds_video_read(int,uint32_t,uint32_t){return 0;}
uint32_t nds_vram_read_bg(int,uint32_t a,uint32_t){return a*17;}
uint32_t nds_vram_read_obj(int,uint32_t,uint32_t){return 0;}
uint32_t nds_vram_read_bg_extpal(int,uint32_t,uint32_t){return 0;}
uint32_t nds_vram_read_obj_extpal(int,uint32_t,uint32_t){return 0;}
alignas(64) static uint8_t bank[131072],pal[2][2048],zero[2048];
const uint8_t* nds_vram_renderer_palette(int e){return pal[e];}
const uint8_t* nds_vram_renderer_oam(int){return zero;}
const NdsVramRendererView* nds_vram_renderer_view(int){return nullptr;}
bool nds_vram_lcdc_mapped(unsigned){return true;}
uint8_t* nds_vram_bank_data(unsigned){return bank;}
unsigned writes;
void nds_vram_note_capture_write(){++writes;}
bool nds_gpu3d_display_readback_latency(){return false;}
const uint32_t* nds_gpu3d_line(int){return nullptr;}
uint16_t nds_gpu3d_output_width(){return 256;}
bool nds_gpu3d_projection_has_perspective(){return false;}
const uint32_t* nds_gpu3d_wide_line(int){return nullptr;}
const uint32_t* nds_gpu3d_wide_attr_line(int){return nullptr;}
uint16_t nds_gpu3d_render_xpos(){return 0;}
uint32_t nds_gpu3d_render_polygon_count(){return 0;}
bool nds_title_patches_mph_adaptive_centered_native(){return false;}
void nds_gpu3d_set_render_xpos(uint16_t){}
int main(int argc,char** argv){
 unsigned workers=argc>1?std::atoi(argv[1]):2;
 nds_gpu2d_set_threaded(workers!=0,workers);
 nds_gpu2d_reset();
 uint64_t h=1469598103934665603ull;
 auto hash=[&](const void* p,size_t n){auto b=(const uint8_t*)p;for(size_t i=0;i<n;i++)h=(h^b[i])*1099511628211ull;};
 if(nds_gpu2d_threaded()!=(workers!=0)) return 3;
 unsigned spacing=argc>2?std::atoi(argv[2]):0;
 using clock=std::chrono::steady_clock;
 long long micros=0;
 long long cpu=0;auto ns=[](){timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec*1000000000ll+t.tv_nsec;};
 for(unsigned f=0;f<30;f++){
   for(unsigned e=0;e<2;e++)for(unsigned i=0;i<2048;i++)pal[e][i]=(f*17+e*37+i*13)&255;
   nds_gpu2d_write(0x04000000,0x10000,4);
   nds_gpu2d_write(0x04001000,0x10000,4);
   if(f%10==0)nds_gpu2d_write(0x04000064,0x80300000u,4);
   auto begin=clock::now();
   auto startCpu=ns();
   nds_gpu2d_start_frame();
   for(int y=0;y<192;y++){
     if(spacing){
         auto until=clock::now()+std::chrono::microseconds(spacing);
         while(clock::now()<until) std::atomic_signal_fence(std::memory_order_seq_cst);
     }
     nds_gpu2d_render_scanline(y);
     if((f%3==1 && y%17==0)||(f%3==2 && ((y&1)==((f/3)&1))))nds_gpu2d_drain(NDS_GPU2D_FENCE_FRAME);
   }
   nds_gpu2d_vblank();nds_gpu2d_finish_frame();
   micros+=std::chrono::duration_cast<std::chrono::microseconds>(clock::now()-begin).count();
   cpu+=ns()-startCpu;
   for(unsigned e=0;e<2;e++)hash(nds_gpu2d_framebuffer(e),256*192*4);
   hash(bank,sizeof(bank));
 }
 nds_gpu2d_shutdown_workers();
 printf("hash=%016llx writes=%u\n",(unsigned long long)h,writes);
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);
 printf("signals=%u voluntary_switches=%ld render_loop_us=%lld producer_cpu_us=%lld\n",signals.load(),ru.ru_nvcsw,micros,cpu/1000);
 return writes==576?0:1;
}
