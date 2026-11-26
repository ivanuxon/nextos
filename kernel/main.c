#include <stdint.h>
#include <stddef.h>
#include "nap.h"

#if !defined(__x86_64__) || __SIZEOF_POINTER__ != 8
#error "Garmony GUI requires an x86_64 compiler target"
#endif

extern volatile uint64_t mb_fb_addr;
extern volatile uint32_t mb_fb_pitch, mb_fb_width, mb_fb_height, mb_fb_bpp, mb_fb_type;

#define SCREEN_W 800
#define SCREEN_H 600
#define COL_BG       0x00808080u
#define COL_DESKTOP  0x00008080u
#define COL_BLUE     0x00000080u
#define COL_TITLE    0x00000080u
#define COL_TITLE_IN 0x00808080u
#define COL_PANEL    0x00C0C0C0u
#define COL_WHITE    0x00FFFFFFu
#define COL_BLACK    0x00000000u
#define COL_TEXT     0x00000000u
#define COL_DARK     0x00404040u
#define COL_HILITE   0x00000080u
#define COL_GREEN    0x00008000u

static volatile uint32_t *fb;
static uint32_t pitch_px, screen_w, screen_h;
static int fb_ok;
static int win_x=104, win_y=78, win_w=590, win_h=430;
static int mouse_x=400, mouse_y=300, mouse_left, old_left;
static int drag_window, drag_dx, drag_dy, start_open, window_open=1;
static int shift_down;
static char input[96];
static size_t input_len;
static char command_history[96];
static size_t history_len;
static int history_browsing, extended_scancode;

#define LOG_LINES 22
#define LOG_COLS 72
static char logbuf[LOG_LINES][LOG_COLS];
static unsigned log_count;

static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}

static inline uint8_t inb(uint16_t p);

/* COM1 diagnostics, captured by QEMU -serial file:... */
static void serial_init(void){
    outb(0x3F9,0x00); outb(0x3FB,0x80);
    outb(0x3F8,0x01); outb(0x3F9,0x00);
    outb(0x3FB,0x03); outb(0x3FA,0xC7); outb(0x3FC,0x0B);
}
static void serial_char(char c){
    for(unsigned n=0;n<100000;n++) if(inb(0x3FD)&0x20) break;
    outb(0x3F8,(uint8_t)c);
}
static void serial_text(const char*s){while(*s)serial_char(*s++);}
static void serial_hex(uint64_t v){
    static const char h[]="0123456789ABCDEF";
    serial_text("0x");
    for(int i=15;i>=0;i--)serial_char(h[(v>>(i*4))&15]);
}
static void serial_dec(uint32_t v){
    char b[11]; unsigned n=0;
    if(!v){serial_char('0');return;}
    while(v&&n<sizeof(b)){b[n++]=(char)('0'+v%10);v/=10;}
    while(n)serial_char(b[--n]);
}
static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outw(uint16_t p,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}
static void wait_input(void){for(unsigned i=0;i<100000;i++)if(!(inb(0x64)&2))return;}
static void wait_output(void){for(unsigned i=0;i<100000;i++)if(inb(0x64)&1)return;}
static void ps2_write(uint8_t v){wait_input();outb(0x60,v);}
static void mouse_write(uint8_t v){wait_input();outb(0x64,0xD4);wait_input();outb(0x60,v);wait_output();(void)inb(0x60);}

static void pixel(int x,int y,uint32_t c){
    if(!fb_ok||x<0||y<0||(uint32_t)x>=screen_w||(uint32_t)y>=screen_h)return;
    fb[(uint32_t)y*pitch_px+(uint32_t)x]=c;
}
static void rect(int x,int y,int w,int h,uint32_t c){
    if(w<=0||h<=0)return;
    int x0=x<0?0:x, y0=y<0?0:y;
    int x1=(int64_t)x+w>(int64_t)screen_w?(int)screen_w:x+w;
    int y1=(int64_t)y+h>(int64_t)screen_h?(int)screen_h:y+h;
    for(int yy=y0;yy<y1;yy++){
        volatile uint32_t *p=fb+(uint32_t)yy*pitch_px+(uint32_t)x0;
        for(int xx=x0;xx<x1;xx++)*p++=c;
    }
}
static void line(int x1,int y1,int x2,int y2,uint32_t c){
    if(x1==x2){if(y2<y1){int t=y1;y1=y2;y2=t;}rect(x1,y1,1,y2-y1+1,c);}
    else if(y1==y2){if(x2<x1){int t=x1;x1=x2;x2=t;}rect(x1,y1,x2-x1+1,1,c);}
}
static void bevel(int x,int y,int w,int h,int raised){
    uint32_t hi=raised?COL_WHITE:COL_DARK, lo=raised?COL_DARK:COL_WHITE;
    line(x,y,x+w-1,y,hi);line(x,y,x,y+h-1,hi);
    line(x,y+h-1,x+w-1,y+h-1,lo);line(x+w-1,y,x+w-1,y+h-1,lo);
}
static const uint8_t font[36][7]={
{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
{14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
{7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
{14,17,17,15,1,1,14}
};
static void glyph(int x,int y,char ch,uint32_t fg,uint32_t bg){
    if(ch>='a'&&ch<='z')ch=(char)(ch-'a'+'A');
    int idx=-1;
    if(ch>='A'&&ch<='Z')idx=ch-'A';
    else if(ch>='0'&&ch<='9')idx=26+ch-'0';
    if(idx>=0){
        for(int r=0;r<7;r++)for(int c=0;c<5;c++)
            pixel(x+c,y+r,(font[idx][r]&(1<<(4-c)))?fg:bg);
        return;
    }
    for(int r=0;r<7;r++)for(int c=0;c<5;c++){
        int on=0;
        if(ch==' ' )on=0;
        else if(ch=='.')on=(r==6&&c==2);
        else if(ch==',')on=(r==6&&c==2)||(r==7&&c==1);
        else if(ch==':')on=(c==2&&(r==2||r==5));
        else if(ch==';')on=(c==2&&(r==2||r==5))||(r==7&&c==1);
        else if(ch=='!')on=(c==2&&r<5)||(c==2&&r==6);
        else if(ch=='?')on=(r==0&&c>0&&c<4)||(r==1&&(c==0||c==4))||(r==2&&c==3)||(r==3&&c==2)||(r==5&&c==2);
        else if(ch=='-')on=(r==3&&c>0&&c<4);
        else if(ch=='_')on=(r==6);
        else if(ch=='=')on=(r==2||r==4);
        else if(ch=='/')on=(r+c==4);
        else if(ch=='\\')on=(r==c);
        else if(ch=='>')on=(r==3+c||r==3-c);
        else if(ch=='<')on=(r==c+1||r==5-c);
        else if(ch=='['||ch==']')on=(c==0||c==4||r==0||r==6);
        else if(ch=='(')on=(c==1&&(r==0||r==6))||(c==0&&(r>0&&r<6));
        else if(ch==')')on=(c==3&&(r==0||r==6))||(c==4&&(r>0&&r<6));
        else if(ch=='|')on=(c==2);
        else if(ch=='#')on=(c==1||c==3||r==2||r==4);
        else if(ch=='*')on=(r==3||c==2||(r==1&&c==1)||(r==5&&c==3));
        else if(ch=='+')on=(r==3||c==2);
        else if(ch=='\'')on=(r<2&&c==2);
        else if(ch=='"')on=(r<2&&(c==1||c==3));
        else if(ch=='@')on=(r==0||r==6||c==0||c==4||(r==3&&c==3));
        pixel(x+c,y+r,on?fg:bg);
    }
}
static void draw_text(int x,int y,const char*s,uint32_t fg,uint32_t bg){
    while(*s){glyph(x,y,*s++,fg,bg);x+=7;}
}
static void log_line(const char*s){
    if(log_count<LOG_LINES){unsigned n=0;while(s[n]&&n<LOG_COLS-1){logbuf[log_count][n]=s[n];n++;}logbuf[log_count][n]=0;log_count++;}
    else{
        for(unsigned i=1;i<LOG_LINES;i++)for(unsigned j=0;j<LOG_COLS;j++)logbuf[i-1][j]=logbuf[i][j];
        unsigned n=0;while(s[n]&&n<LOG_COLS-1){logbuf[LOG_LINES-1][n]=s[n];n++;}logbuf[LOG_LINES-1][n]=0;
    }
}
static void log_clear(void){log_count=0;}
static int eq(const char*a,const char*b){while(*a&&*b){if(*a++!=*b++)return 0;}return *a==0&&*b==0;}
static int starts(const char*a,const char*b){while(*b)if(*a++!=*b++)return 0;return 1;}
static void shutdown_cpu(void){
    __asm__ volatile("cli");
    outw(0x604,0x2000);outw(0xB004,0x2000);outw(0x4004,0x3400);
    for(;;)__asm__ volatile("hlt");
}
static void reboot_cpu(void){
    __asm__ volatile("cli");
    for(unsigned i=0;i<100000&&(inb(0x64)&2);i++){}
    outb(0x64,0xFE);
    for(;;)__asm__ volatile("hlt");
}
static void run_command(const char*s){
    if(!*s)return;
    if(eq(s,"help")){log_line("HELP  CLS  ECHO text  ABOUT  UNAME");log_line("WHOAMI HOSTNAME HISTORY  NAP LIST  NAP INFO HELLO");log_line("SHUTDOWN  REBOOT");}
    else if(eq(s,"cls")||eq(s,"clear"))log_clear();
    else if(starts(s,"echo ")){log_line(s+5);}
    else if(eq(s,"about")||eq(s,"ver")||eq(s,"version")){log_line("NextOS 95 / Garmony x86_64");log_line("Experimental hobby operating system.");}
    else if(eq(s,"bits")||eq(s,"uname")){log_line("Kernel: x86_64 freestanding C");log_line("Boot: GRUB Multiboot2 | ABI: System V");}
    else if(eq(s,"hostname"))log_line("nextos");
    else if(eq(s,"whoami"))log_line("guest");
    else if(eq(s,"history")){if(history_len)log_line(command_history);else log_line("No previous command.");}
    else if(eq(s,"nap")){log_line("NAP = Next Application Package");log_line("Commands: NAP LIST / INFO HELLO / VALIDATE");}
    else if(eq(s,"nap list")||eq(s,"nap info hello")||eq(s,"nap validate")){
        struct nap_manifest pkg;
        enum nap_result result=nap_parse_manifest(nap_demo_manifest(),&pkg);
        if(result!=NAP_OK){log_line("NAP manifest error:");log_line(nap_result_string(result));}
        else if(eq(s,"nap list")){log_line("Available demo packages:");log_line(pkg.name);}
        else if(eq(s,"nap info hello")){log_line("Demo package manifest:");log_line(pkg.name);log_line(pkg.version);log_line(pkg.architecture);log_line(pkg.entry);log_line(pkg.description);}
        else{log_line("NAP1 manifest validation: OK");log_line("All required fields are valid.");}
    }
    else if(eq(s,"shutdown")){log_line("Powering off...");shutdown_cpu();}
    else if(eq(s,"reboot")){log_line("Restarting...");reboot_cpu();}
    else{log_line("Unknown command. Type HELP.");}
}
static void draw_icon(int x,int y,int kind,const char*label){
    if(kind==0){rect(x+5,y,34,27,0x000080FF);bevel(x+5,y,34,27,1);rect(x+10,y+5,24,17,0x00C0C0C0);rect(x+12,y+7,20,13,0x00008080);}
    else{rect(x+3,y+5,38,22,0x00E0B000);bevel(x+3,y+5,38,22,1);rect(x+3,y+2,17,7,0x00E0B000);}
    draw_text(x-8,y+32,label,COL_WHITE,COL_DESKTOP);
}
static void draw_window(void){
    rect(win_x,win_y,win_w,win_h,COL_PANEL);bevel(win_x,win_y,win_w,win_h,1);
    rect(win_x+4,win_y+4,win_w-8,20,COL_TITLE);
    draw_text(win_x+12,win_y+10,"GARMONY TERMINAL",COL_WHITE,COL_TITLE);
    rect(win_x+win_w-48,win_y+7,17,14,COL_PANEL);bevel(win_x+win_w-48,win_y+7,17,14,1);
    draw_text(win_x+win_w-44,win_y+10,"_",COL_BLACK,COL_PANEL);
    rect(win_x+win_w-27,win_y+7,17,14,COL_PANEL);bevel(win_x+win_w-27,win_y+7,17,14,1);
    draw_text(win_x+win_w-23,win_y+10,"X",COL_BLACK,COL_PANEL);
    draw_text(win_x+12,win_y+34,"FILE  EDIT  VIEW  HELP",COL_BLACK,COL_PANEL);
    rect(win_x+10,win_y+52,win_w-20,win_h-91,COL_BLACK);
    int maxlines=(win_h-110)/12;
    unsigned start=log_count>(unsigned)maxlines?log_count-(unsigned)maxlines:0;
    for(unsigned i=start;i<log_count;i++)
        draw_text(win_x+20,win_y+62+(int)(i-start)*12,logbuf[i],0x00D0D0D0,COL_BLACK);
    char prompt[112]="C:\\NEXTOS>";
    unsigned k=10;for(size_t i=0;i<input_len&&k<sizeof(prompt)-1;i++)prompt[k++]=input[i];prompt[k]=0;
    draw_text(win_x+20,win_y+win_h-34,prompt,COL_WHITE,COL_BLACK);
    rect(win_x+10,win_y+win_h-25,win_w-20,17,COL_PANEL);
    draw_text(win_x+18,win_y+win_h-20,"GARMONY X86_64  |  NAP READY",COL_BLACK,COL_PANEL);
}
static void draw_start_menu(void){
    rect(3,screen_h-220,190,188,COL_PANEL);bevel(3,screen_h-220,190,188,1);
    rect(8,screen_h-215,34,178,COL_BLUE);
    draw_text(17,screen_h-197,"N",COL_WHITE,COL_BLUE);
    draw_text(52,screen_h-205,"PROGRAMS",COL_BLACK,COL_PANEL);
    draw_text(52,screen_h-174,"GARMONY TERMINAL",COL_BLACK,COL_PANEL);
    draw_text(52,screen_h-148,"MY COMPUTER",COL_BLACK,COL_PANEL);
    draw_text(52,screen_h-122,"NAP PACKAGES",COL_BLACK,COL_PANEL);
    line(48,screen_h-102,185,screen_h-102,COL_DARK);
    draw_text(52,screen_h-83,"SHUT DOWN...",COL_BLACK,COL_PANEL);
}
static void draw_cursor(void){
    /* Small classic arrow cursor. */
    for(int y=0;y<15;y++)for(int x=0;x<10;x++)
        if(x==0||y==0||x==y/2)pixel(mouse_x+x,mouse_y+y,COL_WHITE);
}
static void draw_desktop(void){
    rect(0,0,screen_w,screen_h,COL_DESKTOP);
    draw_text(18,15,"NEXTOS 95",COL_WHITE,COL_DESKTOP);
    draw_icon(22,55,0,"MY COMPUTER");
    draw_icon(22,125,1,"NAP PACKAGES");
    if(window_open)draw_window();
    rect(0,screen_h-32,screen_w,32,COL_PANEL);bevel(0,screen_h-32,screen_w,32,1);
    rect(5,screen_h-27,88,22,COL_PANEL);bevel(5,screen_h-27,88,22,1);
    draw_text(18,screen_h-20,"START",COL_BLACK,COL_PANEL);
    rect(103,screen_h-25,150,18,COL_PANEL);bevel(103,screen_h-25,150,18,1);
    draw_text(112,screen_h-20,"GARMONY TERMINAL",COL_BLACK,COL_PANEL);
    draw_text((int)screen_w-85,screen_h-20,"NEXTOS 95",COL_BLACK,COL_PANEL);
    if(start_open)draw_start_menu();
    draw_cursor();
}
static void keyboard_init(void){
    wait_input();outb(0x64,0xAE); /* enable keyboard */
    wait_input();outb(0x64,0x20);wait_output();uint8_t cfg=inb(0x60);
    cfg=(uint8_t)(cfg|1);cfg=(uint8_t)(cfg&~0x10);
    wait_input();outb(0x64,0x60);ps2_write(cfg);
}
static void mouse_init(void){
    wait_input();outb(0x64,0xA8); /* enable auxiliary device */
    wait_input();outb(0x64,0x20);wait_output();uint8_t cfg=inb(0x60);
    cfg=(uint8_t)(cfg|2);
    wait_input();outb(0x64,0x60);ps2_write(cfg);
    mouse_write(0xF6);mouse_write(0xF4);
}
static char keychar(uint8_t sc){
    static const char map[128]={
    [2]='1',[3]='2',[4]='3',[5]='4',[6]='5',[7]='6',[8]='7',[9]='8',[10]='9',[11]='0',
    [12]='-',[13]='=',[14]='\b',[16]='q',[17]='w',[18]='e',[19]='r',[20]='t',[21]='y',[22]='u',
    [23]='i',[24]='o',[25]='p',[26]='[',[27]=']',[28]='\n',[30]='a',[31]='s',[32]='d',[33]='f',
    [34]='g',[35]='h',[36]='j',[37]='k',[38]='l',[39]=';',[40]='\'',[41]='`',[43]='\\',
    [44]='z',[45]='x',[46]='c',[47]='v',[48]='b',[49]='n',[50]='m',[51]=',',[52]='.',[53]='/',[57]=' '};
    char c=map[sc&0x7f];
    if(shift_down&&c>='a'&&c<='z')c=(char)(c-'a'+'A');
    if(shift_down){if(c=='1')c='!';else if(c=='2')c='@';else if(c=='3')c='#';else if(c=='4')c='$';else if(c=='5')c='%';else if(c=='6')c='^';else if(c=='7')c='&';else if(c=='8')c='*';else if(c=='9')c='(';else if(c=='0')c=')';}
    return c;
}
static void keyboard_poll(void){
    if(!(inb(0x64)&1)||(inb(0x64)&0x20))return;
    uint8_t sc=inb(0x60);
    if(sc==0xE0){extended_scancode=1;return;}
    if(extended_scancode){extended_scancode=0;if(sc==0x48&&history_len){for(size_t i=0;i<history_len;i++)input[i]=command_history[i];input[history_len]=0;input_len=history_len;history_browsing=1;draw_desktop();}else if(sc==0x50&&history_browsing){input_len=0;input[0]=0;history_browsing=0;draw_desktop();}return;}
    if(sc==0x2A||sc==0x36){shift_down=1;return;}
    if(sc==0xAA||sc==0xB6){shift_down=0;return;}
    if(sc&0x80)return;
    char c=keychar(sc);if(!c)return;
    if(c=='\b'){if(input_len)input[--input_len]=0;history_browsing=0;}
    else if(c=='\n'){
        input[input_len]=0;
        for(size_t i=0;i<input_len;i++)command_history[i]=input[i];
        command_history[input_len]=0;history_len=input_len;history_browsing=0;
        char echo[LOG_COLS]; unsigned n=0;
        const char *pr="C:\\NEXTOS> ";
        while(*pr&&n<LOG_COLS-1)echo[n++]=*pr++;
        for(size_t i=0;i<input_len&&n<LOG_COLS-1;i++)echo[n++]=input[i];
        echo[n]=0; log_line(echo);
        run_command(input); input_len=0; input[0]=0;
    }
    else if(c>=32&&c<=126&&input_len<sizeof(input)-1){input[input_len++]=c;input[input_len]=0;history_browsing=0;}
    draw_desktop();
}
static uint8_t mouse_packet[3];static unsigned mouse_cycle;
static void mouse_poll(void){
    if(!(inb(0x64)&1)||(inb(0x64)&0x20)==0)return;
    uint8_t d=inb(0x60);
    if(mouse_cycle==0){if(!(d&8))return;mouse_packet[0]=d;mouse_cycle=1;return;}
    mouse_packet[mouse_cycle++]=d;
    if(mouse_cycle<3)return;
    mouse_cycle=0;
    int dx=(int8_t)mouse_packet[1],dy=(int8_t)mouse_packet[2];
    if(!(mouse_packet[0]&0x40))mouse_x+=dx;
    if(!(mouse_packet[0]&0x80))mouse_y-=dy;
    if(mouse_x<0)mouse_x=0;
    if(mouse_y<0)mouse_y=0;
    if(mouse_x>=(int)screen_w)mouse_x=(int)screen_w-1;
    if(mouse_y>=(int)screen_h)mouse_y=(int)screen_h-1;
    old_left=mouse_left;mouse_left=(mouse_packet[0]&1)!=0;
    if(mouse_left&&!old_left){
        if(mouse_y>=(int)screen_h-32&&mouse_x<100)start_open=!start_open;
        else if(start_open&&mouse_y>(int)screen_h-96&&mouse_y<(int)screen_h-65&&mouse_x<195)shutdown_cpu();
        else if(start_open&&mouse_y>(int)screen_h-185&&mouse_y<(int)screen_h-155&&mouse_x<195){window_open=1;start_open=0;}
        else if(start_open&&mouse_y>(int)screen_h-160&&mouse_y<(int)screen_h-130&&mouse_x<195){log_line("My Computer: storage browser is not implemented yet.");window_open=1;start_open=0;}
        else if(start_open&&mouse_y>(int)screen_h-135&&mouse_y<(int)screen_h-105&&mouse_x<195){log_line("NAP Manager: package manifest preview.");window_open=1;start_open=0;}
        else if(mouse_x>=win_x+win_w-27&&mouse_x<=win_x+win_w-10&&mouse_y>=win_y+7&&mouse_y<=win_y+22)window_open=0;
        else if(mouse_y>=(int)screen_h-32&&mouse_x>=103&&mouse_x<=253)window_open=1;
        else if(mouse_y>=win_y+4&&mouse_y<=win_y+24&&mouse_x>=win_x&&mouse_x<win_x+win_w){drag_window=1;drag_dx=mouse_x-win_x;drag_dy=mouse_y-win_y;}
        else if(mouse_y<110&&mouse_x<110){window_open=1;} 
        else if(mouse_y>=125&&mouse_y<=180&&mouse_x<100){log_line("NAP Manager preview: manifest scaffold.");}
    }
    if(!mouse_left)drag_window=0;
    if(drag_window){win_x=mouse_x-drag_dx;win_y=mouse_y-drag_dy;
        if(win_x<0)win_x=0;
        if(win_y<0)win_y=0;
        if(win_x+win_w>(int)screen_w)win_x=(int)screen_w-win_w;
        if(win_y+win_h>(int)screen_h-32)win_y=(int)screen_h-32-win_h;
    }
    draw_desktop();
}
void kernel_main(void){
    serial_init();
    serial_text("\r\nGARMONY: kernel_main reached (x86_64).\r\n");
    uint64_t addr=mb_fb_addr;
    uint32_t w=mb_fb_width,h=mb_fb_height,p=mb_fb_pitch,bpp=mb_fb_bpp,fbtype=mb_fb_type;
    serial_text("FB address="); serial_hex(addr); serial_text("\r\n");
    serial_text("FB width="); serial_dec(w); serial_text(" height="); serial_dec(h);
    serial_text(" pitch="); serial_dec(p); serial_text(" bpp="); serial_dec(bpp); serial_text(" type="); serial_dec(fbtype); serial_text("\r\n");
    if(addr==0 || w<640 || h<480 || bpp!=32 || fbtype!=1 || (uint64_t)p<(uint64_t)w*4u || (p&3u) ||
       addr>0xFFFFFFFFull || (uint64_t)p*h > 0x100000000ull-addr){
        serial_text("GARMONY ERROR: invalid RGB framebuffer metadata/range. HALT.\r\n");
        volatile uint16_t *vga=(volatile uint16_t*)0xB8000;
        const char *msg="Garmony: framebuffer invalid. Check serial.log";
        for(unsigned i=0;msg[i]&&i<80;i++)vga[i]=(uint16_t)(0x4F00u|(uint8_t)msg[i]);
        for(;;)__asm__ volatile("cli; hlt");
    }
    serial_text("GARMONY: framebuffer accepted; drawing desktop.\r\n");
    fb=(volatile uint32_t*)(uintptr_t)addr;
    pitch_px=p/4;screen_w=w;screen_h=h;fb_ok=1;
    log_line("Welcome to NextOS 95.");
    log_line("Garmony x86_64 graphical kernel started.");
    log_line("Framebuffer: Multiboot2 32-bit RGB.");
    log_line("Mouse: drag title bar; use X to close.");
    log_line("Type HELP; UP/DOWN recalls last command.");
    keyboard_init();mouse_init();
    draw_desktop();
    for(;;){keyboard_poll();mouse_poll();}
}
