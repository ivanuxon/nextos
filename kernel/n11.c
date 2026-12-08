/* SPDX-License-Identifier: MIT */
#include "n11.h"
#include <stddef.h>

#define N11_EVENT_QUEUE 32u
struct event_queue {
    struct n11_event items[N11_EVENT_QUEUE];
    uint8_t head, count;
};
static struct n11_client clients[N11_MAX_CLIENTS];
static struct n11_surface surfaces[N11_MAX_SURFACES];
static struct event_queue queues[N11_MAX_CLIENTS];
static uint32_t next_client, next_surface, next_serial;

static int str_copy(char *dst, const char *src, unsigned cap) {
    unsigned i=0;
    if (!src || !src[0]) return 0;
    while (src[i] && i+1u<cap) { dst[i]=src[i]; ++i; }
    dst[i]=0;
    return i != 0;
}
static int client_slot(n11_client_id id) {
    for (unsigned i=0;i<N11_MAX_CLIENTS;i++)
        if (clients[i].alive && clients[i].id==id) return (int)i;
    return -1;
}
void n11_init(void) {
    for(unsigned i=0;i<N11_MAX_CLIENTS;i++) {
        clients[i].alive=0; clients[i].id=0; clients[i].name[0]=0;
        queues[i].head=queues[i].count=0;
    }
    for(unsigned i=0;i<N11_MAX_SURFACES;i++) surfaces[i].alive=0;
    next_client=1; next_surface=1; next_serial=1;
}
n11_client_id n11_client_connect(const char *name) {
    if(!name || !name[0]) return 0;
    for(unsigned i=0;i<N11_MAX_CLIENTS;i++) if(!clients[i].alive) {
        clients[i].id=next_client++;
        if(!next_client) next_client=1;
        if(!str_copy(clients[i].name,name,sizeof(clients[i].name))) return 0;
        clients[i].alive=1;
        queues[i].head=queues[i].count=0;
        return clients[i].id;
    }
    return 0;
}
int n11_client_disconnect(n11_client_id client) {
    int slot=client_slot(client);
    if(slot<0) return 0;
    for(unsigned i=0;i<N11_MAX_SURFACES;i++)
        if(surfaces[i].alive && surfaces[i].owner==client) surfaces[i].alive=0;
    clients[slot].alive=0;
    queues[slot].head=queues[slot].count=0;
    return 1;
}
int n11_client_valid(n11_client_id client) { return client_slot(client)>=0; }
const struct n11_client *n11_client_get(n11_client_id client) {
    int s=client_slot(client); return s<0?0:&clients[s];
}
n11_surface_id n11_surface_create(n11_client_id client,uint32_t *pixels,
                                  uint32_t width,uint32_t height,uint32_t stride) {
    if(!n11_client_valid(client) || !pixels || !width || !height ||
       width>2560u || height>1440u || stride<width) return 0;
    for(unsigned i=0;i<N11_MAX_SURFACES;i++) if(!surfaces[i].alive) {
        struct n11_surface *s=&surfaces[i];
        s->id=next_surface++; if(!next_surface) next_surface=1;
        s->owner=client; s->pixels=pixels; s->width=width; s->height=height;
        s->stride=stride; s->generation=1; s->visible=1; s->alive=1;
        return s->id;
    }
    return 0;
}
int n11_surface_destroy(n11_client_id client,n11_surface_id id) {
    struct n11_surface *s=n11_surface_get(id);
    if(!s || s->owner!=client) return 0;
    s->alive=0; s->pixels=0; return 1;
}
struct n11_surface *n11_surface_get(n11_surface_id id) {
    for(unsigned i=0;i<N11_MAX_SURFACES;i++)
        if(surfaces[i].alive && surfaces[i].id==id) return &surfaces[i];
    return 0;
}
int n11_surface_damage(n11_client_id client,n11_surface_id id,
                       int x,int y,int width,int height) {
    struct n11_surface *s=n11_surface_get(id);
    if(!s || s->owner!=client || width<=0 || height<=0 ||
       x<0 || y<0 || (uint32_t)x>=s->width || (uint32_t)y>=s->height) return 0;
    if((uint32_t)(x+width)>s->width) width=(int)s->width-x;
    if((uint32_t)(y+height)>s->height) height=(int)s->height-y;
    (void)width; (void)height;
    ++s->generation;
    if(!s->generation) s->generation=1;
    return 1;
}
int n11_event_send(n11_client_id client,const struct n11_event *event) {
    int slot=client_slot(client);
    if(slot<0 || !event || event->type==N11_EVENT_NONE) return 0;
    struct event_queue *q=&queues[slot];
    if(q->count>=N11_EVENT_QUEUE) return 0;
    unsigned tail=(unsigned)(q->head+q->count)%N11_EVENT_QUEUE;
    q->items[tail]=*event;
    q->items[tail].serial=next_serial++;
    if(!next_serial) next_serial=1;
    ++q->count;
    return 1;
}
int n11_event_poll(n11_client_id client,struct n11_event *event) {
    int slot=client_slot(client);
    if(slot<0 || !event || !queues[slot].count) return 0;
    struct event_queue *q=&queues[slot];
    *event=q->items[q->head];
    q->head=(uint8_t)((q->head+1u)%N11_EVENT_QUEUE);
    --q->count;
    return 1;
}
