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
/* Original Task 008A additions, same provenance as the existing glyphs. */
static const uint8_t lowercase[26][7] = {
 {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},{0,0,14,16,16,17,14},
 {1,1,15,17,17,17,15},{0,0,14,17,31,16,14},{6,8,8,28,8,8,8},
 {0,14,17,17,15,1,14},{16,16,30,17,17,17,17},{4,0,12,4,4,4,14},
 {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
 {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},{0,0,14,17,17,17,14},
 {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
 {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},{0,0,17,17,17,19,13},
 {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
 {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
/* ASCII punctuation in codepoint order: ! through /, : through @, [ through `,
 * { through ~. These are hand-authored 5x7 rows, no external font dependency. */
static const uint8_t punctuation[32][7] = {
 {4,4,4,4,4,0,4},{10,10,10,0,0,0,0},{10,31,10,10,31,10,0},
 {4,15,20,14,5,30,4},{25,25,2,4,8,19,19},{12,18,20,8,21,18,13},
 {4,4,8,0,0,0,0},{2,4,4,4,4,4,2},{8,4,4,4,4,4,8},
 {0,21,14,31,14,21,0},{0,4,4,31,4,4,0},{0,0,0,0,4,4,8},
 {0,0,0,14,0,0,0},{0,0,0,0,0,0,4},{1,2,4,8,16,16,16},
 {0,0,4,0,0,4,0},{0,0,4,0,4,4,8},{2,4,8,16,8,4,2},
 {0,0,14,0,14,0,0},{8,4,2,1,2,4,8},{14,17,1,2,4,0,4},
 {14,17,23,21,23,16,14},{14,8,8,8,8,8,14},{16,8,4,2,1,1,1},
 {14,2,2,2,2,2,14},{4,10,17,0,0,0,0},{0,0,0,0,0,0,31},
 {8,4,2,0,0,0,0},{2,4,4,8,4,4,2},{4,4,4,4,4,4,4},
 {8,4,4,2,4,4,8},{0,0,9,22,0,0,0}
};
uint8_t font_glyph_row(unsigned char c, unsigned y) {
    if (y>=FONT_GLYPH_HEIGHT) return 0;
    if(c>='a'&&c<='z') return lowercase[c-'a'][y];
    if(c>='A'&&c<='Z') return letters[c-'A'][y];
    if(c>='0'&&c<='9') return digits[c-'0'][y];
    if(c==' ') return 0;
    if(c>='!'&&c<='/') return punctuation[c-'!'][y];
    if(c>=':'&&c<='@') return punctuation[15+c-':'][y];
    if(c>='['&&c<='`') return punctuation[22+c-'['][y];
    if(c>='{'&&c<='~') return punctuation[28+c-'{'][y];
    return punctuation[20][y]; /* '?' */
}
void font_draw_char(size_t x,size_t y,unsigned char c,unsigned scale,uint32_t fg,uint32_t bg) {
    size_t width=display_width(),height=display_height();
    if (!scale || scale>4 || x>=width || y>=height) return;
    for(unsigned dy=0;dy<FONT_CELL_HEIGHT*scale && dy<height-y;++dy) {
        uint8_t bits=font_glyph_row(c,dy/scale);
        for(unsigned dx=0;dx<FONT_CELL_WIDTH*scale && dx<width-x;++dx) {
            unsigned column=dx/scale;
            bool set=column<FONT_GLYPH_WIDTH && (bits&(1U<<(4-column)));
            display_putpixel(x+dx,y+dy,set ? fg : bg);
        }
    }
}
void font_draw_text(size_t x,size_t y,const char* text,unsigned scale,uint32_t fg,uint32_t bg) {
    size_t width=display_width(),height=display_height();
    if (!text || !scale || scale>4 || x>=width || y>=height) return;
    for(unsigned i=0;i<128 && text[i] && x<width;++i) {
        font_draw_char(x,y,(unsigned char)text[i],scale,fg,bg);
        size_t advance=FONT_CELL_WIDTH*scale;
        if (advance>=width-x) break;
        x+=advance;
    }
}
