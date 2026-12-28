/* Original generic CPU-budget sweep: the 036 geometric diagnostic scene,
 * plus a bounded arithmetic/RAM workload. No commercial data or assets. */
typedef unsigned int u32;
typedef unsigned short u16;
#define REG32(a) (*(volatile u32 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define STATUS ((volatile u32 *)0x02001000)
#define GFX 0x04000000u
#define SCRATCH ((volatile u32 *)0x02002000)
#define PHASE_FRAMES 240u
static inline void wait_vblank(void) {
    REG32(GFX+0x214)=1;
    u32 zero=0;
    __asm__ volatile("mcr p15,0,%0,c7,c0,4" :: "r"(zero) : "memory");
}
static inline void color(u32 c) { REG32(GFX+0x480)=c; }
static inline void vtx(int x,int y,int z) {
    REG32(GFX+0x48c)=((u32)x&0xffffu)|(((u32)y&0xffffu)<<16);
    REG32(GFX+0x48c)=(u32)z&0xffffu;
}
static inline void triangle(int x,int y,int z,int radius,u32 c) {
    /* Less-than-half-full FIFO before submitting a complete triangle. */
    while (!(REG32(GFX+0x600)&(1u<<25))) {}
    REG32(GFX+0x500)=0;
    color(c); vtx(x-radius,y-radius,z);
    color((c>>5)|((c&31)<<10)); vtx(x+radius,y-radius,z);
    color((c>>10)|((c&1023)<<5)); vtx(x,y+radius,z);
    REG32(GFX+0x504)=0;
}
static u32 budget_work(u32 iterations,u32 seed,u32 *executed) {
    // Volatile independent scratch RAM prevents optimizing the work away.
    // The loop is actual guest computation, not host sleep or frame retiming.
    u32 v=seed, done=0;
    for (u32 i=0;i<iterations;++i) {
        // Starting after VBlank, allow work through wrap into active video.
        // Reserve at least 32 scanlines for geometry and the next VBlank.
        // Check in small bounded chunks instead of injecting any host wait.
        if ((i&31u)==0u) {
            u16 line=REG16(GFX+6);
            if (line>=160u && line<192u) break;
        }
        u32 k=(i*73u)&255u;
        u32 t=SCRATCH[k];
        v^=t+i;
        v=(v<<7)|(v>>25);
        v+=0x9e3779b9u;
        SCRATCH[k]=v;
        ++done;
    }
    *executed=done;
    return v;
}
__attribute__((section(".text.entry"),noreturn)) void _start(void) {
    REG16(GFX+0x304)=0x820f;
    REG32(GFX+0x000)=0x00010108;
    REG32(GFX+0x1000)=0x00010000;
    REG16(0x05000000)=0x0821;
    REG16(0x05000400)=0x1422;
    REG16(GFX+0x060)=0;
    REG32(GFX+0x350)=0x001f0821;
    REG16(GFX+0x354)=0x7fff;
    REG32(GFX+0x440)=0; REG32(GFX+0x454)=0;
    REG32(GFX+0x440)=1; REG32(GFX+0x454)=0;
    REG32(GFX+0x440)=2; REG32(GFX+0x454)=0;
    REG32(GFX+0x580)=0xbfff0000;
    REG32(GFX+0x4a4)=0x001f00c0;
    REG32(GFX+0x4a8)=0;
    /* Direct boot masks CPU IRQs. IME/IE only wake the CPU from WFI;
     * no IRQ handler or firmware SWI is required. */
    REG16(GFX+4)=8;
    REG32(GFX+0x210)=1;
    REG32(GFX+0x208)=1;
    STATUS[0]=0x4c414238;
    STATUS[1]=0;
    STATUS[5]=0; STATUS[6]=0; STATUS[7]=0; STATUS[8]=0;
    for (u32 j=0;j<256u;++j) SCRATCH[j]=0x12345678u^(j*0x9e3779b9u);
    u32 checksum=0x1984a53du;
    for (u32 frame=0;;++frame) {
        wait_vblank();
        /* 8 x 240 guest-frame phases; one geometry workload and tone
         * throughout. Phase 5 alternates light and heavy every 60 frames.
         * Clamp the final phase for the native runner's clean-stop tail. */
        u32 phase=frame/PHASE_FRAMES;
        if (phase>7u) phase=7u;
        u32 iterations=0;
        switch (phase) {
        case 1: iterations=1000u; break;
        case 2: iterations=2400u; break;
        case 3: iterations=3200u; break;
        case 4: iterations=6500u; break;
        case 5: iterations=((frame%PHASE_FRAMES)/60u)&1u ? 6500u:1000u; break;
        case 6: iterations=2400u; break;
        default: break;
        }
        u32 executed=0;
        checksum=budget_work(iterations,checksum^frame,&executed);
        u32 line_before_geometry=REG16(GFX+6);
        const u32 count=48u;
        int wobble=(int)((frame&63u)*20u)-640;
        if (frame&64u) wobble=-wobble;
        for (u32 j=0;j<count;++j) {
            int x=((int)(j&7)-3)*840+wobble;
            int y=((int)((j>>3)&7)-3)*840;
            int z=(int)(j>>6)*512;
            u32 c=(j&1)?0x7c1f:0x03ff;
            triangle(x,y,z,770,c);
        }
        REG32(GFX+0x540)=0;
        REG16(0x05000400)= (u16)(0x1042u | ((frame&31u)<<5));
        STATUS[1]=frame+1;
        STATUS[2]=count;
        STATUS[3]=phase;
        STATUS[5]=iterations;
        STATUS[6]=checksum;
        STATUS[7]=executed;
        STATUS[8]=line_before_geometry;
    }
}
