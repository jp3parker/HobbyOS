#include <kernel/keyboard.h>
#include <string.h>
static const char key_plain[128]={
 [1]=27,[2]='1',[3]='2',[4]='3',[5]='4',[6]='5',[7]='6',[8]='7',[9]='8',[10]='9',[11]='0',
 [12]='-',[13]='=',[14]='\b',[15]='\t',[16]='q',[17]='w',[18]='e',[19]='r',[20]='t',[21]='y',
 [22]='u',[23]='i',[24]='o',[25]='p',[26]='[',[27]=']',[28]='\n',[30]='a',[31]='s',[32]='d',
 [33]='f',[34]='g',[35]='h',[36]='j',[37]='k',[38]='l',[39]=';',[40]='\'',[41]='`',
 [43]='\\',[44]='z',[45]='x',[46]='c',[47]='v',[48]='b',[49]='n',[50]='m',[51]=',',[52]='.',[53]='/',[57]=' '
};
static const char key_shift[128]={
 [1]=27,[2]='!',[3]='@',[4]='#',[5]='$',[6]='%',[7]='^',[8]='&',[9]='*',[10]='(',[11]=')',
 [12]='_',[13]='+',[14]='\b',[15]='\t',[16]='Q',[17]='W',[18]='E',[19]='R',[20]='T',[21]='Y',
 [22]='U',[23]='I',[24]='O',[25]='P',[26]='{',[27]='}',[28]='\n',[30]='A',[31]='S',[32]='D',
 [33]='F',[34]='G',[35]='H',[36]='J',[37]='K',[38]='L',[39]=':',[40]='"',[41]='~',
 [43]='|',[44]='Z',[45]='X',[46]='C',[47]='V',[48]='B',[49]='N',[50]='M',[51]='<',[52]='>',[53]='?',[57]=' '
};
static void kbd_decode_count(uint32_t* count) {if(*count!=UINT32_MAX) ++*count;}
void keyboard_decoder_initialize(struct keyboard_decoder* d) {memset(d,0,sizeof(*d));}
bool keyboard_decode(struct keyboard_decoder* d,uint8_t byte,struct keyboard_event* event) {
    static const uint8_t pause_tail[5]={0x1d,0x45,0xe1,0x9d,0xc5};
    static const uint8_t print_make[2]={0xe0,0x37},print_break[2]={0xe0,0xaa};
    if(!d || !event) return false;
    if(d->sequence_kind) {
        const uint8_t* pattern=d->sequence_kind==1 ? pause_tail:d->sequence_kind==2 ? print_make:print_break;
        unsigned length=d->sequence_kind==1 ? 5:2;
        if(byte!=pattern[d->position]) d->damaged=1;
        if(++d->position==length) {
            if(d->damaged) kbd_decode_count(&d->malformed); else kbd_decode_count(&d->unknown);
            d->sequence_kind=d->position=d->damaged=0;
        }
        return false; /* Consume the complete unsupported sequence, even if damaged. */
    }
    if(byte==0xe0 || byte==0xe1) {
        if(d->prefix) {
            d->prefix=0;kbd_decode_count(&d->malformed);
            if(byte==0xe1) d->sequence_kind=1;
            return false;
        }
        if(byte==0xe0) d->prefix=1;else d->sequence_kind=1;
        return false;
    }
    bool extended=d->prefix!=0;d->prefix=0;
    if(extended && (byte==0x2a || byte==0xb7)) {
        d->sequence_kind=byte==0x2a ? 2:3;return false;
    }
    uint8_t code=byte&0x7f;
    bool pressed=(byte&0x80)==0;
    uint16_t key=(extended ? 0x100:0)|code,modifier=0;
    if(key==KEY_LSHIFT) modifier=KMOD_LSHIFT;
    else if(key==KEY_RSHIFT) modifier=KMOD_RSHIFT;
    else if(key==KEY_LCTRL) modifier=KMOD_LCTRL;
    else if(key==KEY_RCTRL) modifier=KMOD_RCTRL;
    else if(key==KEY_LALT) modifier=KMOD_LALT;
    else if(key==KEY_RALT) modifier=KMOD_RALT;
    bool navigation=key==KEY_HOME || key==KEY_END || key==KEY_LEFT || key==KEY_RIGHT
        || key==KEY_UP || key==KEY_DOWN || key==KEY_DELETE;
    char plain=extended ? (code==0x1c ? '\n':code==0x35 ? '/':0):key_plain[code];
    if(!modifier && key!=KEY_CAPS && !plain && !navigation) {kbd_decode_count(&d->unknown);return false;}
    unsigned index=(extended ? 128:0)+code;
    bool repeat=pressed && d->down[index];d->down[index]=pressed;
    if(modifier) {
        if(pressed) d->modifiers|=modifier;else d->modifiers&=(uint16_t)~modifier;
    }
    if(key==KEY_CAPS && pressed && !repeat) d->modifiers^=KMOD_CAPS;
    bool shifted=(d->modifiers&(KMOD_LSHIFT|KMOD_RSHIFT))!=0;
    if(plain>='a' && plain<='z' && (d->modifiers&KMOD_CAPS)) shifted=!shifted;
    char translated=extended ? plain:shifted ? key_shift[code]:plain;
    *event=(struct keyboard_event){.key=key,.modifiers=d->modifiers,
        .character=pressed ? (uint8_t)translated:0,.pressed=pressed,.repeat=repeat,.sequence=++d->sequence};
    return true;
}
