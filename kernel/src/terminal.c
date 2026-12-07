#include <kernel/terminal.h>
#include <kernel/gfx.h>
#include <stdarg.h>
#include <string.h>
#include <sys/format.h>

_Static_assert(TERMINAL_COLUMNS==85 && TERMINAL_ROWS==48,"Fixed terminal geometry");
_Static_assert(sizeof(struct fbterm_cell)==12,"Terminal cell storage contract");
static struct fbterm_cell cells[TERMINAL_ROWS][TERMINAL_COLUMNS];
static size_t cursor_column,cursor_row,dirty_left,dirty_top,dirty_right,dirty_bottom;
static uint32_t foreground=0xdddddd,background=0,margin_background;
static bool initialized,dirty,clear_margin;

static void mark(size_t left,size_t top,size_t right,size_t bottom) {
    if (!dirty) {dirty_left=left;dirty_top=top;dirty_right=right;dirty_bottom=bottom;dirty=true;}
    else {
        if(left<dirty_left) dirty_left=left;
        if(top<dirty_top) dirty_top=top;
        if(right>dirty_right) dirty_right=right;
        if(bottom>dirty_bottom) dirty_bottom=bottom;
    }
}
static struct fbterm_cell blank(void) {
    return (struct fbterm_cell){foreground,background,' '};
}
void fbterm_set_colors(uint32_t fg,uint32_t bg) {foreground=fg&0xffffff;background=bg&0xffffff;}
void fbterm_clear(void) {
    if(!initialized) return;
    for(size_t y=0;y<TERMINAL_ROWS;++y)
        for(size_t x=0;x<TERMINAL_COLUMNS;++x) cells[y][x]=blank();
    cursor_column=cursor_row=0;
    mark(0,0,TERMINAL_COLUMNS,TERMINAL_ROWS);clear_margin=true;margin_background=background;
}
bool fbterm_initialize(void) {
    initialized=false;dirty=false;
    if(!display_is_ready() || display_width()!=DISPLAY_WIDTH || display_height()!=DISPLAY_HEIGHT) return false;
    initialized=true;fbterm_set_colors(0xdddddd,0);fbterm_clear();return true;
}
static void next_row(void) {
    ++cursor_row;
    if(cursor_row<TERMINAL_ROWS) return;
    memmove(cells[0],cells[1],(TERMINAL_ROWS-1)*sizeof(cells[0]));
    for(size_t x=0;x<TERMINAL_COLUMNS;++x) cells[TERMINAL_ROWS-1][x]=blank();
    cursor_row=TERMINAL_ROWS-1;mark(0,0,TERMINAL_COLUMNS,TERMINAL_ROWS);
}
void fbterm_putc(char c) {
    if(!initialized) return;
    switch(c) {
        case '\n':cursor_column=0;next_row();return;
        case '\r':cursor_column=0;return;
        case '\b':
            if(cursor_column) --cursor_column;
            else if(cursor_row) {--cursor_row;cursor_column=TERMINAL_COLUMNS-1;}
            else return;
            cells[cursor_row][cursor_column]=blank();
            mark(cursor_column,cursor_row,cursor_column+1,cursor_row+1);return;
        case '\t': {
            size_t spaces=TERMINAL_TAB_WIDTH-cursor_column%TERMINAL_TAB_WIDTH;
            while(spaces--) fbterm_putc(' ');
            return;
        }
        default: break;
    }
    unsigned char value=(unsigned char)c;
    if(value<32 || value>126) value='?';
    cells[cursor_row][cursor_column]=(struct fbterm_cell){foreground,background,value};
    mark(cursor_column,cursor_row,cursor_column+1,cursor_row+1);
    if(++cursor_column==TERMINAL_COLUMNS) {cursor_column=0;next_row();}
}
void fbterm_write(const char* text) {
    if(!text) return;
    /* Caller supplies a valid NUL-terminated kernel string; no implicit flush. */
    while(*text) fbterm_putc(*text++);
}
static bool fbterm_emit(char c,void* ignored) {(void)ignored;fbterm_putc(c);return initialized;}
int fbterm_printf(const char* format,...) {
    if(!initialized || !format) return -1;
    va_list args;va_start(args,format);
    int result=format_vwrite(fbterm_emit,NULL,4096,FORMAT_DIAGNOSTIC,format,args);
    va_end(args);return result;
}
bool fbterm_set_cursor(size_t column,size_t row) {
    if(!initialized || column>=TERMINAL_COLUMNS || row>=TERMINAL_ROWS) return false;
    cursor_column=column;cursor_row=row;return true;
}
bool fbterm_get_cursor(size_t* column,size_t* row) {
    if(!initialized || !column || !row) return false;
    *column=cursor_column;*row=cursor_row;return true;
}
bool fbterm_get_cell(size_t x,size_t y,struct fbterm_cell* result) {
    if(!initialized || !result || x>=TERMINAL_COLUMNS || y>=TERMINAL_ROWS) return false;
    *result=cells[y][x];return true;
}
bool fbterm_flush(void) {
    if(!initialized || !display_is_ready()) return false;
    if(!dirty) return true;
    for(size_t y=dirty_top;y<dirty_bottom;++y)
        for(size_t x=dirty_left;x<dirty_right;++x) {
            const struct fbterm_cell* c=&cells[y][x];
            font_draw_char(x*TERMINAL_CELL_WIDTH,y*TERMINAL_CELL_HEIGHT,c->character,
                           TERMINAL_SCALE,c->foreground,c->background);
        }
    size_t x=dirty_left*TERMINAL_CELL_WIDTH,y=dirty_top*TERMINAL_CELL_HEIGHT;
    size_t width=(dirty_right-dirty_left)*TERMINAL_CELL_WIDTH;
    size_t height=(dirty_bottom-dirty_top)*TERMINAL_CELL_HEIGHT;
    if(clear_margin) {
        /* Four pixels at the right edge are outside the cell grid. Clear them
         * with the background captured by fbterm_clear, not a later color. */
        uint32_t bg=margin_background;
        for(size_t yy=0;yy<DISPLAY_HEIGHT;++yy)
            for(size_t xx=TERMINAL_COLUMNS*TERMINAL_CELL_WIDTH;xx<DISPLAY_WIDTH;++xx)
                display_putpixel(xx,yy,bg);
        x=y=0;width=DISPLAY_WIDTH;height=DISPLAY_HEIGHT;
    }
    if(!gfx_present_rect(x,y,width,height)) return false;
    dirty=clear_margin=false;return true;
}
