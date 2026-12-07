#include <kernel/font.h>
#include <kernel/display.h>

/* Original HobbyOS glyphs. Each row's low five bits run left (bit4) to right. */
static const uint8_t digits[10][7] = {
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
 {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
 {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
};
static const uint8_t letters[26][7] = {
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
 {15,16,16,19,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
 {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
 {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
 {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
 {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
};
static uint8_t row(char c, unsigned y) {
    if (y>=7) return 0;
    if(c>='a'&&c<='z') c=(char)(c-'a'+'A');
    if(c>='A'&&c<='Z') return letters[c-'A'][y];
    if(c>='0'&&c<='9') return digits[c-'0'][y];
    switch(c) {
        case ' ': return 0;
        case '.': return y==6 ? 4 : 0;
        case ':': return y==2||y==5 ? 4 : 0;
        case '-': return y==3 ? 14 : 0;
        case '=': return y==2||y==4 ? 14 : 0;
        case '/': return (uint8_t)(1U<<(y<5 ? y : 4));
        case '%': return y==0||y==1 ? 25 : y==5||y==6 ? 19 : (uint8_t)(1U<<(y-1));
        case '(': return y==0||y==6 ? 2 : 4;
        case ')': return y==0||y==6 ? 8 : 4;
        default: { static const uint8_t unknown[7]={14,17,1,2,4,0,4}; return unknown[y]; }
    }
}
void font_draw_text(size_t x,size_t y,const char* text,unsigned scale,uint32_t fg,uint32_t bg) {
    size_t width=display_width(),height=display_height();
    if (!text || !scale || scale>4 || x>=width || y>=height) return;
    for(unsigned i=0;i<128 && text[i] && x<width;++i) {
        for(unsigned dy=0;dy<8*scale && dy<height-y;++dy) {
            uint8_t bits=row(text[i],dy/scale);
            for(unsigned dx=0;dx<6*scale && dx<width-x;++dx) {
                unsigned column=dx/scale;
                bool set=column<5 && (bits&(1U<<(4-column)));
                display_putpixel(x+dx,y+dy,set ? fg : bg);
            }
        }
        size_t advance=6*scale;
        if (advance>=width-x) break;
        x+=advance;
    }
}
