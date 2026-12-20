#include "mobile_gestures.h"
#include <cassert>
#include <iostream>

using namespace por::mobile;
int main(){
    for(auto mode:{Mode::Touch,Mode::Focus}){
        for(auto size:{std::pair{2232,2484},std::pair{1080,2520},std::pair{2520,1080},std::pair{2484,2232},std::pair{720,890}}){
            auto l=make_layout(size.first,size.second,{mode,3,{28,203,20,56}});
            for(auto r:{l.top,l.bottom}){
                assert(r.x>=28 && r.y>=203 && r.w>0 && r.h>0);
                assert(r.x+r.w<=size.first-20 && r.y+r.h<=size.second-56);
                assert(std::abs(r.w/r.h-4.f/3)<.001f);
            }
            assert(l.controls.empty());
            assert(l.top.y+l.top.h<l.bottom.y || l.top.x+l.top.w<l.bottom.x);
        }
    }
    auto l=make_layout(2232,2484,{Mode::Touch,3,{0,156,0,0}});
    assert(l.bottom.w>1900 && l.top.w>950 && std::abs(l.bottom.w-2*l.top.w)<.01f);
    auto b=l.bottom,t=l.top;
    auto x=b.x+b.w*128.5f/256,y=b.y+b.h*96.5f/192;
    TouchControls g;
    g.configure(l,3,true);
    auto drain=[&](int n){while(n--)g.frameDone();};
    auto neutral=[&]{assert(!g.state().touch_down && !g.state().pressed);};
    g.down(1,x,y,5);g.tick(70);neutral();
    g.up(1,80);assert(g.state().touch_down && g.state().touch_x==128 && g.state().touch_y==96);
    drain(6);neutral();
    // Fast drags preserve the origin, destination and lift on different frames.
    g.down(1,x-250,y,100);g.move(1,x+250,y,120);g.up(1,125);
    assert(g.state().touch_x<128);drain(2);assert(g.state().touch_x>128);drain(4);neutral();
    g.down(1,x,y,200);g.tick(642);
    assert(g.state().pressed==L && !g.state().touch_down);drain(2);
    assert(g.state().pressed==L && g.state().touch_down);
    g.up(1,700);drain(4);assert(!g.state().touch_down && g.state().pressed==L);
    drain(5);neutral();
    for(auto key:{L,Up}){
        g.choose(key);
        for(int i=0;i<3;i++){
            g.down(i,x,y,710);g.up(i,730);
            drain(2);assert(g.state().pressed==key && g.state().touch_down);
            drain(8);assert(g.state().pressed==key && !g.state().touch_down);
        }
        g.choose(0);neutral();
    }
    g.down(1,x-250,y,800);g.down(2,x+250,y,840);
    g.move(1,x-400,y-100,860);g.move(2,x+100,y-100,860);
    g.tick(866);assert(g.state().pressed==Up && !g.state().touch_down);
    drain(2);assert(g.state().touch_x>128 && g.state().touch_y>96);
    g.up(2,900);drain(8);g.move(1,x,y,950);g.up(1,970);neutral();
    // Pinch and magnified reposition must issue no game commands.
    g.down(1,x-150,y,1000);g.down(2,x+150,y,1010);
    g.move(1,x-300,y,1100);g.move(2,x+300,y,1100);g.tick(1110);neutral();
    assert(g.bottomCrop().w==128 && g.bottomCrop().x==64);
    g.up(1,1120);g.up(2,1125);neutral();
    g.down(1,x-300,y,1130);g.down(2,x+300,y,1131);
    g.move(1,x-100,y,1150);g.move(2,x+500,y,1150);g.tick(1160);neutral();
    g.up(1,1170);g.up(2,1171);assert(g.bottomCrop().x<64);
    g.down(1,x,y,1200);g.up(1,1210);assert(g.state().touch_x==g.bottomCrop().x+64);
    g.reset();assert(g.bottomCrop().w==256);neutral();
    g.down(4,t.x+200,t.y+80,1211);g.move(4,t.x+30,t.y+80,1230);g.up(4,1240);
    assert(g.state().pressed==Right && !g.state().touch_down);drain(4);neutral();
    g.key(Down);assert(g.state().pressed==Down);drain(4);neutral();
    g.down(2,t.x+100,t.y+70,1250);g.up(2,1251);assert(g.focusRequested());
    g.configure(l,3,false);
    g.down(1,x,y,1500);g.tick(2020);assert(g.state().touch_down && !g.state().pressed);
    auto cover=make_layout(1080,2520,{Mode::Touch,3,{0,156,0,0}});
    g.configure(cover,3,true);g.up(1,2040);neutral();
    g.down(2,540,cover.top.y+200,2041);g.up(2,2060);
    assert(g.topCrop().w<256);neutral();
    g.down(3,540,cover.bottom.y+50,2070);g.cancel();g.up(3,2100);neutral();
    std::cout<<"Touch layout, gesture timing, range cycling, zoom coordinates and interruption checks passed.\n";
}
