/* SPDX-License-Identifier: MIT */
#include "nwm.h"
#include <stddef.h>
static struct nwm_window windows[NWM_MAX_WINDOWS];
static uint8_t zorder[NWM_MAX_WINDOWS];
static unsigned count;
static uint32_t next_id,focused,screen_w,screen_h,drag_id;
static int drag_mode,last_x,last_y;
enum { DRAG_NONE=0,DRAG_MOVE=1,DRAG_RESIZE=2 };
static int slot_of(uint32_t id) {
    for(unsigned i=0;i<NWM_MAX_WINDOWS;i++) if(windows[i].alive&&windows[i].id==id)return (int)i;
    return -1;
}
static void clamp_window(struct nwm_window *w) {
    int maxw=(int)screen_w,maxh=(int)screen_h;
    if(w->bounds.w>(int)screen_w)w->bounds.w=maxw;
    if(w->bounds.h>(int)screen_h)w->bounds.h=maxh;
    if(w->bounds.w<(int)w->min_width)w->bounds.w=(int)w->min_width;
    if(w->bounds.h<(int)w->min_height)w->bounds.h=(int)w->min_height;
    if(w->bounds.x<0)w->bounds.x=0;
    if(w->bounds.y<0)w->bounds.y=0;
    if(w->bounds.x+w->bounds.w>(int)screen_w)w->bounds.x=(int)screen_w-w->bounds.w;
    if(w->bounds.y+w->bounds.h>(int)screen_h)w->bounds.y=(int)screen_h-w->bounds.h;
    if(w->bounds.x<0)w->bounds.x=0;
    if(w->bounds.y<0)w->bounds.y=0;
}
void nwm_init(void) {
    for(unsigned i=0;i<NWM_MAX_WINDOWS;i++)windows[i].alive=0;
    count=0;next_id=1;focused=drag_id=0;drag_mode=DRAG_NONE;screen_w=800;screen_h=600;
}
void nwm_set_screen(uint32_t w,uint32_t h){if(w&&h){screen_w=w;screen_h=h;}}
uint32_t nwm_window_create(n11_client_id c,n11_surface_id s,struct rect r,uint32_t flags) {
    struct n11_surface *surface=n11_surface_get(s);
    if(!n11_client_valid(c)||!surface||surface->owner!=c||r.w<=0||r.h<=0)return 0;
    if(count>=NWM_MAX_WINDOWS)return 0;
    for(unsigned i=0;i<NWM_MAX_WINDOWS;i++)if(!windows[i].alive){
        struct nwm_window *w=&windows[i];
        w->id=next_id++;if(!next_id)next_id=1;
        w->client=c;w->surface=s;w->bounds=r;w->source_x=r.x;w->source_y=r.y;w->flags=flags|NWM_WINDOW_VISIBLE;
        w->min_width=120;w->min_height=80;w->alive=1;
        zorder[count++]=(uint8_t)i;clamp_window(w);nwm_window_focus(w->id);
        struct n11_event ev={.type=N11_EVENT_CONFIGURE,.width=w->bounds.w,.height=w->bounds.h};
        (void)n11_event_send(c,&ev);
        return w->id;
    }
    return 0;
}
int nwm_window_destroy(uint32_t id) {
    int s=slot_of(id);if(s<0)return 0;
    struct nwm_window *w=&windows[s];
    struct n11_event ev={.type=N11_EVENT_CLOSE_REQUEST};
    (void)n11_event_send(w->client,&ev);
    w->alive=0;
    for(unsigned i=0;i<count;i++)if(zorder[i]==(uint8_t)s){
        for(unsigned j=i+1;j<count;j++)zorder[j-1]=zorder[j];
        --count;break;
    }
    if(focused==id)focused=count?windows[zorder[count-1]].id:0;
    if(drag_id==id){drag_id=0;drag_mode=DRAG_NONE;}
    return 1;
}
int nwm_window_move(uint32_t id,int x,int y){int s=slot_of(id);if(s<0)return 0;windows[s].bounds.x=x;windows[s].bounds.y=y;clamp_window(&windows[s]);return 1;}
int nwm_window_resize(uint32_t id,int w,int h){int s=slot_of(id);if(s<0)return 0;if(!(windows[s].flags&NWM_WINDOW_RESIZABLE))return 0;windows[s].bounds.w=w;windows[s].bounds.h=h;clamp_window(&windows[s]);struct n11_event ev={.type=N11_EVENT_CONFIGURE,.width=windows[s].bounds.w,.height=windows[s].bounds.h};return n11_event_send(windows[s].client,&ev);}
int nwm_window_set_source(uint32_t id,int x,int y){int s=slot_of(id);if(s<0||x<0||y<0)return 0;windows[s].source_x=x;windows[s].source_y=y;return 1;}
int nwm_window_focus(uint32_t id){
    int s=slot_of(id);if(s<0)return 0;
    if(focused&&focused!=id){int old=slot_of(focused);if(old>=0){struct n11_event ev={.type=N11_EVENT_FOCUS_OUT};(void)n11_event_send(windows[old].client,&ev);}}
    unsigned pos=count;for(unsigned i=0;i<count;i++)if(zorder[i]==(uint8_t)s){pos=i;break;}
    if(pos<count){for(unsigned i=pos+1;i<count;i++)zorder[i-1]=zorder[i];zorder[count-1]=(uint8_t)s;}
    focused=id;struct n11_event ev={.type=N11_EVENT_FOCUS_IN};(void)n11_event_send(windows[s].client,&ev);return 1;
}
uint32_t nwm_focused_window(void){return focused;}
const struct nwm_window *nwm_window_get(uint32_t id){int s=slot_of(id);return s<0?0:&windows[s];}
uint32_t nwm_window_at(int x,int y){for(unsigned n=count;n>0;n--){const struct nwm_window *w=&windows[zorder[n-1]];if((w->flags&NWM_WINDOW_VISIBLE)&&rect_contains(w->bounds,x,y))return w->id;}return 0;}
int nwm_pointer(int x,int y,int down,int pressed,int released){
    int captured=0;
    if(pressed){
        uint32_t id=nwm_window_at(x,y);
        if(id){
            (void)nwm_window_focus(id);
            const struct nwm_window *w=nwm_window_get(id);
            if(w){
                if((w->flags&NWM_WINDOW_RESIZABLE)&&
                   x>=w->bounds.x+w->bounds.w-NWM_RESIZE_GRIP&&
                   y>=w->bounds.y+w->bounds.h-NWM_RESIZE_GRIP){
                    drag_mode=DRAG_RESIZE; captured=1;
                } else if((w->flags&(NWM_WINDOW_DECORATED|NWM_WINDOW_DRAGGABLE))&&
                          y<w->bounds.y+NWM_TITLE_HEIGHT&&
                          x<w->bounds.x+w->bounds.w-36){
                    drag_mode=DRAG_MOVE; captured=1;
                } else drag_mode=DRAG_NONE;
                drag_id=id;last_x=x;last_y=y;
            }
        } else { drag_id=0;drag_mode=DRAG_NONE; }
    }
    if(down&&drag_id&&drag_mode){
        const struct nwm_window *cw=nwm_window_get(drag_id);
        if(cw){
            int dx=x-last_x,dy=y-last_y;
            int slot=slot_of(drag_id);
            if(slot>=0){
                struct nwm_window *w=&windows[slot];
                if(drag_mode==DRAG_MOVE)(void)nwm_window_move(drag_id,w->bounds.x+dx,w->bounds.y+dy);
                else (void)nwm_window_resize(drag_id,w->bounds.w+dx,w->bounds.h+dy);
            }
            last_x=x;last_y=y;captured=1;
        }
    }
    if(released){drag_id=0;drag_mode=DRAG_NONE;}
    return captured;
}
int nwm_pointer_captured(void){return drag_id!=0&&drag_mode!=DRAG_NONE;}
void nwm_compose(void){
    for(unsigned n=0;n<count;n++){
        const struct nwm_window *w=&windows[zorder[n]];
        if(!w->alive||!(w->flags&NWM_WINDOW_VISIBLE))continue;
        struct n11_surface *s=n11_surface_get(w->surface);if(!s||!s->pixels)continue;
        int src_w=(int)s->width-w->source_x;
        int src_h=(int)s->height-w->source_y;
        if(src_w<=0||src_h<=0||w->bounds.w<=0||w->bounds.h<=0)continue;
        for(int y=0;y<w->bounds.h;y++)for(int x=0;x<w->bounds.w;x++){
            int sx=w->source_x+(int)(((unsigned)x*(unsigned)src_w)/(unsigned)w->bounds.w);
            int sy=w->source_y+(int)(((unsigned)y*(unsigned)src_h)/(unsigned)w->bounds.h);
            uint32_t c=s->pixels[(uint32_t)sy*s->stride+(uint32_t)sx];
            if(c)gfx_pixel(w->bounds.x+x,w->bounds.y+y,c);
        }
        if(w->flags&NWM_WINDOW_DECORATED){
            uint32_t title=(w->id==focused)?0x003478F6u:0x00243752u;
            gfx_fill(w->bounds.x,w->bounds.y,w->bounds.w,NWM_TITLE_HEIGHT,title);
            gfx_hline(w->bounds.x,w->bounds.y+w->bounds.h-1,w->bounds.w,0x00324862u);
        }
    }
}
