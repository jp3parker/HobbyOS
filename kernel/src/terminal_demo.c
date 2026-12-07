#include <kernel/terminal.h>
#include <kernel/gfx.h>
#include <kernel/platform.h>
#include <kernel/log.h>
#include <kernel/panic.h>
#include <kernel/timer.h>
#include <kernel/present.h>
#ifdef HOBBYOS_PERF
#include <kernel/perf.h>
#include <kernel/perf_clock.h>
#endif

#ifdef HOBBYOS_PERF
static void benchmark(void) {
    static struct perf_region draw={.name="TERM-GLYPH"},partial={.name="TERM-PARTIAL"},
        full={.name="TERM-FULL"},scroll={.name="TERM-SCROLL"};
    perf_clock_initialize();
    for(unsigned i=0;i<64;++i) {
        uint64_t start=perf_begin();
        font_draw_char(0,0,'g',TERMINAL_SCALE,0xffffff,0);
        perf_region_end(&draw,start);
        start=perf_begin();
        (void)gfx_present_rect(0,0,TERMINAL_CELL_WIDTH,TERMINAL_CELL_HEIGHT);
        perf_region_end(&partial,start);
    }
    for(unsigned i=0;i<4;++i) {
        uint64_t start=perf_begin();gfx_present();perf_region_end(&full,start);
    }
    fbterm_clear();
    for(unsigned i=0;i<TERMINAL_ROWS-1;++i) fbterm_putc('\n');
    (void)fbterm_flush();
    for(unsigned i=0;i<8;++i) {
        uint64_t start=perf_begin();
        fbterm_putc('\n');(void)fbterm_flush();perf_region_end(&scroll,start);
    }
    perf_region_log(&draw);perf_region_log(&partial);perf_region_log(&full);perf_region_log(&scroll);
}
#endif
__attribute__((noreturn)) void fbterm_demo_run(void) {
    if(!fbterm_initialize()) kernel_panic("Terminal initialization failed");
#ifdef HOBBYOS_PERF
    benchmark();
#endif
    fbterm_clear();fbterm_set_colors(0x55ff88,0);
    fbterm_write("HobbyOS development - framebuffer terminal Task 008A\n");
    fbterm_set_colors(0xdddddd,0);
    fbterm_write("OUTPUT ONLY demonstration. No keyboard input or command interpreter.\n");
    char vendor[13];uint32_t signature;
    if(kernel_arch_cpu_identity(vendor,&signature))
        fbterm_printf("CPU vendor=%s CPUID signature=0x%08x\n",vendor,signature);
    else fbterm_write("CPU identity unavailable (CPUID unsupported).\n");
    struct gfx_framebuffer fb;
    if(!display_get_framebuffer(&fb)) kernel_panic("Terminal lost framebuffer");
    fbterm_printf("Framebuffer %ux%u RGB%u pitch=%u address=0x%08x\n",
            fb.width,fb.height,fb.bits_per_pixel,fb.pitch,(unsigned)fb.address);
    fbterm_printf("Presentation=%s; cells=%ux%u; glyph 5x7 scaled 2x, cell 12x16\n",
        present_name(display_present_active()),TERMINAL_COLUMNS,TERMINAL_ROWS);
    fbterm_write("ABCDEFGHIJKLMNOPQRSTUVWXYZ\nabcdefghijklmnopqrstuvwxyz\n0123456789\n");
    fbterm_write("!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~\n");
    fbterm_set_colors(0xff7777,0x220000);fbterm_write("Red foreground, dark red background\n");
    fbterm_set_colors(0x77bbff,0x001122);fbterm_write("Blue foreground, dark blue background\n");
    fbterm_set_colors(0xdddddd,0);
    fbterm_write("Tabs:\tone\ttwo\tthree\nBackspace: typX\bo corrected.\n");
    fbterm_write("Carriage return replaces prefix: OLD\rCR\n");
    fbterm_write("Wrap: ");
    for(unsigned i=0;i<100;++i) fbterm_putc((char)('a'+i%26));
    fbterm_write("\nScrolling follows: earlier header lines will move off the top.\n");
    if(!fbterm_flush()) kernel_panic("Terminal initial flush failed");
    klog(LOG_INFO,"Terminal initialized: cells=85x48 cell=12x16; initial flush complete");
    /* Show actual movement before leaving a readable, stable final sample. */
    for(unsigned i=0;i<36;++i) {
        fbterm_printf("Scroll example %02u: attributes stay with each cell.\n",i);
        if(!fbterm_flush()) kernel_panic("Terminal scroll flush failed");
        timer_wait(4);
    }
    fbterm_clear();
    fbterm_write("HobbyOS Task 008A - completed wrapping/scrolling demonstration\n");
    fbterm_write("OUTPUT ONLY - no keyboard or shell. Torus remains GRUB default.\n");
    if(kernel_arch_cpu_identity(vendor,&signature)) fbterm_printf("CPU %s signature=0x%08x\n",vendor,signature);
    fbterm_printf("Framebuffer %ux%u RGB%u pitch=%u address=0x%08x mode=%s\n",
        fb.width,fb.height,fb.bits_per_pixel,fb.pitch,(unsigned)fb.address,present_name(display_present_active()));
    fbterm_write("ABCDEFGHIJKLMNOPQRSTUVWXYZ\nabcdefghijklmnopqrstuvwxyz\n0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~\n");
    fbterm_set_colors(0x55ff88,0x002211);fbterm_write("Green foreground with dark background\n");
    fbterm_set_colors(0xffbb55,0x221100);fbterm_write("Amber foreground with dark background\n");
    fbterm_set_colors(0xdddddd,0);
    fbterm_write("Tabs:\tone\ttwo\tthree\nBackspace: typX\bo corrected.\n");
    fbterm_write("Carriage return: OLD\rCR\nWrap: ");
    for(unsigned i=0;i<100;++i) fbterm_putc((char)('a'+i%26));
    fbterm_write("\nScrolling preserves character colors. See observed example above.\n");
    if(!fbterm_flush()) kernel_panic("Terminal sample flush failed");
    klog(LOG_INFO,"Terminal demo ready: ASCII/colors/wrap/backspace/tab/scroll exercised; partial uptime updates");
    uint32_t previous=timer_ticks(),seconds=previous/100;
    for(;;) {
        fbterm_printf("\rUptime estimate: %u s; PIT ticks: %u         ",seconds,timer_ticks());
        if(!fbterm_flush()) kernel_panic("Terminal update flush failed");
        timer_wait(100);
        uint32_t now=timer_ticks(),elapsed=now-previous;
        uint32_t steps=elapsed/100;seconds+=steps;previous+=steps*100;
    }
}
