#include "n11.h"
#include "nwm.h"
#include "check.h"
static uint32_t pixels[320*200];
int main(void) {
    CHECK(gfx_init(800,600));
    n11_init(); nwm_init(); nwm_set_screen(800,600);
    n11_client_id c=n11_client_connect("test-client");
    CHECK(c!=0);
    n11_surface_id s=n11_surface_create(c,pixels,320,200,320);
    CHECK(s!=0);
    uint32_t w=nwm_window_create(c,s,(struct rect){40,50,320,200},
        NWM_WINDOW_DECORATED|NWM_WINDOW_RESIZABLE);
    CHECK(w!=0);
    CHECK(nwm_focused_window()==w);
    CHECK(nwm_window_at(80,90)==w);
    CHECK(nwm_window_move(w,100,120));
    CHECK(nwm_window_get(w)->bounds.x==100);
    CHECK(nwm_window_resize(w,400,260));
    CHECK(nwm_window_get(w)->bounds.w==400);
    CHECK(nwm_window_set_source(w,12,16));
    CHECK(nwm_window_get(w)->source_x==12);
    CHECK(nwm_window_get(w)->source_y==16);
    CHECK(nwm_window_move(w,100,120));
    CHECK(nwm_pointer(120,125,1,1,0));
    CHECK(nwm_pointer(140,145,1,0,0));
    CHECK(nwm_window_get(w)->bounds.x==120);
    CHECK(nwm_window_get(w)->bounds.y==140);
    (void)nwm_pointer(140,145,0,0,1);
    CHECK(nwm_pointer(510,395,1,1,0));
    CHECK(nwm_pointer(530,405,1,0,0));
    CHECK(nwm_window_get(w)->bounds.w==420);
    CHECK(nwm_window_get(w)->bounds.h==270);
    (void)nwm_pointer(530,405,0,0,1);
    CHECK(n11_surface_damage(c,s,12,16,40,30));
    pixels[50u*320u+20u]=0x00123456u;
    nwm_compose();
    int found=0;
    for(unsigned yy=140;yy<410;yy++)for(unsigned xx=120;xx<540;xx++)
        if(gfx_backbuffer()[yy*800u+xx]==0x00123456u)found=1;
    CHECK(found);
    struct n11_event event;
    CHECK(n11_event_poll(c,&event));
    CHECK(event.type==N11_EVENT_CONFIGURE || event.type==N11_EVENT_FOCUS_IN);
    CHECK(nwm_window_destroy(w));
    CHECK(nwm_window_get(w)==0);
    CHECK(n11_client_disconnect(c));
    return check_report("nwm");
}
