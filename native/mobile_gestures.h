#pragma once
#include "mobile_layout.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace por::mobile {

// One DS pen. Delay committing a single contact until we know whether the
// player wants a tap, a drag, inspection or a two-finger camera gesture.
class TouchControls {
    struct Point { float x{}, y{}; };
    enum class Phase { Idle, Pending, Pen, Pair, Map, Zoom, Drain };
    struct Sample { InputState input; int frames; };
    Layout board;
    float dp=1;
    Phase phase=Phase::Idle;
    std::optional<int> first, second, upper;
    Point origin, pos, other, upperStart, upperPos, pairStart;
    uint32_t started=0;
    float span=0;
    Rect initialCrop;
    uint16_t tool=0, modifier=0;
    bool inspectHold=true, requestFocus=false, topLens=false;
    Rect crop{0,0,256,192}, info{0,0,256,192};
    std::deque<Sample> pending;
    InputState live{};
    uint16_t pulse=0;
    int pulseFrames=0;

    static float distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
    static Point middle(Point a,Point b){return {(a.x+b.x)/2,(a.y+b.y)/2};}
    static Rect bounded(float x,float y,float w){
        // Whole 4:3 texels so SDL's source rectangle and pen transform agree.
        w=std::clamp(std::round(w/4)*4,104.f,256.f);
        float h=w*.75f;
        return {std::clamp(std::round(x),0.f,256-w),std::clamp(std::round(y),0.f,192-h),w,h};
    }
    InputState stylus(Point p,uint16_t key) const {
        const Rect& b=board.bottom;
        float x=crop.x+(p.x-b.x)*crop.w/b.w, y=crop.y+(p.y-b.y)*crop.h/b.h;
        return {key,static_cast<uint16_t>(std::clamp(x,crop.x,crop.x+crop.w-1)),
                    static_cast<uint16_t>(std::clamp(y,crop.y,crop.y+crop.h-1)),true};
    }
    void enqueue(InputState s,int n){
        if(pending.size()<48) pending.push_back({s,n});
    }
    void begin(uint16_t key,InputState contact){
        modifier=key;
        if(key) enqueue({key},2);
        live=contact;
        enqueue(live,2);
    }
    void end(){
        // Preserve a fast drag's endpoint even if all events arrived in one frame.
        if(live.touch_down) enqueue(live,2);
        if(modifier) enqueue({modifier},2);
        enqueue({},2);
        live={};modifier=0;
    }
    void movePair(){
        Point center=middle(pos,other);
        float current=distance(pos,other);
        const float delta=std::abs(current-span);
        float travel=distance(center,pairStart);
        if(phase==Phase::Pair){
            // Android posts contacts one at a time. Wait until both have moved
            // before deciding whether a parallel drag is actually a pinch.
            if(delta>14*dp && delta>=travel*1.45f) phase=Phase::Zoom;
            else if(travel>10*dp && delta<travel*1.45f)
                phase=initialCrop.w<256 ? Phase::Zoom : Phase::Map;
            else return;
        }
        const Rect& b=board.bottom;
        if(phase==Phase::Zoom){
            float w=initialCrop.w*span/std::max(current,dp);
            w=std::clamp(std::round(w/4)*4,104.f,256.f);
            float x=initialCrop.x+((pairStart.x-b.x)*initialCrop.w-(center.x-b.x)*w)/b.w;
            float y=initialCrop.y+((pairStart.y-b.y)*initialCrop.h-(center.y-b.y)*w*.75f)/b.h;
            crop=bounded(x,y,w);
        }else if(phase==Phase::Map){
            // Pull the map under the fingers. The game accelerates away from center.
            InputState s{Up,static_cast<uint16_t>(std::clamp(128.f+(pairStart.x-center.x)*720/b.w,1.f,254.f)),
                            static_cast<uint16_t>(std::clamp(96.f+(pairStart.y-center.y)*540/b.h,1.f,190.f)),true};
            if(!live.touch_down) begin(Up,s);
            else live=s;
        }
    }
public:
    void configure(Layout l,float density,bool hold){
        board=std::move(l); dp=density;inspectHold=hold;reset();
    }
    void cancel(){
        first.reset();second.reset();upper.reset();phase=Phase::Idle;
        pending.clear();live={};modifier=pulse=0;pulseFrames=0;requestFocus=false;
    }
    void reset(){
        cancel();crop=info={0,0,256,192};topLens=false;
    }
    void choose(uint16_t key){
        if(tool!=key){cancel();tool=key;}
    }
    void key(uint16_t k){
        if(!pulseFrames){pulse=k;pulseFrames=4;}
    }
    bool focusRequested() const {return requestFocus;}
    Rect bottomCrop() const {return crop;}
    Rect topCrop() const {return info;}
    InputState state() const {
        InputState s=pending.empty()?live:pending.front().input;
        s.pressed|=tool|pulse;
        return s;
    }
    void tick(uint32_t now){
        if(phase==Phase::Pair||phase==Phase::Map||phase==Phase::Zoom){movePair();return;}
        if(phase!=Phase::Pending) return;
        const bool drag=distance(origin,pos)>7*dp;
        if(!tool && ((!drag && now-started < (inspectHold?440u:100u)) || (drag && now-started<72u))) return;
        uint16_t k=tool ? tool : (!drag && inspectHold ? L : 0);
        begin(k,stylus(origin,k));phase=Phase::Pen;
        live=stylus(pos,k);
    }
    void frameDone(){
        if(!pending.empty() && --pending.front().frames==0) pending.pop_front();
        if(pulseFrames && --pulseFrames==0) pulse=0;
    }
    void down(int id,float x,float y,uint32_t now){
        if(!std::isfinite(x)||!std::isfinite(y)||first==id||second==id||upper==id)return;
        if(board.top.contains(x,y)&&!upper){
            upper=id;upperStart=upperPos={x,y};return;
        }
        if(!board.bottom.contains(x,y))return;
        if(phase==Phase::Idle){
            first=id;origin=pos={x,y};started=now;phase=Phase::Pending;
            if(tool)tick(now);
        }else if(phase==Phase::Pending && !tool){
            second=id;other={x,y};pairStart=middle(pos,other);
            span=std::max(dp,distance(pos,other));initialCrop=crop;phase=Phase::Pair;
        }
    }
    void move(int id,float x,float y,uint32_t now){
        if(!std::isfinite(x)||!std::isfinite(y))return;
        if(upper==id){
            if(topLens) info=bounded(info.x+(upperPos.x-x)*info.w/board.top.w,
                                    info.y+(upperPos.y-y)*info.h/board.top.h,info.w);
            upperPos={x,y};return;
        }
        if(first==id)pos={x,y};
        else if(second==id)other={x,y};
        else return;
        if(phase==Phase::Pending)tick(now);
        else if(phase==Phase::Pen)live=stylus(pos,modifier);
    }
    void up(int id,uint32_t now){
        if(upper==id){
            upper.reset();
            float dx=upperPos.x-upperStart.x,dy=upperPos.y-upperStart.y;
            if(!topLens && std::abs(dx)>24*dp && std::abs(dx)>std::abs(dy))key(dx<0?Right:Left);
            else if(!first&&!second && distance(upperPos,upperStart)<10*dp){
                if(std::abs(board.top.w-board.bottom.w)<1){
                    topLens=!topLens;
                    info=topLens ? bounded(52,39,152) : Rect{0,0,256,192};
                }else requestFocus=true;
            }
            return;
        }
        if(first!=id && second!=id)return;
        if(phase==Phase::Pair||phase==Phase::Map||phase==Phase::Zoom)movePair();
        if(phase==Phase::Pending){
            tick(now);
            if(phase==Phase::Pending){
                begin(0,stylus(origin,0));live=stylus(pos,0);phase=Phase::Pen;
            }
        }
        if(phase==Phase::Pen||phase==Phase::Map)end();
        if(first==id)first.reset();
        if(second==id)second.reset();
        phase=(first||second)?Phase::Drain:Phase::Idle;
    }
};
} // namespace por::mobile
