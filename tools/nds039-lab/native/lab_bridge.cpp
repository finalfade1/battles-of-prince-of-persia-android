#include <jni.h>
#include <SDL.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
extern "C" int SDL_main(int,char**);
extern "C" const char* nds_generic_runtime_renderer_revision();
namespace {
std::atomic<bool> active{false};
std::atomic<bool> returned{false};
char result_path[1024]{};
void unexpected_exit() {
    if(!returned.load()) { FILE* f=std::fopen(result_path,"w"); if(f){std::fprintf(f,"process_exit_before_runtime_return\n");std::fclose(f);} }
}
void write_result(int rc) {
    FILE* f=std::fopen(result_path,"w");
    if (f) { std::fprintf(f,"runtime_exit=%d\n",rc); std::fclose(f); }
}
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds039lab_RunActivity_nativePrepare(JNIEnv* env,jclass,jstring dir) {
    const char* s=env->GetStringUTFChars(dir,nullptr);
    if (!s) return JNI_FALSE;
    char log[1024];
    int l=std::snprintf(log,sizeof(log),"%s/runtime.log",s);
    int r=std::snprintf(result_path,sizeof(result_path),"%s/exit.txt",s);
    int cwd=chdir(s);
    env->ReleaseStringUTFChars(dir,s);
    if (cwd!=0||l<0||r<0||l>=(int)sizeof(log)||r>=(int)sizeof(result_path)) return JNI_FALSE;
    int fd=open(log,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fd<0) return JNI_FALSE;
    if(dup2(fd,STDOUT_FILENO)<0||dup2(fd,STDERR_FILENO)<0){close(fd);return JNI_FALSE;}
    close(fd);
    std::setvbuf(stdout,nullptr,_IONBF,0);
    std::setvbuf(stderr,nullptr,_IONBF,0);
    setenv("NDS_FRONTEND_STATS","1",1);
    unsetenv("NDS_FRONTEND_MAX_FRAMES");
    // The test records underruns; don't turn a measured fault into a startup abort.
    setenv("NDS_HOSTPROF","off",1);
    std::fprintf(stderr,"[lab] linked renderer=%s\n",nds_generic_runtime_renderer_revision());
    return JNI_TRUE;
}
extern "C" __attribute__((visibility("default"))) int lab_main(int argc,char** argv) {
    std::atexit(unexpected_exit);
    active.store(true,std::memory_order_release);
    const int rc=SDL_main(argc,argv);
    active.store(false,std::memory_order_release);
    std::fprintf(stderr,"[lab] runtime_exit=%d\n",rc);
    write_result(rc);
    returned.store(true);
    return rc;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds039lab_RunActivity_nativeCommand(JNIEnv*,jclass,jint command) {
    if (!active.load(std::memory_order_acquire)||!(SDL_WasInit(SDL_INIT_EVENTS)&SDL_INIT_EVENTS)) return JNI_FALSE;
    SDL_Event event{};
    if(command==3) { event.type=SDL_QUIT; return SDL_PushEvent(&event)==1; }
    return JNI_FALSE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds039lab_RunActivity_nativeKey(JNIEnv*,jclass,jint code,jboolean down) {
    static const SDL_Scancode keys[]={SDL_SCANCODE_UP,SDL_SCANCODE_DOWN,SDL_SCANCODE_LEFT,SDL_SCANCODE_RIGHT,
      SDL_SCANCODE_Z,SDL_SCANCODE_X,SDL_SCANCODE_S,SDL_SCANCODE_A,SDL_SCANCODE_Q,SDL_SCANCODE_W,
      SDL_SCANCODE_RETURN,SDL_SCANCODE_BACKSPACE};
    if(code<0||code>=12||!active.load(std::memory_order_acquire)||!(SDL_WasInit(SDL_INIT_EVENTS)&SDL_INIT_EVENTS))return JNI_FALSE;
    SDL_Event e{};e.type=down?SDL_KEYDOWN:SDL_KEYUP;e.key.state=down?SDL_PRESSED:SDL_RELEASED;
    e.key.keysym.scancode=keys[code];e.key.keysym.sym=SDL_GetKeyFromScancode(keys[code]);e.key.repeat=0;
    return SDL_PushEvent(&e)==1;
}
