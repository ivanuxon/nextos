/* SPDX-License-Identifier: MIT */
#include "nap_n11.h"
#include "nap_apps.h"
#include "n11.h"
#include "nwm.h"
#include "gfx.h"
#include "app.h"
#include <stddef.h>

#define NAP_N11_MAX_WINDOWS 6u
#define NAP_N11_SURFACE_W 640u
#define NAP_N11_SURFACE_H 480u

struct nap_window_binding {
    char id[NEXTOS_APP_ID_MAX+1u];
    n11_client_id client;
    n11_surface_id surface;
    uint32_t window;
    uint32_t pixels[NAP_N11_SURFACE_W*NAP_N11_SURFACE_H];
    uint8_t alive;
};

/* One full-screen scratch target is reused. Each NAP window gets a compact,
 * independent surface containing only its own client area. */
static uint32_t scratch[GFX_MAX_W*GFX_MAX_H];
static struct nap_window_binding bindings[NAP_N11_MAX_WINDOWS];

static int same_id(const char *a,const char *b){
    if(!a||!b)return 0;
    while(*a&&*a==*b){++a;++b;}
    return *a==*b;
}
static void copy_id(char *dst,const char *src){
    unsigned i=0;
    if(src)while(src[i]&&i<NEXTOS_APP_ID_MAX){dst[i]=src[i];++i;}
    dst[i]=0;
}
static int running_id(const char *id){
    for(unsigned i=0;i<nextos_app_running_count();i++){
        const struct nextos_app *a=nextos_app_running_at(i);
        if(a&&same_id(a->id,id))return 1;
    }
    return 0;
}
static struct nap_window_binding *binding_for(const char *id,int create){
    struct nap_window_binding *free_slot=0;
    for(unsigned i=0;i<NAP_N11_MAX_WINDOWS;i++){
        if(bindings[i].alive&&same_id(bindings[i].id,id))return &bindings[i];
        if(!bindings[i].alive&&!free_slot)free_slot=&bindings[i];
    }
    if(!create||!free_slot)return 0;
    free_slot->client=n11_client_connect(id);
    if(!free_slot->client)return 0;
    copy_id(free_slot->id,id);
    free_slot->window=0;
    free_slot->alive=1;
    return free_slot;
}
static void binding_release(struct nap_window_binding *b){
    if(!b||!b->alive)return;
    if(b->window)(void)nwm_window_destroy(b->window);
    if(b->surface)(void)n11_surface_destroy(b->client,b->surface);
    if(b->client)(void)n11_client_disconnect(b->client);
    b->window=0;b->surface=0;b->client=0;b->alive=0;b->id[0]=0;
}
static struct nap_window_binding *binding_by_window(uint32_t id){
    for(unsigned i=0;i<NAP_N11_MAX_WINDOWS;i++)
        if(bindings[i].alive&&bindings[i].window==id)return &bindings[i];
    return 0;
}
void nap_n11_init(void){
    for(unsigned i=0;i<NAP_N11_MAX_WINDOWS;i++)binding_release(&bindings[i]);
}
void nap_n11_shutdown(void){
    for(unsigned i=0;i<NAP_N11_MAX_WINDOWS;i++)binding_release(&bindings[i]);
}
void nap_n11_render(void){
    const struct nextos_app *focused_app=nextos_app_active();
    const char *focused_id=focused_app?focused_app->id:0;
    uint32_t sw=gfx_width(),sh=gfx_height();
    if(!sw||!sh||sw>GFX_MAX_W||sh>GFX_MAX_H)return;

    /* Retire windows whose applications have exited. */
    for(unsigned i=0;i<NAP_N11_MAX_WINDOWS;i++)
        if(bindings[i].alive&&!running_id(bindings[i].id))binding_release(&bindings[i]);

    unsigned count=nextos_app_running_count();
    for(unsigned i=0;i<count&&i<NAP_N11_MAX_WINDOWS;i++){
        const struct nextos_app *app=nextos_app_running_at(i);
        if(!app)continue;
        struct nap_window_binding *b=binding_for(app->id,1);
        if(!b)continue;
        (void)nextos_app_select(app->id);

        for(uint32_t q=0;q<sw*sh;q++)scratch[q]=0;
        if(!gfx_target_begin(scratch,sw,sh,sw))continue;
        nap_apps_draw_active();
        gfx_target_end();

        struct rect r=nap_apps_window_rect();
        if(r.w<=0||r.h<=0)continue;
        int cw=r.w<(int)NAP_N11_SURFACE_W?r.w:(int)NAP_N11_SURFACE_W;
        int ch=r.h<(int)NAP_N11_SURFACE_H?r.h:(int)NAP_N11_SURFACE_H;
        if(r.x<0||r.y<0||r.x+cw>(int)sw||r.y+ch>(int)sh)continue;
        if(!b->surface){
            b->surface=n11_surface_create(b->client,b->pixels,(uint32_t)cw,
                (uint32_t)ch,NAP_N11_SURFACE_W);
            if(!b->surface)continue;
        }
        for(unsigned q=0;q<NAP_N11_SURFACE_W*NAP_N11_SURFACE_H;q++)
            b->pixels[q]=0x00233750u;
        for(int y=0;y<ch;y++)
            for(int x=0;x<cw;x++)
                b->pixels[(unsigned)y*NAP_N11_SURFACE_W+(unsigned)x]=
                    scratch[(unsigned)(r.y+y)*sw+(unsigned)(r.x+x)];

        if(!b->window){
            b->window=nwm_window_create(b->client,b->surface,r,
                NWM_WINDOW_VISIBLE|NWM_WINDOW_RESIZABLE|NWM_WINDOW_DRAGGABLE);
            if(!b->window)continue;
        }
        /* NWM owns current position and size after the first configure. */
        (void)nwm_window_set_source(b->window,0,0);
        (void)n11_surface_damage(b->client,b->surface,0,0,
            (int)NAP_N11_SURFACE_W,(int)NAP_N11_SURFACE_H);
    }
    /* Rendering every client must not steal keyboard focus from the window
       selected by the user. */
    if(focused_id&&running_id(focused_id))(void)nextos_app_select(focused_id);
    nwm_compose();
}
void nap_n11_pointer(int x,int y,int down,int pressed,int released){
    int was_captured=nwm_pointer_captured();
    uint32_t under;
    if(pressed) under=nwm_window_at(x,y);
    else if(down||released) under=nwm_focused_window();
    else {
        under=nwm_window_at(x,y);
        if(under!=nwm_focused_window())under=0;
    }
    (void)nwm_pointer(x,y,down,pressed,released);
    if(pressed&&!under)return;
    if(pressed&&under){
        struct nap_window_binding *b=binding_by_window(under);
        if(b)(void)nextos_app_select(b->id);
    }
    if(was_captured||nwm_pointer_captured())return;
    if(!under)under=nwm_focused_window();
    struct nap_window_binding *b=binding_by_window(under);
    if(!b)return;
    const struct nextos_app *active=nextos_app_active();
    if(!pressed&&(!active||!same_id(active->id,b->id)))return;
    if(pressed)(void)nextos_app_select(b->id);
    (void)nap_apps_handle_mouse(x,y,down,pressed,released);
}
