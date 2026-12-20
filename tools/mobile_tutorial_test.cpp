// Exercise read-only tutorial detection without including any game data.
#include "mobile_tutorial.h"
#include "mobile_layout.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace por::mobile;

static bool intersects(Rect a,Rect b){
    return a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h;
}

int main(){
    std::vector<uint8_t> ram(0x400000);
    const uint32_t base=0x02000000, root=0x0213e040;
    auto put=[&](uint32_t addr,uint32_t val) {
        assert(addr>=base && addr-base<=ram.size()-4);
        std::memcpy(&ram.at(addr-base),&val,4);
    };
    TutorialReader reader(ram.data(),ram.size());
    assert(reader.read()==0);
    assert(TutorialReader(nullptr,ram.size()).read()==0);
    put(root,0x0212374c);
    for(uint32_t offset:{0u,0x7100u}){
        const uint32_t head=0x02010000+offset, node=head+0x100;
        const uint32_t panel=head+0x200, control=head+0x400, table=head+0x600;
        put(root+4,head);
        put(head+4,node);
        put(node,0x02122d64);
        put(node+4,root);
        put(node+16,control);
        put(control,0x02129434);
        put(control+40,panel);
        put(panel,0x02127dbc);
        put(panel+0xac,head+0x800);
        put(panel+0xc8,head+0x900);
        put(table-8,12);
        put(table-4,43);
        for(int i=0;i<43;++i){
            const uint32_t block=table+i*12;
            put(block,0x20202020);
            put(block+4,8);
            put(block+8,head+0x1000);
            put(node+20,block);
            put(panel+0xc4,block);
            for(uint32_t line:{3u,6u,8u}){
                put(panel+0xd8,line<<16);
                assert(reader.read()==100*(i+1)+int((line-1)/3));
            }
            put(panel+0xd8,9<<16);
            assert(reader.read()==0);
        }
        put(panel+0xd8,3<<16);
        assert(reader.read()==4300);
        assert(TutorialReader(ram.data(),ram.size()-1).read()==0);
        put(head+4,root); assert(reader.read()==0); // dismissed panel still in RAM
        put(head+4,head); assert(reader.read()==0); // cycle
        put(head+4,node); put(panel+0xc4,table); assert(reader.read()==0);
        put(panel+0xc4,table+42*12);put(table-4,42);assert(reader.read()==0);
        put(table-4,43);put(panel+0xc8,0);assert(reader.read()==0);
        put(control+40,0xffffffff);assert(reader.read()==0);
        put(root+4,base+ram.size()-4);assert(reader.read()==0);
    }

    int cases=0;
    for(int w=320;w<=1280;w+=32) for(int h=320;h<=1280;h+=32)
    for(auto mode:{Mode::Touch,Mode::Focus})
    for(int preset=0;preset<5;++preset) {
        auto l=make_layout(w*3,h*3,{mode,3,{20,198,33,52},ScreenSize(preset)});
        // Match integer truncation for the Android view and pixel rounding
        // for the SDL renderer, including fractional edges at small sizes.
        auto r=l.hint;
        r={std::floor(r.x),std::floor(r.y),std::floor(r.w),std::floor(r.h)};
        auto pixels=[](Rect b) {
            return Rect{std::round(b.x),std::round(b.y),std::round(b.w),std::round(b.h)};
        };
        assert(r.w>=70*3 && r.h>=24*3);
        assert(r.x>=20 && r.y>=198 && r.x+r.w<=3*w-33+.01f && r.y+r.h<=3*h-52+.01f);
        assert(!intersects(r,pixels(l.top)) && !intersects(r,pixels(l.bottom)));
        assert(!intersects(r,pixels(l.watermark)));
        ++cases;
    }
    auto cover=make_layout(1080,2520,{Mode::Touch,3,{0,156,0,0}});
    assert(cover.top.w==1026 && cover.bottom.w==1026);
    auto classic=make_layout(2232,2484,{Mode::BigScreen,3,{0,132,0,0}});
    assert(classic.hint.w==0 && classic.hint.h==0);
    std::cout<<"Tutorial IDs and pages, relocation, invalid pointers, dismissal and "
        <<cases<<" hint layouts passed.\n";
}
