// Object pools (0x80046030 - 0x80046724): seven free lists, each with an init (link every
// entry to the next), an alloc (pop the head) and a free (push back). Four are heap-allocated
// by RR_poolsAlloc with sizes from link.c's RR_memLayoutInit, three are static arrays.
#include "common.h"
#include "bike.h"
#include "road.h"
#include "particle.h"

extern void *RR_heapAlloc(s32 heap, u32 size);
extern void _bzero(void *dst, s32 n);

extern u32 g_prop_pool_size;          // Prop count
extern u32 g_bike_pool_size;          // Bike and Rider count
extern u32 g_traffic_pool_size;          // Traffic count

extern Bike *g_bike_pool;
extern Rider *g_rider_pool;
extern Prop *g_prop_pool;
extern Traffic *g_traffic_pool;
extern Bike *g_bikes;
extern Rider *g_riders;

extern Bike *g_bike_free;       // the free lists
extern Rider *g_rider_free;
extern Prop *g_prop_free;
extern Traffic *g_traffic_free;
extern Obstacle *g_obstacle_free;
extern Emitter *g_emitter_free;
extern Particle *g_particle_free;

extern s32 g_bike_used;          // entries in use
extern s32 g_rider_used;
extern s32 g_prop_used;
extern s32 g_traffic_used;
extern s32 g_obstacle_used;
extern s32 g_emitter_used;
extern s32 g_particle_used;

extern Obstacle g_obstacle_pool[192];
extern Emitter g_emitter_pool[10];
extern Particle g_particle_pool[35];

void RR_poolsAlloc(void) {
    g_bike_pool = RR_heapAlloc(0, g_bike_pool_size * sizeof(Bike));
    _bzero(g_bike_pool, g_bike_pool_size * sizeof(Bike));
    g_rider_pool = RR_heapAlloc(0, g_bike_pool_size * sizeof(Rider));
    _bzero(g_rider_pool, g_bike_pool_size * sizeof(Rider));
    g_prop_pool = RR_heapAlloc(0, g_prop_pool_size * sizeof(Prop));
    _bzero(g_prop_pool, g_prop_pool_size * sizeof(Prop));
    g_traffic_pool = RR_heapAlloc(0, g_traffic_pool_size * sizeof(Traffic));
    _bzero(g_traffic_pool, g_traffic_pool_size * sizeof(Traffic));
    g_bikes = g_bike_pool;
    g_riders = g_rider_pool;
}

void RR_bikePoolInit(void) {
    s32 i;
    s32 n = g_bike_pool_size;

    for (i = 0; i < n; i++) {
        g_bike_pool[i].state = 0;
        if (i != n - 1) {
            g_bike_pool[i].next = &g_bike_pool[i + 1];
        } else {
            g_bike_pool[i].next = NULL;
        }
    }
    g_bike_used = 0;
    g_bike_free = g_bike_pool;
}

Bike *RR_bikeAlloc(void) {
    Bike *p = g_bike_free;

    if (p != NULL) {
        g_bike_free = p->next;
        g_bike_used++;
    }
    return p;
}

void RR_bikeFree(Bike *p) {
    Bike *old = g_bike_free;
    s32 n = g_bike_used;

    g_bike_free = p;
    p->state = 0;
    p->next = old;
    g_bike_used = n - 1;
}

void RR_riderPoolInit(void) {
    s32 i;
    s32 n = g_bike_pool_size;

    for (i = 0; i < n; i++) {
        g_rider_pool[i].state = 0;
        if (i != n - 1) {
            g_rider_pool[i].next = &g_rider_pool[i + 1];
        } else {
            g_rider_pool[i].next = NULL;
        }
    }
    g_rider_used = 0;
    g_rider_free = g_rider_pool;
}

Rider *RR_riderAlloc(void) {
    Rider *p = g_rider_free;

    if (p != NULL) {
        g_rider_free = p->next;
        g_rider_used++;
    }
    return p;
}

void RR_riderFree(Rider *p) {
    Rider *old = g_rider_free;
    s32 n = g_rider_used;

    g_rider_free = p;
    p->state = 0;
    p->next = old;
    g_rider_used = n - 1;
}

void RR_propPoolInit(void) {
    s32 i;
    s32 n = g_prop_pool_size;

    for (i = 0; i < n; i++) {
        g_prop_pool[i].state = 0;
        g_prop_pool[i].number = -1;
        if (i != n - 1) {
            g_prop_pool[i].next = &g_prop_pool[i + 1];
        } else {
            g_prop_pool[i].next = NULL;
        }
    }
    g_prop_used = 0;
    g_prop_free = g_prop_pool;
}

Prop *RR_propAlloc(void) {
    Prop *p = g_prop_free;

    if (p != NULL) {
        g_prop_free = p->next;
        g_prop_used++;
    }
    return p;
}

void RR_propFree(Prop *p) {
    Prop *old = g_prop_free;
    s32 n = g_prop_used;

    g_prop_free = p;
    p->state = 0;
    p->next = old;
    g_prop_used = n - 1;
}

void RR_trafficPoolInit(void) {
    s32 i;
    s32 n = g_traffic_pool_size;

    for (i = 0; i < n; i++) {
        g_traffic_pool[i].drive_mode = 0;
        g_traffic_pool[i].is_driving = 0;
        g_traffic_pool[i].number = -1;
        if (i != n - 1) {
            g_traffic_pool[i].next = &g_traffic_pool[i + 1];
        } else {
            g_traffic_pool[i].next = NULL;
        }
    }
    g_traffic_used = 0;
    g_traffic_free = g_traffic_pool;
}

Traffic *RR_trafficAlloc(void) {
    Traffic *p = g_traffic_free;

    if (p != NULL) {
        Traffic *next = p->next;
        s32 n = g_traffic_used;

        p->next = NULL;
        g_traffic_free = next;
        g_traffic_used = n + 1;
    }
    return p;
}

void RR_trafficFree(Traffic *p) {
    Traffic *old = g_traffic_free;
    s32 n = g_traffic_used;
    g_traffic_free = p;
    p->drive_mode = 0;
    p->index = -1;
    p->next = old;
    g_traffic_used = n - 1;
}

void RR_obstaclePoolInit(void) {
    s32 i;

    for (i = 0; i < 192; i++) {
        g_obstacle_pool[i].dist = -1.0f;
        if (i != 191) {
            g_obstacle_pool[i].next = &g_obstacle_pool[i + 1];
        } else {
            g_obstacle_pool[191].next = NULL;
        }
    }
    g_obstacle_free = g_obstacle_pool;
    g_obstacle_used = 0;
}

Obstacle *RR_obstacleAlloc(void) {
    Obstacle *p = g_obstacle_free;

    if (p != NULL) {
        g_obstacle_free = p->next;
        g_obstacle_used++;
    }
    return p;
}

void RR_obstacleFree(Obstacle *p) {
    Obstacle *old = g_obstacle_free;
    s32 n = g_obstacle_used;

    g_obstacle_free = p;
    p->next = old;
    g_obstacle_used = n - 1;
}

void RR_emitterPoolInit(void) {
    s32 i;

    for (i = 0; i < 10; i++) {
        g_emitter_pool[i].unk0 = -1;
        g_emitter_pool[i].count = -1;
        if (i != 9) {
            g_emitter_pool[i].next = &g_emitter_pool[i + 1];
        } else {
            g_emitter_pool[9].next = NULL;
        }
    }
    g_emitter_free = g_emitter_pool;
    g_emitter_used = 0;
}

Emitter *RR_emitterAlloc(void) {
    Emitter *p = g_emitter_free;

    if (p != NULL) {
        g_emitter_free = p->next;
        g_emitter_used++;
        return p;
    }
    return NULL;
}

void RR_emitterFree(Emitter *p) {
    Emitter *old = g_emitter_free;
    s32 n = g_emitter_used;

    g_emitter_free = p;
    p->unk0 = -1;
    p->count = -1;
    p->next = old;
    g_emitter_used = n - 1;
}

void RR_particlePoolInit(void) {
    s32 i;

    for (i = 0; i < 35; i++) {
        g_particle_pool[i].kind = 0;
        if (i != 34) {
            g_particle_pool[i].next = &g_particle_pool[i + 1];
        } else {
            g_particle_pool[34].next = NULL;
        }
    }
    g_particle_free = g_particle_pool;
    g_particle_used = 0;
}

Particle *RR_particleAlloc(void) {
    Particle *p = g_particle_free;

    if (p != NULL) {
        g_particle_free = p->next;
        g_particle_used++;
    }
    return p;
}

void RR_particleFree(Particle *p) {
    Particle *old = g_particle_free;
    s32 n = g_particle_used;

    g_particle_free = p;
    p->kind = 0;
    p->next = old;
    g_particle_used = n - 1;
}
