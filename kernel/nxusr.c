/* SPDX-License-Identifier: MIT */
#include "nxusr.h"
#include "nwm.h"
#include "nap_n11.h"
#include "nap_apps.h"
#include "app.h"
void nxusr_init(struct desktop *d) {
    desktop_init(d);
    nwm_set_screen(gfx_width(),gfx_height()>DESKTOP_TASKBAR_H?gfx_height()-DESKTOP_TASKBAR_H:gfx_height());
}
enum shell_action nxusr_pointer(struct desktop *d,struct shell *sh,const struct mouse_event *ev) {
    int had_apps=nextos_app_running_count()!=0;
    int was_down=d->mouse_left;
    enum shell_action action=desktop_mouse(d,sh,ev);
    if(!ev)return action;
    int pressed=ev->left&&!was_down;
    int released=!ev->left&&was_down;
    int hit=pressed?nwm_window_at(d->mouse_x,d->mouse_y)!=0:0;
    nap_n11_pointer(d->mouse_x,d->mouse_y,ev->left,pressed,released);
    if(had_apps&&pressed&&!hit)desktop_handle_click(d,sh);
    return action;
}
void nxusr_render(const struct desktop *d,const struct shell *sh) {
    desktop_draw(d,sh);
    nap_n11_render();
    /* The pointer is a shell overlay: always compose it after NAP surfaces. */
    desktop_draw_cursor(d);
}
