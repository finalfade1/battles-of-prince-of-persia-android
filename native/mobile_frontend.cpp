#include "mobile_frontend.h"
#include "mobile_layout.h"
#include "mobile_gestures.h"
#include "io.h"
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <string>
#if defined(__ANDROID__)
#include <jni.h>
#include "state.h"
#include "mobile_tutorial.h"
#include "mobile_stretch.h"
#include <cstdio>
#endif

namespace {
std::atomic<int> safe_left{0},safe_top{0},safe_right{0},safe_bottom{0};
std::atomic<float> density{1};
std::atomic<int> screen_size{2};
std::atomic<bool> big_screen{true}, paused{false};
std::atomic<unsigned> actions{0}, configuration{0};
std::atomic<bool> touch_mode{false}, hold_info{true};
std::atomic<uint16_t> selected_tool{0};
por::mobile::TouchControls gestures;
bool touch_layout=false, focus=false;
constexpr int command_base=0x425000;
por::mobile::Layout layout;
por::mobile::InputRouter router(layout);
int current_w=0,current_h=0;
unsigned current_configuration=~0u;
#if defined(__ANDROID__)
std::mutex hint_mutex;
int hint_code=0;
SDL_Rect hint_bounds{};
int hint_w=0,hint_h=0;
void publish_hint() {
    int code=0;
    if(touch_layout && !paused.load()){
        BusRegion ram{};
        if(bus_get_region("mainram",&ram))
            code=por::mobile::TutorialReader(ram.ptr,ram.len).read();
    }
    std::lock_guard<std::mutex> lock(hint_mutex);
    hint_code=code;
    hint_w=current_w;hint_h=current_h;
    const auto& r=layout.hint;
    hint_bounds={int(r.x),int(r.y),int(r.w),int(r.h)};
}
#endif
std::mutex status_mutex;
std::string last_status;
bool pen_latched=false;
unsigned pen_frames=0;
uint16_t pen_x=0,pen_y=0;
SDL_Texture* controls_texture=nullptr;
SDL_Renderer* controls_renderer=nullptr;
bool controls_dirty=true, controls_attempted=false;
uint16_t controls_pressed=0;

void reset_controls_cache() {
    if(controls_texture)SDL_DestroyTexture(controls_texture);
    controls_texture=nullptr;controls_dirty=true;controls_attempted=false;
}

SDL_Rect rect(const por::mobile::Rect& r) {
    return {static_cast<int>(std::lround(r.x)),static_cast<int>(std::lround(r.y)),
            static_cast<int>(std::lround(r.w)),static_cast<int>(std::lround(r.h))};
}
const char* glyph(char ch) {
    switch(ch) {
    case 'A':return "01110100011000111111100011000110001";
    case 'B':return "11110100011000111110100011000111110";
    case 'D':return "11110100011000110001100011000111110";
    case 'E':return "11111100001000011110100001000011111";
    case 'F':return "11111100001000011110100001000010000";
    case 'I':return "11111001000010000100001000010011111";
    case 'L':return "10000100001000010000100001000011111";
    case 'N':return "10001110011010110011100011000110001";
    case 'P':return "11110100011000111110100001000010000";
    case 'R':return "11110100011000111110101001001010001";
    case 'S':return "01111100001000001110000010000111110";
    case 'T':return "11111001000010000100001000010000100";
    case 'C':return "01111100001000010000100001000001111";
    case 'X':return "10001100010101000100010101000110001";
    case 'Y':return "10001100010101000100001000010000100";
    case '1':return "00100011000010000100001000010001110";
    default:return "00000000000000000000000000000000000";
    }
}
void text(SDL_Renderer* r,const por::mobile::Rect& bounds,const char* value,int alpha=220) {
    int n=static_cast<int>(std::strlen(value));
    int scale=std::max(1,static_cast<int>(std::min(bounds.h/11,bounds.w/(n*6+2))));
    int x=static_cast<int>(bounds.x+(bounds.w-n*6*scale)/2);
    int y=static_cast<int>(bounds.y+(bounds.h-7*scale)/2);
    SDL_SetRenderDrawColor(r,232,223,207,alpha);
    for(const char* c=value;*c;++c,x+=6*scale) {
        char cap=*c >= 'a' && *c <= 'z' ? *c-32 : *c;
        const char* g=glyph(cap);
        for(int yy=0;yy<7;++yy)for(int xx=0;xx<5;++xx)
            if(g[yy*5+xx]=='1') {SDL_Rect p{x+xx*scale,y+yy*scale,scale,scale};SDL_RenderFillRect(r,&p);}
    }
}
void sample_pen() {
    auto s=router.state();
    if(s.touch_down) {
        if(!pen_latched)pen_frames=0;
        pen_latched=true;pen_x=s.touch_x;pen_y=s.touch_y;
    }
}
}

bool bpop_mobile_active(){return std::getenv("NDS_MOBILE")!=nullptr;}
void bpop_mobile_configure(float dp,int l,int t,int r,int b,bool big,bool touch,bool hold,int size){
    dp=std::max(0.5f,dp);
    if(density.load()==dp && safe_left.load()==l && safe_top.load()==t &&
       safe_right.load()==r && safe_bottom.load()==b && big_screen.load()==big && touch_mode.load()==touch && hold_info.load()==hold &&
       screen_size.load()==size)return;
    density=dp;safe_left=l;safe_top=t;safe_right=r;safe_bottom=b;big_screen=big;touch_mode=touch;hold_info=hold;
    screen_size=size;
    configuration.fetch_add(1);
}
void bpop_mobile_cancel(){gestures.cancel();router.cancel_all();pen_latched=false;pen_frames=0;nds_set_touch(0,0,false);}
void bpop_mobile_prepare(SDL_Renderer* r) {
    if(!bpop_mobile_active()||!r)return;
    if(r!=controls_renderer){reset_controls_cache();controls_renderer=r;}
    int w=0,h=0;SDL_GetRendererOutputSize(r,&w,&h);
    auto c=configuration.load();
    if(touch_layout)gestures.choose(selected_tool.load());
    if(w!=current_w||h!=current_h||c!=current_configuration)focus=false;
    else if(touch_layout && gestures.focusRequested())focus=!focus;
    else return;
    touch_layout=touch_mode.load();
    reset_controls_cache();
    current_w=w;current_h=h;current_configuration=c;
    por::mobile::Options o;
    o.mode=big_screen.load()?por::mobile::Mode::BigScreen:por::mobile::Mode::Standard;
    if(touch_layout)o.mode=focus ? por::mobile::Mode::Focus : por::mobile::Mode::Touch;
    o.density=density.load();
    o.size=static_cast<por::mobile::ScreenSize>(screen_size.load());
    o.insets={static_cast<float>(safe_left.load()),static_cast<float>(safe_top.load())+(touch_layout?52:44)*o.density,
              static_cast<float>(safe_right.load()),static_cast<float>(safe_bottom.load())};
    layout=por::mobile::make_layout(w,h,o);router.set_layout(layout);bpop_mobile_cancel();
    gestures.configure(layout,o.density,hold_info.load());
    gestures.choose(touch_layout?selected_tool.load():0);
    SDL_RenderSetLogicalSize(r,0,0);SDL_RenderSetIntegerScale(r,SDL_FALSE);
}
bool bpop_mobile_event(const SDL_Event& e,SDL_Renderer* r) {
    if(!bpop_mobile_active())return false;
    bpop_mobile_prepare(r);
    if(e.type==SDL_USEREVENT && e.user.code>=command_base+6 && e.user.code<=command_base+11){
        const int cmd=e.user.code-command_base;
        if(cmd==11) bpop_mobile_cancel();
        else if(touch_layout){
            if(cmd==6){gestures.reset();focus=false;current_configuration=~0u;}
            if(cmd==7)gestures.key(por::mobile::Down);
            if(cmd>=8 && cmd<=10)gestures.choose(selected_tool.load());
        }
        return true;
    }
    if(e.type==SDL_RENDER_TARGETS_RESET)controls_dirty=true;
    if(e.type==SDL_RENDER_DEVICE_RESET)reset_controls_cache();
    if(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERMOTION||e.type==SDL_FINGERUP) {
        int id=static_cast<int>(e.tfinger.fingerId);
        float x=e.tfinger.x*current_w,y=e.tfinger.y*current_h;
        if(touch_layout){
            const auto now=e.tfinger.timestamp?e.tfinger.timestamp:SDL_GetTicks();
            if(e.type==SDL_FINGERDOWN)gestures.down(id,x,y,now);
            else {
                gestures.move(id,x,y,now);
                if(e.type==SDL_FINGERUP)gestures.up(id,now);
            }
            return true;
        }
        if(e.type==SDL_FINGERDOWN)router.pointer_down(id,x,y);
        else if(e.type==SDL_FINGERMOTION)router.pointer_move(id,x,y);
        else router.pointer_up(id);
        sample_pen();return true;
    }
    if(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP||e.type==SDL_MOUSEMOTION) {
        auto which=e.type==SDL_MOUSEMOTION?e.motion.which:e.button.which;
        if(which==SDL_TOUCH_MOUSEID)return true;
        float x=e.type==SDL_MOUSEMOTION?e.motion.x:e.button.x;
        float y=e.type==SDL_MOUSEMOTION?e.motion.y:e.button.y;
        if(touch_layout){
            auto now=SDL_GetTicks();
            if(e.type==SDL_MOUSEBUTTONDOWN)gestures.down(-1000,x,y,now);
            else if(e.type==SDL_MOUSEMOTION)gestures.move(-1000,x,y,now);
            else gestures.up(-1000,now);
            return true;
        }
        if(e.type==SDL_MOUSEBUTTONDOWN)router.pointer_down(-1000,x,y);
        else if(e.type==SDL_MOUSEMOTION)router.pointer_move(-1000,x,y);
        else router.pointer_up(-1000);
        sample_pen();return true;
    }
    if(e.type==SDL_APP_WILLENTERBACKGROUND ||
       (e.type==SDL_WINDOWEVENT && (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST ||
                                    e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)))bpop_mobile_cancel();
    return false;
}
uint16_t bpop_mobile_keys(){return bpop_mobile_active()&&!paused.load()?(touch_layout?gestures.state().pressed:router.state().pressed):0;}
void bpop_mobile_touch_before_frame(){
    if(!bpop_mobile_active())return;
    if(touch_layout){
        auto s=gestures.state();
        nds_set_touch(s.touch_x,s.touch_y,s.touch_down && !paused.load());
        return;
    }
    sample_pen();
    if(pen_latched && !router.state().touch_down && pen_frames>=2)pen_latched=false;
    nds_set_touch(pen_x,pen_y,pen_latched && !paused.load());
}
void bpop_mobile_frame_done(){
#if defined(__ANDROID__)
    publish_hint();
#endif
    if(touch_layout){gestures.frameDone();gestures.tick(SDL_GetTicks());}
    else if(pen_latched)++pen_frames;
}
bool bpop_mobile_paused(){return bpop_mobile_active()&&paused.load();}
unsigned bpop_mobile_actions(){return actions.exchange(0);}
void bpop_mobile_status(const char* message){
    std::lock_guard<std::mutex> lock(status_mutex);last_status=message?message:"";
}
static void draw_controls(SDL_Renderer* r){
    auto pressed=router.state().pressed;
    for(const auto& c:layout.controls){
        SDL_Rect box=rect(c.bounds);
        bool active=c.key && (pressed&c.key);
        SDL_SetRenderDrawColor(r,active?117:42,active?82:46,active?32:51,205);
        if(c.circle){
            int rad=std::min(box.w,box.h)/2,cx=box.x+box.w/2,cy=box.y+box.h/2;
            for(int y=-rad;y<=rad;++y){int x=static_cast<int>(std::sqrt(std::max(0,rad*rad-y*y)));SDL_RenderDrawLine(r,cx-x,cy+y,cx+x,cy+y);}
        }else SDL_RenderFillRect(r,&box);
        if(c.key)text(r,c.bounds,c.label);
        else {
            SDL_SetRenderDrawColor(r,210,200,180,220);
            int cx=box.x+box.w/2,cy=box.y+box.h/2,step=box.w/4,arm=box.w/12;
            SDL_RenderDrawLine(r,cx-step,cy,cx-step+arm,cy-arm);
            SDL_RenderDrawLine(r,cx-step,cy,cx-step+arm,cy+arm);
            SDL_RenderDrawLine(r,cx+step,cy,cx+step-arm,cy-arm);
            SDL_RenderDrawLine(r,cx+step,cy,cx+step-arm,cy+arm);
            SDL_RenderDrawLine(r,cx,cy-step,cx-arm,cy-step+arm);
            SDL_RenderDrawLine(r,cx,cy-step,cx+arm,cy-step+arm);
            SDL_RenderDrawLine(r,cx,cy+step,cx-arm,cy+step-arm);
            SDL_RenderDrawLine(r,cx,cy+step,cx+arm,cy+step-arm);
        }
    }
    text(r,layout.watermark,"finalfade1",40);
}
void bpop_mobile_render(SDL_Renderer* r,SDL_Texture* top,SDL_Texture* bottom){
    bpop_mobile_prepare(r);SDL_SetRenderDrawColor(r,5,7,10,255);SDL_RenderClear(r);
    SDL_Rect a=rect(layout.top),b=rect(layout.bottom);
    if(touch_layout){
        SDL_Rect srcTop=rect(gestures.topCrop()),srcBottom=rect(gestures.bottomCrop());
        SDL_RenderCopy(r,top,&srcTop,&a);SDL_RenderCopy(r,bottom,&srcBottom,&b);
        SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r,196,154,83,165);
        SDL_Rect edge{a.x-1,a.y-1,a.w+2,a.h+2};
        SDL_RenderDrawRect(r,&edge);
        text(r,layout.watermark,"finalfade1",48);
        return;
    }
    SDL_RenderCopy(r,top,nullptr,&a);SDL_RenderCopy(r,bottom,nullptr,&b);
    // Cache the circles and glyph rectangles until layout or held keys change.
    if(!controls_attempted){
        controls_attempted=true;
        controls_texture=SDL_CreateTexture(r,SDL_PIXELFORMAT_ARGB8888,
                                          SDL_TEXTUREACCESS_TARGET,current_w,current_h);
        if(controls_texture)SDL_SetTextureBlendMode(controls_texture,SDL_BLENDMODE_BLEND);
    }
    const uint16_t pressed=router.state().pressed;
    if(controls_texture && (controls_dirty||controls_pressed!=pressed)){
        SDL_Texture* previous=SDL_GetRenderTarget(r);
        if(SDL_SetRenderTarget(r,controls_texture)==0){
            SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r,0,0,0,0);SDL_RenderClear(r);
            draw_controls(r);
            SDL_SetRenderTarget(r,previous);
            controls_dirty=false;controls_pressed=pressed;
        }else reset_controls_cache();
    }
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    if(controls_texture)SDL_RenderCopy(r,controls_texture,nullptr,nullptr);
    else draw_controls(r);
}
void bpop_mobile_destroy(){
    reset_controls_cache();controls_renderer=nullptr;
#if defined(__ANDROID__)
    std::lock_guard<std::mutex> lock(hint_mutex);
    hint_code=0;
#endif
}

#if defined(__ANDROID__)
extern "C" JNIEXPORT void JNICALL
Java_org_finalfade_bpop_GameActivity_nativeConfigure(JNIEnv*,jclass,jfloat dp,jint l,jint t,jint r,jint b,jboolean big,jboolean touch,jboolean hold,jint size){
    bpop_mobile_configure(dp,l,t,r,b,big,touch,hold,size);
}
extern "C" JNIEXPORT void JNICALL
Java_org_finalfade_bpop_GameActivity_nativeCommand(JNIEnv*,jclass,jint command){
    if(command==0)paused=false;
    else if(command==1)paused=true;
    else if(command==2){bpop_mobile_status("");actions.fetch_or(1);}
    else if(command==3){bpop_mobile_status("");actions.fetch_or(2);}
    else if(command>=12 && command<=16) {
        bpop_mobile_status("");
        // Commands 12..16 map to the five backup actions (bits 2..6).
        actions.fetch_or(1u << (command-10));
    }
    else if(command>=6 && command<=11){
        if(command>=8 && command<=10)
            selected_tool=command==8?por::mobile::Up:command==9?por::mobile::L:0;
        SDL_Event e{};e.type=SDL_USEREVENT;e.user.code=command_base+command;SDL_PushEvent(&e);
    }
    else if(command==5){SDL_Event e{};e.type=SDL_QUIT;SDL_PushEvent(&e);}
}
extern "C" JNIEXPORT void JNICALL
Java_org_finalfade_bpop_GameActivity_nativeAudioMode(JNIEnv*,jclass,jboolean classic){
    bpop_classic_audio.store(classic == JNI_TRUE, std::memory_order_relaxed);
    std::fprintf(stderr, "[mobile-audio] mode=%s\n", classic ? "classic" : "natural");
}
extern "C" JNIEXPORT jint JNICALL
Java_org_finalfade_bpop_GameActivity_nativeHint(JNIEnv* env,jclass,jintArray bounds){
    if(!bounds || env->GetArrayLength(bounds)<6 || !touch_mode.load() || paused.load())return 0;
    std::lock_guard<std::mutex> lock(hint_mutex);
    if(hint_code){
        jint box[]={hint_bounds.x,hint_bounds.y,hint_bounds.w,hint_bounds.h,hint_w,hint_h};
        env->SetIntArrayRegion(bounds,0,6,box);
    }
    return hint_code;
}
extern "C" JNIEXPORT jstring JNICALL
Java_org_finalfade_bpop_GameActivity_nativeStatus(JNIEnv* env,jclass){
    std::lock_guard<std::mutex> lock(status_mutex);
    jstring result=env->NewStringUTF(last_status.c_str());last_status.clear();return result;
}
#endif
