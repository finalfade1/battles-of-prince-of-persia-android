#include "mobile_layout.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace por::mobile;

static bool near(float a,float b) { return std::abs(a-b)<.01f; }

int main(){
    const int upper[]={744,856,968,1210,1336};
    const int lower[]={2160,2048,1936,1694,1336};
    for(int i=0;i<5;++i){
        auto size=ScreenSize(i);
        Layout open=make_layout(2232,2484,{Mode::Touch,3,{0,156,0,0},size});
        assert(near(open.top.w,upper[i]) && near(open.bottom.w,lower[i]));
        Layout cover=make_layout(1080,2520,{Mode::Touch,3,{0,156,0,0},size});
        assert(near(cover.bottom.w,1026));
        auto old=make_layout(2232,2484,{Mode::BigScreen,3,{0,132,0,0},size});
        assert(near(old.top.w,old.bottom.w) && old.controls.size()==9);
    }

    int n=0;
    for(float d:{1.f,2.625f,3.f,4.f})
    for(int w=320;w<=1300;w+=13) for(int h=320;h<=1300;h+=13) {
        float prevSmall=0,prevLarge=w*d;
        Insets insets={7*d,66*d,11*d,17*d};
        for(int i=0;i<5;i++){
            auto size=ScreenSize(i);
            auto play=make_layout(w*d,h*d,{Mode::Touch,d,insets,size});
            auto focus=make_layout(w*d,h*d,{Mode::Focus,d,insets,size});
            Rect a=play.top,b=play.bottom;
            assert(a.w>=prevSmall-.01f && b.w<=prevLarge+.01f);
            assert(a.w<=b.w+.01f && (i!=4 || near(a.w,b.w)));
            assert(near(a.w,focus.bottom.w) && near(b.w,focus.top.w));
            assert(a.y+a.h<=b.y || a.x+a.w<=b.x);
            for(auto r:{a,b,focus.top,focus.bottom}){
                assert(r.w>0 && near(r.h,r.w*.75f));
                assert(r.x>=insets.left && r.y>=insets.top);
                assert(r.x+r.w<=w*d-insets.right && r.y+r.h<=h*d-insets.bottom);
            }
            auto start=to_ds_touch(play,b.x,b.y);
            auto end=to_ds_touch(play,b.x+b.w-.1f,b.y+b.h-.1f);
            assert(start && start->x==0 && start->y==0);
            assert(end && end->x==255 && end->y==191);
            assert(!to_ds_touch(play,a.x+a.w/2,a.y+a.h/2));
            prevSmall=a.w;prevLarge=b.w;++n;
        }
    }
    std::cout<<n<<" preset checks passed for aspect ratio, size order, focus, insets and touch edges.\n";
}
