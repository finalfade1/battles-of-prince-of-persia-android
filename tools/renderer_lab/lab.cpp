// Original synthetic scenes, not a reconstruction of any commercial game.
#include "lab.h"
#include "NDS.h"
#include "GPU3D_Soft.h"
#include "ReferenceSoftRenderer.h"
#include "fence_test.h"
#include "mobile_audio.h"
#include "mobile_recovery_trace.h"
#include "recovery_model.h"
#include "NdsScanlineWaitTelemetry.h"
#include <cstdlib>
#include <thread>
#include <time.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <memory>
#include <numeric>
#include <random>
#include <sstream>
#include <vector>

namespace {
using namespace melonDS;
using Clock=std::chrono::steady_clock;
struct Point { int x,y; };
struct Scene {
    const char* name;
    unsigned width, count;
    unsigned disp, flags;
};
enum : unsigned { Dense=1, Textured=2, Diverse=4, Empty=8, Occluded=16, Visible=32, Equal=64, Shaded=128, FlatW=256, OpaqueMix=512, TextureMix=1024, TextureReuse=2048 };
constexpr Scene scenes[] = {
    {"light triangles",256,32,0,0},
    {"dense overlap",256,160,(1u<<3)|(1u<<4)|(1u<<5),Dense|Diverse},
    {"small animated polygons",256,1600,(1u<<3)|(1u<<4),Diverse},
    {"very sparse geometry",256,2048,0,Diverse},
    {"textured effects",256,720,(1u<<0)|(1u<<3)|(1u<<4)|(1u<<7),Textured|Diverse},
    {"wide geometry",448,1000,(1u<<3)|(1u<<4)|(1u<<5),Diverse},
    {"occluded Z layers",256,96,(1u<<4),Dense|Occluded},
    {"visible Z layers",256,64,0,Dense|Visible},
    {"dense textured blend",256,96,(1u<<0)|(1u<<1)|(1u<<3)|(1u<<4)|(1u<<5)|(1u<<7),Dense|Textured|Diverse|Shaded},
    {"equal Z and W depth",256,256,(1u<<0)|(1u<<3)|(1u<<4),Textured|Diverse|Equal},
    {"opaque linear layers",256,48,0,Dense|Visible|FlatW},
    {"opaque mixed gates",256,96,(1u<<3)|(1u<<4)|(1u<<5),Dense|Diverse|OpaqueMix},
    {"visible magnified texture",256,48,(1u<<0)|(1u<<3),Dense|Visible|TextureReuse},
    {"mixed texture formats",256,160,(1u<<0)|(1u<<1)|(1u<<3)|(1u<<4)|(1u<<7),Textured|Diverse|Shaded|TextureMix},
    {"empty recovery",256,0,0,Empty},
};
static constexpr unsigned Height=192;
struct Fixture {
    std::unique_ptr<NDS> nds=std::make_unique<NDS>();
    GPU& gpu=nds->GPU;
    std::vector<std::array<Vertex,4>> vertices;
    std::vector<Polygon> polygons;
    void set(const Scene& s,unsigned frame) {
        auto& g=gpu.GPU3D;
        g.RenderDispCnt=s.disp | ((s.flags&OpaqueMix)&&(frame%2)?(1u<<1):0);
        g.RenderAlphaRef=(s.flags&OpaqueMix)?(frame%4==0?31:(frame%4==1?30:0)):((s.flags&Shaded)?8:0);
        g.RenderClearAttr1=0x3f1f0421;
        g.RenderClearAttr2=0x00007fff;
        g.RenderFogColor=0x1f000000u|0x4210u;
        g.RenderFogOffset=0x00000100;
        g.RenderFogShift=3;
        for (unsigned i=0;i<34;++i) g.RenderFogDensityTable[i]=static_cast<uint8_t>(std::min(127u,i*3));
        for (unsigned i=0;i<8;++i) g.RenderEdgeTable[i]=static_cast<uint16_t>(0x1fu | ((i*3u)<<5));
        for (unsigned i=0;i<32;++i) g.RenderToonTable[i]=static_cast<uint16_t>(i | ((31-i)<<5) | (i<<10));
        g.RenderFrameIdentical=false;
        g.AbortFrame=false;
        // A procedural direct-color checker texture, no imported imagery.
        for(unsigned y=0;y<8;++y) for(unsigned x=0;x<8;++x) {
            uint16_t v=static_cast<uint16_t>(0x8000u|((x*4u)&31u)|((y*4u&31u)<<5)|((((x+y)%8)*4u)<<10));
            std::memcpy(gpu.VRAMFlat_Texture+(y*8+x)*2,&v,2);
        }
        // Isolated synthetic texture slots, addresses and palette content.
        // Change every fresh frame, never change while a worker is active.
        if(s.flags&TextureMix) {
            std::mt19937 bits(0x79aa3u+frame);
            for(unsigned i=0x1000;i<0x5000;++i) gpu.VRAMFlat_Texture[i]=static_cast<u8>(bits());
            for(unsigned i=0x20000;i<0x22800;++i) gpu.VRAMFlat_Texture[i]=static_cast<u8>(bits());
            for(unsigned i=0;i<0x20000;++i) gpu.VRAMFlat_TexPal[i]=static_cast<u8>(bits());
        }
        vertices.assign(s.count,{});
        polygons.assign(s.count,{});
        g.RenderNumPolygons=s.count;
        std::mt19937 rng(0x27182u + frame*103u+s.count*37u);
        for (unsigned i=0;i<s.count;++i) {
            auto& p=polygons[i]; auto& vs=vertices[i];
            // Stay inside the target surface; vary footprint and orientation.
            int w=(s.flags&Dense)?int(s.width*2/3):4+int(rng()%22);
            int h=(s.flags&Dense)?130:2+int(rng()%16);
            if(s.count==2048) {w=2+int(rng()%4);h=1+int(rng()%3);}
            int x=int(rng()%(s.width-w)), y=int(rng()%(Height-h));
            if(i%97==0) y=0;
            if(i%101==0) y=Height-h;
            if(s.flags&(Occluded|Visible)) { x=36; y=20; }
            bool horizontal=(s.flags&Diverse)&&i%79==0;
            if(horizontal) h=0;
            bool triangle=(i%3==0)&&!horizontal&&!(s.flags&(Occluded|Visible));
            std::array<Point,4> pts{Point{x,y},Point{x,y+h},Point{x+w,y+h},Point{x+w,y}};
            unsigned n=4;
            if(triangle) { pts={Point{x+w/2,y},Point{x,y+h},Point{x+w,y+h},Point{0,0}}; n=3; }
            bool facing=(i%2==0);
            if(!facing) std::reverse(pts.begin()+1,pts.begin()+n);
            p.NumVertices=n; p.FacingView=facing;
            p.Degenerate=(s.flags&Diverse)&&i%131==0&&!horizontal;
            p.Type=horizontal?1:0;
            p.VTop=0; p.VBottom=0;
            for(unsigned j=0;j<n;++j) {
                auto& v=vs[j];
                v.FinalPosition[0]=pts[j].x;v.FinalPosition[1]=pts[j].y;
                v.HiresPosition[0]=pts[j].x*16;v.HiresPosition[1]=pts[j].y*16;
                v.FinalColor[0]=int((rng()%32)*16+15);
                v.FinalColor[1]=int((rng()%32)*16+15);
                v.FinalColor[2]=int((rng()%32)*16+15);
                v.TexCoords[0]=static_cast<int16_t>((j%2)*112);
                v.TexCoords[1]=static_cast<int16_t>((j/2)*112);
                if(s.flags&TextureMix) {
                    v.TexCoords[0]=static_cast<s16>((j%2)*768-256+int(i%31));
                    v.TexCoords[1]=static_cast<s16>((j/2)*640-192-int(i%17));
                }
                p.Vertices[j]=&v;
                p.FinalZ[j]=static_cast<int32_t>(0x050000u+(i%128u)*0x5000u+(j%2)*0x100u);
                p.FinalW[j]=(s.flags&FlatW)?0x1000:0x1000+(int((i+j)%4)*0x80);
                if(s.flags&Occluded) p.FinalZ[j]=0x10000+i*0x8000+j*0x1000;
                if(s.flags&Visible) p.FinalZ[j]=0x800000-i*0x8000+j*0x800;
                if(s.flags&Equal) p.FinalZ[j]=0x500000+(i%3)*0x100+(j%2)*0x100;
                if(s.flags&(Equal|Shaded)) p.FinalW[j]+=j*17+1;
                if(pts[j].y<pts[p.VTop].y)p.VTop=j;
                if(pts[j].y>pts[p.VBottom].y)p.VBottom=j;
            }
            p.YTop=pts[p.VTop].y;p.YBottom=pts[p.VBottom].y;
            p.XTop=pts[p.VTop].x;p.XBottom=pts[p.VBottom].x;
            p.WBuffer=(s.flags&Diverse)&&i%9==0;
            // Use depth values in the W-buffer range for those polygons.
            if(p.WBuffer) for(unsigned j=0;j<n;++j)p.FinalZ[j]=p.FinalW[j];
            unsigned alpha=31;
            if((s.flags&Diverse)&&i%7==0)alpha=12;
            if((s.flags&Diverse)&&i%23==0)alpha=0;
            p.Translucent=alpha>0&&alpha<31;
            p.Attr=((i%63u)<<24)|(alpha<<16);
            if((s.flags&Diverse)&&i%11==0)p.Attr|=1u<<15;
            if((s.flags&Equal)&&i%3==0)p.Attr|=1u<<14;
            if((s.flags&Shaded)&&i%3==0)p.Attr|=2u<<4;
            if(s.flags&OpaqueMix) {p.Attr|=(i%4u)<<4;p.TexParam=7u<<26;} // texture parameter present but disabled; all blend modes
            if((s.flags&Shaded)&&i%5==0)p.Attr|=1u<<11;
            if((s.flags&Textured)&&i%2==0)p.TexParam=7u<<26; // 8x8 direct color
            if(s.flags&TextureReuse) p.TexParam=7u<<26;
            if(s.flags&TextureMix) {
                unsigned format=1+i%7;
                p.TexParam=(format<<26)|((0x1000+0x800*(format-1))>>3)|((i%16u)<<16)
                           | ((i%2u)<<20) | (((i/2)%2u)<<23) | (((i/4)%2u)<<29);
                p.TexPalette=(i%31u)*8;
                p.Attr=(p.Attr&~0x30u)|((i%4u)<<4);
            }
            // Ordered shadow mask followed by a shadow polygon, same geometry
            // mechanisms as other test polygons. Random synthetic scene only.
            if((s.flags&Diverse)&&i%67==1) {p.IsShadowMask=true;p.Attr=(p.Attr&0x00ffffcfu)|(3u<<4);}
            if((s.flags&Diverse)&&i%67==2) {p.IsShadow=true;p.Attr=(p.Attr&~(3u<<4))|(3u<<4);}
            g.RenderPolygonRAM[i]=&p;
        }
        for(unsigned i=s.count;i<g.RenderPolygonRAM.size();++i)g.RenderPolygonRAM[i]=nullptr;
    }
};
enum Mode { Inline, Jump, Stream };
const char* mode_name(Mode mode) { return mode==Inline?"inline":mode==Jump?"threaded-jump":"threaded-stream"; }
template<class Renderer>
void render(Renderer& r,GPU& gpu,Mode mode) {
    r.RenderFrame(gpu);
    if(mode==Stream) {
        // Emulate a consumer asking for every scanline as it becomes needed.
        for(unsigned y=0;y<Height;++y) (void)r.GetLine(y);
    } else
        (void)r.GetLine(80);
    r.VCount144(gpu);
}
template<class Renderer>
bool validate_live_rows(Renderer& r,GPU& gpu,unsigned width,Mode mode) {
    std::vector<unsigned> rows;
    if(mode==Stream) for(unsigned y=0;y<Height;++y)rows.push_back(y);
    else rows={80,0,32,127,80,190,191};
    std::vector<uint32_t> snapshot(rows.size()*width*6);
    r.RenderFrame(gpu);
    for(unsigned i=0;i<rows.size();++i) {
        auto y=rows[i]; (void)r.GetLine(y);
        for(unsigned layer=0;layer<2;++layer) for(unsigned channel=0;channel<3;++channel) {
            auto dst=snapshot.data()+(i*6+layer*3+channel)*width;
            std::copy_n(r.LabLine(y,layer,channel),width,dst);
        }
    }
    r.VCount144(gpu);
    // A prematurely released line would differ from its finalized snapshot.
    for(unsigned i=0;i<rows.size();++i)
      for(unsigned layer=0;layer<2;++layer) for(unsigned channel=0;channel<3;++channel) {
          auto src=snapshot.data()+(i*6+layer*3+channel)*width;
          if(!std::equal(src,src+width,r.LabLine(rows[i],layer,channel))) return false;
      }
    return true;
}
struct Digest { uint64_t color=1469598103934665603ull, attr=1469598103934665603ull; unsigned changed=0; };
template<class A,class B>
bool compare_frame(A& a,B& b,unsigned width,Digest& d,std::string& mismatch) {
    for(unsigned y=0;y<Height;++y) {
        const auto* ac=a.GetLine(y);const auto* bc=b.GetLine(y);
        const auto* aa=a.GetAttrLine(y);const auto* ba=b.GetAttrLine(y);
        std::array<const uint32_t*,4> ab{a.LabLine(y,0,2),a.LabLine(y,1,0),a.LabLine(y,1,1),a.LabLine(y,1,2)};
        std::array<const uint32_t*,4> bb{b.LabLine(y,0,2),b.LabLine(y,1,0),b.LabLine(y,1,1),b.LabLine(y,1,2)};
        for(unsigned x=0;x<width;++x) {
            for(unsigned k=0;k<4;++k) if(ab[k][x]!=bb[k][x]) {
                std::ostringstream m; m<<"row="<<y<<" column="<<x<<" depth/hidden channel="<<k
                  <<" value="<<std::hex<<ab[k][x]<<"/"<<bb[k][x]; mismatch=m.str();return false;
            }
            if(ac[x]!=bc[x]||aa[x]!=ba[x]) {
                std::ostringstream m;m<<"row="<<y<<" column="<<x
                  <<" color="<<std::hex<<ac[x]<<"/"<<bc[x]
                  <<" attr="<<aa[x]<<"/"<<ba[x];mismatch=m.str();return false;
            }
            d.color=(d.color^ac[x])*1099511628211ull;
            d.attr=(d.attr^aa[x])*1099511628211ull;
            // A non-clear polygon ID proves the scene actually rendered.
            if((aa[x]>>24&0x3f)!=0x3f)d.changed++;
        }
    }
    return true;
}
struct Timing { double wall, cpu; };
static uint64_t thread_cpu_ns() {
    timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);
    return uint64_t(t.tv_sec)*1000000000ull+uint64_t(t.tv_nsec);
}
template<class Renderer>
Timing measure(Renderer& r,GPU& gpu,Mode mode) {
    const auto cpu0=mode==Inline?thread_cpu_ns():0;
    auto t=Clock::now();render(r,gpu,mode);
    const double wall=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
    const double cpu=(mode==Inline?thread_cpu_ns()-cpu0:r.LabWorkerCpuNs())/1e6;
    return {wall,cpu};
}
struct Stats {
    std::vector<double> samples;
    double median() const { auto c=samples;std::sort(c.begin(),c.end());return c[c.size()/2]; }
    double max() const { return *std::max_element(samples.begin(),samples.end()); }
    double p95() const {auto c=samples;std::sort(c.begin(),c.end());return c[(c.size()*95+99)/100-1];}
};
static void summary(std::ostringstream& o,const char* mode,const char* scene,const Stats& a,const Stats& b,const Stats& ac,const Stats& bc) {
    o<<mode<<" | "<<scene<<" | n="<<a.samples.size()
     <<" | median_ms="<<a.median()<<"/"<<b.median()
     <<" | p95_ms="<<a.p95()<<"/"<<b.p95()
     <<" | peak_ms="<<a.max()<<"/"<<b.max()<<" | cpu_median_ms="<<ac.median()<<"/"<<bc.median()<<" | cpu_p95_ms="<<ac.p95()<<"/"<<bc.p95()<<"\n";
}
}
// Same actual renderer trace for every policy, with no repeated rendering
// between policies. Only the virtual recovery policy differs.
namespace {
using recovery033::Pre;
using recovery033::Heavy;
using recovery033::Total;
using recovery033::phase_at;
constexpr const char* phase_name[]={"pre-light","heavy-burst","post-light"};
const Scene& scene_at(unsigned i) {
    if(i<Pre)return scenes[0];
    if(i<Pre+Heavy) {
        constexpr unsigned heavy[]={1,7,8,12};
        return scenes[heavy[(i-Pre)%4]];
    }
    return (i%3)?scenes[0]:scenes[3];
}
struct Collected {
    std::array<Stats,3> wall,cpu;
    std::vector<Timing> samples;
};
bool replay033(std::ostringstream& out,const Collected& trace) {
    using namespace recovery033;
    for(bool sustained:{false,true}){
        std::vector<uint64_t> core;
        for(unsigned i=0;i<trace.samples.size();++i){
            uint64_t extra=5000;
            if(sustained&&phase_at(i)==2&&i<Pre+Heavy+30)extra+=15000;
            core.push_back(uint64_t(trace.samples[i].wall*1000.0)+extra);
        }
        for(Policy p:{Legacy,Cadence,Display,Both}){
            auto r=run(core,p,{1024,1800,false,0});
            if(!r.valid)return false;
            row(out,sustained?"030-extra-post-CPU":"030-renderer-only",p,r);
        }
    }
    return true;
}
}
std::string run_renderer_lab(unsigned trials) {
    const auto fence_status=test_scanline_fence();
    if(fence_status.rfind("PASS:",0)!=0)return fence_status;
    if(!recovery033::self_test())return "FAIL: recovery replay invariant";
    std::ostringstream matrix;matrix<<std::fixed<<std::setprecision(3);
    if(!recovery033::matrix(matrix))return "FAIL: stress matrix invariant";
    const bool attrib_lab=std::getenv("NDS_ATTRIB_LAB")!=nullptr;
    melonDS::NdsScanlineWaitEnable(attrib_lab);
    const auto attrib_before=melonDS::NdsScanlineWaitSnapshot();
    unsigned repetitions=std::max(1u,std::min(trials,3u));
    uint64_t framepairs=0,pixels=0,hash=1469598103934665603ull;
    std::ostringstream out;out<<std::fixed<<std::setprecision(3);
    for(Mode mode:{Jump,Stream})for(unsigned trial=0;trial<repetitions;++trial) {
        Fixture a,b;
        auto base=std::make_unique<ReferenceSoftRenderer>();
        auto opt=std::make_unique<SoftRenderer>();
        base->Reset(a.gpu);opt->Reset(b.gpu);
        base->LabInitStencil();opt->LabInitStencil();
        a.set(scenes[0],0);b.set(scenes[0],0);
        base->SetThreaded(true,a.gpu);opt->SetThreaded(true,b.gpu);
        base->VCount144(a.gpu);opt->VCount144(b.gpu);
        Collected ca,cb;
        for(unsigned i=0;i<Total;++i){
            const auto& s=scene_at(i);unsigned p=phase_at(i);
            base->SetRenderWidth(s.width);opt->SetRenderWidth(s.width);
            a.set(s,i+trial*Total);b.set(s,i+trial*Total);
            Timing ta{},tb{};
            if((i+trial)%2==0){ta=measure(*base,a.gpu,mode);tb=measure(*opt,b.gpu,mode);}
            else{tb=measure(*opt,b.gpu,mode);ta=measure(*base,a.gpu,mode);}
            ca.wall[p].samples.push_back(ta.wall);ca.cpu[p].samples.push_back(ta.cpu);ca.samples.push_back(ta);
            cb.wall[p].samples.push_back(tb.wall);cb.cpu[p].samples.push_back(tb.cpu);cb.samples.push_back(tb);
            Digest d;std::string mismatch;
            if(!compare_frame(*base,*opt,s.width,d,mismatch))return "FAIL: burst frame "+std::to_string(i)+" "+s.name+" "+mismatch;
            if(s.count&&d.changed==0)return "FAIL: burst scene rendered no polygon";
            hash=(hash^d.color)*1099511628211ull;hash=(hash^d.attr)*1099511628211ull;
            ++framepairs;pixels+=s.width*Height;
        }
        out<<mode_name(mode)<<" | repetition="<<trial+1<<"\n";
        for(unsigned p=0;p<3;++p)summary(out,mode_name(mode),phase_name[p],ca.wall[p],cb.wall[p],ca.cpu[p],cb.cpu[p]);
        if(!replay033(out,cb))return "FAIL: measured-trace policy replay invariant";
        base->SetThreaded(false,a.gpu);opt->SetThreaded(false,b.gpu);
    }
    std::ostringstream header;
    header<<"PASS: burst-sequence renderer color + attribute + depth (both layers) parity\n"
          <<"frame_pairs="<<framepairs<<" buffer_words_compared="<<pixels*6<<" digest="<<std::hex<<hash<<std::dec<<"\n"
          <<fence_status<<"PASS: sample conservation, bounded skips, callback and forced-stall recovery checks\n"
          <<"027 control / 030 cumulative renderer (031 excluded). Identical measured 030 trace replayed under four synthetic policies.\n"
          <<"Model only: 547 samples/frame @32728Hz; measured-trace replay 1024-frame pulls, fixed +5ms core, +15ms first 30 post-burst frames in extra-CPU scenario, 1.8ms draw. 1ms pacing polls. No device audio or gameplay. Candidate cadence permits one callback of high-water slack and sleeps only at/above steady reserve; display changes bounded skipping. Stress matrix = 128 scenarios per policy (four core severities, two recovery loads, four quantum sizes 1024-8192, two presentation costs, two jitter settings). Missing = simulated audio samples per channel; paused = model time playback held. Settle is six playback-active, unskipped headroom frames, not actual frame cadence.\n"
          <<matrix.str();
    if(attrib_lab){
        const auto a=melonDS::NdsScanlineWaitSnapshot();
        header<<"034 actual scanline slow-path observations="<<a.paths-attrib_before.paths
            <<" elapsed_ns="<<a.elapsed_ns-attrib_before.elapsed_ns<<" (calling thread only)\n";
        melonDS::NdsScanlineWaitEnable(false);
    }
    return header.str()+out.str();
}
