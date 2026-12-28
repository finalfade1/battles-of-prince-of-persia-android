/* Original low-volume, fixed non-musical diagnostic tone. */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define REG32(a) (*(volatile u32 *)(a))
#define REG16(a) (*(volatile u16 *)(a))
#define REG8(a) (*(volatile u8 *)(a))
__attribute__((section(".text.entry"),noreturn)) void _start(void) {
    REG16(0x04000304)=1;            /* sound power */
    REG16(0x04000504)=0x200;        /* centered mixer bias */
    REG16(0x04000500)=0x803f;       /* master enable / conservative volume */
    REG16(0x04000488)=60300;        /* PSG channel 8 reload (~400 Hz) */
    REG32(0x04000480)=0xe3400040;  /* PSG, duty 3, center pan, volume 64 */
    REG32(0x02001010)=0x41554430;  /* guest audio init sentinel */
    for (;;) REG8(0x04000301)=0x80;
}
