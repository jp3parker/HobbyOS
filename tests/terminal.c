#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kernel/terminal.h>
#include <kernel/gfx.h>
#include <kernel/present.h>
#include <kernel/workload.h>
enum { GUARD=64 };
static _Alignas(16) uint8_t device[DISPLAY_BACKBUFFER_CAPACITY+GUARD*2+16];
static uint8_t prior[sizeof(device)],source_prior[DISPLAY_BACKBUFFER_CAPACITY];
static size_t destination_shift,flushes,last_x,last_y,last_w,last_h;
volatile uint8_t* kernel_arch_framebuffer_pointer(uint32_t address) {
    (void)address;return device+GUARD+destination_shift;
}
#include "../kernel/src/display.c"
bool gfx_present_rect(size_t x,size_t y,size_t w,size_t h) {
    ++flushes;last_x=x;last_y=y;last_w=w;last_h=h;
    return display_present_rect(x,y,w,h);
}
#include "../kernel/src/terminal.c"
static struct gfx_framebuffer metadata(unsigned bits,bool reverse,bool unaligned) {
    unsigned step=bits==16 ? 0:8;
    return (struct gfx_framebuffer){.address=0x20000000+(unsigned)unaligned,.width=1024,.height=768,
        .pitch=bits==32 ? 4096:1024*(bits/8)+5,.bits_per_pixel=bits,.framebuffer_type=1,
        .red_field_position=reverse ? 0:(bits==16 ? 11:2*step),.red_mask_size=bits==16 ? 5:8,
        .green_field_position=bits==16 ? 5:step,.green_mask_size=bits==16 ? 6:8,
        .blue_field_position=reverse ? (bits==16 ? 11:2*step):0,.blue_mask_size=bits==16 ? 5:8};
}
static void bind(unsigned bits,bool reverse,bool unaligned) {
    destination_shift=unaligned;
    struct gfx_framebuffer f=metadata(bits,reverse,unaligned);
    memset(device,0xcd,sizeof(device));
    assert(display_bind_framebuffer(&f)==DISPLAY_OK);
    assert(display_present_active()==(bits==32&&!unaligned ? PRESENT_U32:PRESENT_U8));
}
static unsigned rectangles;
static void rectangle(size_t x,size_t y,size_t w,size_t h,bool valid) {
    memcpy(prior,device,sizeof(device));
    memcpy(source_prior,backbuffer,sizeof(backbuffer));
    assert(display_present_rect(x,y,w,h)==valid);
    assert(memcmp(source_prior,backbuffer,sizeof(backbuffer))==0);
    for(size_t i=0;i<sizeof(device);++i) {
        uint8_t expected=prior[i];
        if(valid && i>=GUARD+destination_shift) {
            size_t off=i-GUARD-destination_shift,row=off/framebuffer.pitch,col=off%framebuffer.pitch;
            if(row>=y && row-y<h && col>=x*bytes_per_pixel && col-x*bytes_per_pixel<w*bytes_per_pixel)
                expected=backbuffer[off];
        }
        assert(device[i]==expected);
    }
    ++rectangles;
}
static struct fbterm_cell cell(size_t x,size_t y) {
    struct fbterm_cell c;assert(fbterm_get_cell(x,y,&c));return c;
}
static void cursor(size_t x,size_t y) {
    size_t cx=SIZE_MAX,cy=SIZE_MAX;assert(fbterm_get_cursor(&cx,&cy));assert(cx==x&&cy==y);
}
static void model(void) {
    assert(fbterm_initialize());cursor(0,0);
    assert(fbterm_flush());assert(last_w==1024&&last_h==768);
    size_t count=flushes;assert(fbterm_flush());assert(flushes==count);
    fbterm_putc('\b');cursor(0,0);
    fbterm_write("Abc\rZ");cursor(1,0);assert(cell(0,0).character=='Z'&&cell(1,0).character=='b');
    fbterm_putc('\n');cursor(0,1);fbterm_putc('\b');cursor(84,0);assert(cell(84,0).character==' ');
    fbterm_clear();
    for(size_t x=0;x<85;++x) fbterm_putc('a');
    cursor(0,1);fbterm_putc('\b');cursor(84,0);assert(cell(83,0).character=='a'&&cell(84,0).character==' ');
    fbterm_clear();for(size_t x=0;x<82;++x) fbterm_putc('x');fbterm_putc('\t');cursor(3,1);
    assert(cell(82,0).character==' '&&cell(0,1).character==' ');
    fbterm_clear();
    for(size_t y=0;y<48;++y) {
        fbterm_set_colors((uint32_t)y+1,(uint32_t)y+2);
        fbterm_putc((char)('A'+y%26));fbterm_putc('\n');
    }
    cursor(0,47);
    for(size_t y=0;y<47;++y) {
        struct fbterm_cell c=cell(0,y);assert(c.character=='A'+(y+1)%26);
        assert(c.foreground==y+2&&c.background==y+3);
    }
    assert(cell(0,47).character==' '&&cell(0,47).background==49);
    fbterm_set_colors(0xff00ff,0x112233);fbterm_clear();cursor(0,0);
    for(size_t y=0;y<48;++y) for(size_t x=0;x<85;++x) {
        struct fbterm_cell c=cell(x,y);assert(c.character==' '&&c.background==0x112233&&c.foreground==0xff00ff);
    }
    assert(fbterm_flush());
    fbterm_putc('g');assert(fbterm_flush());assert(last_x==0&&last_y==0&&last_w==12&&last_h==16);
    count=flushes;fbterm_write("hi");assert(flushes==count);assert(fbterm_flush());
    assert(last_x==12&&last_y==0&&last_w==24&&last_h==16);
    fbterm_putc((char)0xff);assert(cell(3,0).character=='?');
    fbterm_clear();assert(fbterm_printf("%s %u %08x %c","test",42U,0xabU,'!')>0);
    const char* expected="test 42 000000ab !";
    for(size_t i=0;expected[i];++i) assert(cell(i,0).character==expected[i]);
    struct fbterm_cell unused;
    assert(!fbterm_get_cell(85,0,&unused)&&!fbterm_get_cell(0,48,&unused));
    assert(!fbterm_get_cell(SIZE_MAX,SIZE_MAX,&unused)&&!fbterm_get_cell(0,0,NULL));
    assert(!fbterm_get_cursor(NULL,NULL));
    assert(!fbterm_set_cursor(85,0)&&!fbterm_set_cursor(0,48));
    assert(fbterm_set_cursor(2,3));cursor(2,3);fbterm_write(NULL);
    /* All controls and byte values stay within the model, including repeated scroll. */
    for(unsigned i=0;i<10000;++i) fbterm_putc((char)i);
    assert(cursor_column<85&&cursor_row<48);assert(fbterm_flush());
}
int main(void) {
    assert(!fbterm_initialize());assert(!fbterm_flush());fbterm_putc('a');fbterm_clear();
    assert(!display_present_rect(0,0,1,1));
    for(unsigned bits=16;bits<=32;bits+=8) for(unsigned rev=0;rev<2;++rev) for(unsigned mis=0;mis<2;++mis) {
        bind(bits,rev,mis);
        for(size_t i=0;i<framebuffer_span;++i) backbuffer[i]=(uint8_t)(i*37+11);
        rectangle(0,0,1,1,true);rectangle(1023,767,1,1,true);rectangle(3,2,7,3,true);
        rectangle(0,767,1024,1,true);rectangle(1020,0,4,768,true);
        rectangle(0,0,0,1,false);rectangle(0,0,1,0,false);rectangle(1024,0,1,1,false);
        rectangle(0,768,1,1,false);rectangle(1023,767,2,1,false);
        rectangle(SIZE_MAX,0,1,1,false);rectangle(0,0,SIZE_MAX,SIZE_MAX,false);
        /* Arbitrary tiles build the exact same active image as full presentation. */
        memset(device,0xcd,sizeof(device));
        for(size_t y=0;y<768;y+=31) for(size_t x=0;x<1024;x+=17)
            assert(display_present_rect(x,y,1024-x<17 ? 1024-x:17,768-y<31 ? 768-y:31));
        memcpy(prior,device,sizeof(device));display_present();assert(memcmp(device,prior,sizeof(device))==0);
        memset(backbuffer,0,sizeof(backbuffer));
        for(unsigned c=32;c<=126;++c) {
            unsigned any=0;for(unsigned row=0;row<7;++row) any|=font_glyph_row((unsigned char)c,row);
            assert(c==' ' ? any==0:any!=0);
            font_draw_char((c-32)%60*12,(c-32)/60*16,(unsigned char)c,2,0xffffff,0);
        }
        for(unsigned y=0;y<8;++y) assert(font_glyph_row(0xff,y)==font_glyph_row('?',y));
        assert(font_glyph_row('a',0)!=font_glyph_row('A',0));
        font_draw_char(1023,767,'g',4,0xffffff,0);
        memcpy(source_prior,backbuffer,sizeof(backbuffer));
        font_draw_char(SIZE_MAX,SIZE_MAX,'A',4,0xffffff,0);font_draw_char(0,0,'A',0,0xffffff,0);
        assert(memcmp(source_prior,backbuffer,sizeof(backbuffer))==0);
        model();
#ifdef HOBBYOS_PERF
        for(enum present_mode m=PRESENT_U8;m<=PRESENT_REP32;++m) {
            display_select_present(m);
            rectangle(3,767,7,1,true);
            rectangle(0,0,1,1,true);
        }
        display_select_present(PRESENT_U32);
#endif
    }
    assert(workload_terminal_requested("workload=terminal",18));
    assert(workload_terminal_requested("x fbcopy=u32\tworkload=terminal z",64));
    assert(!workload_terminal_requested("workload=terminal",17));
    assert(!workload_terminal_requested("workload=terminal workload=terminal",64));
    assert(!workload_terminal_requested("workload=terminalx",64));
    assert(!workload_terminal_requested("workload=torus",64));
    assert(!workload_terminal_requested(NULL,0));
    assert(workload_select("workload=keyboard",18)==WORKLOAD_KEYBOARD);
    assert(workload_select("workload=keyboard workload=terminal",64)==WORKLOAD_TORUS);
    printf("Terminal tests passed: 12 format/alignment fixtures, %u guarded rectangles, tiled/full equivalence, ASCII/clipping, cells/cursor/controls/scroll/attributes/clear/batching/formatting/selection (ASan/UBSan).\n",rectangles);
}
