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

extern Bike *s_bike_pool;
extern Rider *s_rider_pool;
extern Prop *s_prop_pool;
extern Traffic *s_traffic_pool;
extern Bike *g_bikes;
extern Rider *g_riders;

extern Bike *s_bike_free;       // the free lists
extern Rider *s_rider_free;
extern Prop *s_prop_free;
extern Traffic *s_traffic_free;
extern Obstacle *s_obstacle_free;
extern Emitter *s_emitter_free;
extern Particle *s_particle_free;

extern s32 s_bike_used;          // entries in use
extern s32 s_rider_used;
extern s32 s_prop_used;
extern s32 s_traffic_used;
extern s32 s_obstacle_used;
extern s32 s_emitter_used;
extern s32 g_particle_used;

extern Obstacle s_obstacle_pool[192];
extern Emitter s_emitter_pool[10];
extern Particle s_particle_pool[35];

void RR_poolsAlloc(void) {
    s_bike_pool = RR_heapAlloc(HEAP_GENERAL, g_bike_pool_size * sizeof(Bike));
    _bzero(s_bike_pool, g_bike_pool_size * sizeof(Bike));
    s_rider_pool = RR_heapAlloc(HEAP_GENERAL, g_bike_pool_size * sizeof(Rider));
    _bzero(s_rider_pool, g_bike_pool_size * sizeof(Rider));
    s_prop_pool = RR_heapAlloc(HEAP_GENERAL, g_prop_pool_size * sizeof(Prop));
    _bzero(s_prop_pool, g_prop_pool_size * sizeof(Prop));
    s_traffic_pool = RR_heapAlloc(HEAP_GENERAL, g_traffic_pool_size * sizeof(Traffic));
    _bzero(s_traffic_pool, g_traffic_pool_size * sizeof(Traffic));
    g_bikes = s_bike_pool;
    g_riders = s_rider_pool;
}

void RR_bikePoolInit(void) {
    s32 i;
    s32 n = g_bike_pool_size;

    for (i = 0; i < n; i++) {
        s_bike_pool[i].state = 0;
        if (i != n - 1) {
            s_bike_pool[i].next = &s_bike_pool[i + 1];
        } else {
            s_bike_pool[i].next = NULL;
        }
    }
    s_bike_used = 0;
    s_bike_free = s_bike_pool;
}

Bike *RR_bikeAlloc(void) {
    Bike *p = s_bike_free;

    if (p != NULL) {
        s_bike_free = p->next;
        s_bike_used++;
    }
    return p;
}

void RR_bikeFree(Bike *p) {
    Bike *old = s_bike_free;
    s32 n = s_bike_used;

    s_bike_free = p;
    p->state = 0;
    p->next = old;
    s_bike_used = n - 1;
}

void RR_riderPoolInit(void) {
    s32 i;
    s32 n = g_bike_pool_size;

    for (i = 0; i < n; i++) {
        s_rider_pool[i].state = 0;
        if (i != n - 1) {
            s_rider_pool[i].next = &s_rider_pool[i + 1];
        } else {
            s_rider_pool[i].next = NULL;
        }
    }
    s_rider_used = 0;
    s_rider_free = s_rider_pool;
}

Rider *RR_riderAlloc(void) {
    Rider *p = s_rider_free;

    if (p != NULL) {
        s_rider_free = p->next;
        s_rider_used++;
    }
    return p;
}

void RR_riderFree(Rider *p) {
    Rider *old = s_rider_free;
    s32 n = s_rider_used;

    s_rider_free = p;
    p->state = 0;
    p->next = old;
    s_rider_used = n - 1;
}

void RR_propPoolInit(void) {
    s32 i;
    s32 n = g_prop_pool_size;

    for (i = 0; i < n; i++) {
        s_prop_pool[i].state = 0;
        s_prop_pool[i].number = -1;
        if (i != n - 1) {
            s_prop_pool[i].next = &s_prop_pool[i + 1];
        } else {
            s_prop_pool[i].next = NULL;
        }
    }
    s_prop_used = 0;
    s_prop_free = s_prop_pool;
}

Prop *RR_propAlloc(void) {
    Prop *p = s_prop_free;

    if (p != NULL) {
        s_prop_free = p->next;
        s_prop_used++;
    }
    return p;
}

void RR_propFree(Prop *p) {
    Prop *old = s_prop_free;
    s32 n = s_prop_used;

    s_prop_free = p;
    p->state = 0;
    p->next = old;
    s_prop_used = n - 1;
}

void RR_trafficPoolInit(void) {
    s32 i;
    s32 n = g_traffic_pool_size;

    for (i = 0; i < n; i++) {
        s_traffic_pool[i].drive_mode = 0;
        s_traffic_pool[i].is_driving = 0;
        s_traffic_pool[i].number = -1;
        if (i != n - 1) {
            s_traffic_pool[i].next = &s_traffic_pool[i + 1];
        } else {
            s_traffic_pool[i].next = NULL;
        }
    }
    s_traffic_used = 0;
    s_traffic_free = s_traffic_pool;
}

Traffic *RR_trafficAlloc(void) {
    Traffic *p = s_traffic_free;

    if (p != NULL) {
        Traffic *next = p->next;
        s32 n = s_traffic_used;

        p->next = NULL;
        s_traffic_free = next;
        s_traffic_used = n + 1;
    }
    return p;
}

void RR_trafficFree(Traffic *p) {
    Traffic *old = s_traffic_free;
    s32 n = s_traffic_used;
    s_traffic_free = p;
    p->drive_mode = 0;
    p->index = -1;
    p->next = old;
    s_traffic_used = n - 1;
}

void RR_obstaclePoolInit(void) {
    s32 i;

    for (i = 0; i < 192; i++) {
        s_obstacle_pool[i].dist = -1.0f;
        if (i != 191) {
            s_obstacle_pool[i].next = &s_obstacle_pool[i + 1];
        } else {
            s_obstacle_pool[191].next = NULL;
        }
    }
    s_obstacle_free = s_obstacle_pool;
    s_obstacle_used = 0;
}

Obstacle *RR_obstacleAlloc(void) {
    Obstacle *p = s_obstacle_free;

    if (p != NULL) {
        s_obstacle_free = p->next;
        s_obstacle_used++;
    }
    return p;
}

void RR_obstacleFree(Obstacle *p) {
    Obstacle *old = s_obstacle_free;
    s32 n = s_obstacle_used;

    s_obstacle_free = p;
    p->next = old;
    s_obstacle_used = n - 1;
}

void RR_emitterPoolInit(void) {
    s32 i;

    for (i = 0; i < 10; i++) {
        s_emitter_pool[i].unk0 = -1;
        s_emitter_pool[i].count = -1;
        if (i != 9) {
            s_emitter_pool[i].next = &s_emitter_pool[i + 1];
        } else {
            s_emitter_pool[9].next = NULL;
        }
    }
    s_emitter_free = s_emitter_pool;
    s_emitter_used = 0;
}

Emitter *RR_emitterAlloc(void) {
    Emitter *p = s_emitter_free;

    if (p != NULL) {
        s_emitter_free = p->next;
        s_emitter_used++;
        return p;
    }
    return NULL;
}

void RR_emitterFree(Emitter *p) {
    Emitter *old = s_emitter_free;
    s32 n = s_emitter_used;

    s_emitter_free = p;
    p->unk0 = -1;
    p->count = -1;
    p->next = old;
    s_emitter_used = n - 1;
}

void RR_particlePoolInit(void) {
    s32 i;

    for (i = 0; i < 35; i++) {
        s_particle_pool[i].kind = PARTICLE_HIDDEN;
        if (i != 34) {
            s_particle_pool[i].next = &s_particle_pool[i + 1];
        } else {
            s_particle_pool[34].next = NULL;
        }
    }
    s_particle_free = s_particle_pool;
    g_particle_used = 0;
}

Particle *RR_particleAlloc(void) {
    Particle *p = s_particle_free;

    if (p != NULL) {
        s_particle_free = p->next;
        g_particle_used++;
    }
    return p;
}

void RR_particleFree(Particle *p) {
    Particle *old = s_particle_free;
    s32 n = g_particle_used;

    s_particle_free = p;
    p->kind = PARTICLE_HIDDEN;
    p->next = old;
    g_particle_used = n - 1;
}
