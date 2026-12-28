/* Original NDS diagnostic workload: untextured geometric primitives and
 * a guest counter. No commercial program data or assets. */
typedef unsigned int u32;
typedef unsigned short u16;
#define REG32(a) (*(volatile u32 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define STATUS ((volatile u32 *)0x02001000)
#define GFX 0x04000000u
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
    STATUS[0]=0x4c414230;
    STATUS[1]=0;
    for (u32 frame=0;;++frame) {
        wait_vblank();
        /* 64-frame phases: light, medium, dense, medium. The actual
         * guest frame count is in main RAM and survives savestate loads. */
        u32 phase=(frame>>6)&3;
        u32 count=(phase==0)?12:((phase==2)?96:48);
        int wobble=(int)((frame&63)*20)-640;
        if (frame&64) wobble=-wobble;
        for (u32 j=0;j<count;++j) {
            int x=((int)(j&7)-3)*840+wobble;
            int y=((int)((j>>3)&7)-3)*840;
            int z=(int)(j>>6)*512;
            u32 c=(j&1)?0x7c1f:0x03ff;
            triangle(x,y,z,450+(int)(phase*160),c);
        }
        REG32(GFX+0x540)=0;
        REG16(0x05000400)= (u16)(0x1042u | ((frame&31u)<<5));
        STATUS[1]=frame+1;
        STATUS[2]=count;
        STATUS[3]=phase;
    }
}
