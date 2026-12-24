// Object pools (0x80046030 - 0x80046724): seven free lists, each with an init (link every
// entry to the next), an alloc (pop the head) and a free (push back). Four are heap-allocated
// by RR_poolsAlloc with sizes from RR_memLayoutInit (core/mem_layout.c), three are static arrays.
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "menu/menu.h"
#include "world/link.h"
#include "world/pool.h"

static s32 s_emitter_used = 0;
s32 g_particle_used = 0;
static s32 s_obstacle_used = 0;
static Bike *s_bike_free = NULL; // the free lists
static Rider *s_rider_free = NULL;
static Prop *s_prop_free = NULL;
static Traffic *s_traffic_free = NULL;
static s32 s_bike_used = 0; // entries in use
static s32 s_rider_used = 0;
static s32 s_prop_used = 0;
static s32 s_traffic_used = 0;
static Emitter s_emitter_pool[EMITTER_POOL_SIZE];
static Emitter *s_emitter_free;
static Obstacle s_obstacle_pool[OBSTACLE_POOL_SIZE];
static Prop *s_prop_pool;
static Particle s_particle_pool[PARTICLE_POOL_SIZE];
static Obstacle *s_obstacle_free;
static Bike *s_bike_pool;
static Traffic *s_traffic_pool;
static Particle *s_particle_free;
static Rider *s_rider_pool;

// Allocates the four big pools, once at start-up.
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

// For each pool: Init puts all of it on the free list, Alloc takes one off (NULL: none left), Free puts one back.
//
// Bikes, one per racer.
void RR_bikePoolInit(void) {
    s32 i;
    s32 count = g_bike_pool_size;

    for (i = 0; i < count; i++) {
        s_bike_pool[i].state = 0;
        if (i != count - 1) {
            s_bike_pool[i].next = &s_bike_pool[i + 1];
        } else {
            s_bike_pool[i].next = NULL;
        }
    }
    s_bike_used = 0;
    s_bike_free = s_bike_pool;
}

Bike *RR_bikeAlloc(void) {
    Bike *bike = s_bike_free;

    if (bike != NULL) {
        s_bike_free = bike->next;
        s_bike_used++;
    }
    return bike;
}

// Nothing calls it, nor RR_riderFree.
void RR_bikeFree(Bike *bike) {
    Bike *old = s_bike_free;
    s32 used = s_bike_used;

    s_bike_free = bike;
    bike->state = 0;
    bike->next = old;
    s_bike_used = used - 1;
}

// Riders, one per racer.
void RR_riderPoolInit(void) {
    s32 i;
    s32 count = g_bike_pool_size;

    for (i = 0; i < count; i++) {
        s_rider_pool[i].state = 0;
        if (i != count - 1) {
            s_rider_pool[i].next = &s_rider_pool[i + 1];
        } else {
            s_rider_pool[i].next = NULL;
        }
    }
    s_rider_used = 0;
    s_rider_free = s_rider_pool;
}

Rider *RR_riderAlloc(void) {
    Rider *rider = s_rider_free;

    if (rider != NULL) {
        s_rider_free = rider->next;
        s_rider_used++;
    }
    return rider;
}

void RR_riderFree(Rider *rider) {
    Rider *old = s_rider_free;
    s32 used = s_rider_used;

    s_rider_free = rider;
    rider->state = 0;
    rider->next = old;
    s_rider_used = used - 1;
}

// Props: things with a body that racers can hit, like pedestrians.
void RR_propPoolInit(void) {
    s32 i;
    s32 count = g_prop_pool_size;

    for (i = 0; i < count; i++) {
        s_prop_pool[i].state = 0;
        s_prop_pool[i].number = -1;
        if (i != count - 1) {
            s_prop_pool[i].next = &s_prop_pool[i + 1];
        } else {
            s_prop_pool[i].next = NULL;
        }
    }
    s_prop_used = 0;
    s_prop_free = s_prop_pool;
}

Prop *RR_propAlloc(void) {
    Prop *prop = s_prop_free;

    if (prop != NULL) {
        s_prop_free = prop->next;
        s_prop_used++;
    }
    return prop;
}

void RR_propFree(Prop *prop) {
    Prop *old = s_prop_free;
    s32 used = s_prop_used;

    s_prop_free = prop;
    prop->state = 0;
    prop->next = old;
    s_prop_used = used - 1;
}

// Vehicles.
void RR_trafficPoolInit(void) {
    s32 i;
    s32 count = g_traffic_pool_size;

    for (i = 0; i < count; i++) {
        s_traffic_pool[i].drive_mode = 0;
        s_traffic_pool[i].is_driving = 0;
        s_traffic_pool[i].number = -1;
        if (i != count - 1) {
            s_traffic_pool[i].next = &s_traffic_pool[i + 1];
        } else {
            s_traffic_pool[i].next = NULL;
        }
    }
    s_traffic_used = 0;
    s_traffic_free = s_traffic_pool;
}

Traffic *RR_trafficAlloc(void) {
    Traffic *car = s_traffic_free;

    if (car != NULL) {
        Traffic *next = car->next;
        s32 used = s_traffic_used;

        car->next = NULL;
        s_traffic_free = next;
        s_traffic_used = used + 1;
    }
    return car;
}

void RR_trafficFree(Traffic *car) {
    Traffic *old = s_traffic_free;
    s32 used = s_traffic_used;
    s_traffic_free = car;
    car->drive_mode = 0;
    car->index = -1;
    car->next = old;
    s_traffic_used = used - 1;
}

// Obstacles, used by ai/route.c.
void RR_obstaclePoolInit(void) {
    s32 i;

    for (i = 0; i < OBSTACLE_POOL_SIZE; i++) {
        s_obstacle_pool[i].dist = -1.0f;
        if (i != OBSTACLE_POOL_SIZE - 1) {
            s_obstacle_pool[i].next = &s_obstacle_pool[i + 1];
        } else {
            s_obstacle_pool[OBSTACLE_POOL_SIZE - 1].next = NULL;
        }
    }
    s_obstacle_free = s_obstacle_pool;
    s_obstacle_used = 0;
}

Obstacle *RR_obstacleAlloc(void) {
    Obstacle *obstacle = s_obstacle_free;

    if (obstacle != NULL) {
        s_obstacle_free = obstacle->next;
        s_obstacle_used++;
    }
    return obstacle;
}

void RR_obstacleFree(Obstacle *obstacle) {
    Obstacle *old = s_obstacle_free;
    s32 used = s_obstacle_used;

    s_obstacle_free = obstacle;
    obstacle->next = old;
    s_obstacle_used = used - 1;
}

// Emitters of particles.
void RR_emitterPoolInit(void) {
    s32 i;

    for (i = 0; i < EMITTER_POOL_SIZE; i++) {
        s_emitter_pool[i].unused_kind = -1;
        s_emitter_pool[i].count = -1;
        if (i != EMITTER_POOL_SIZE - 1) {
            s_emitter_pool[i].next = &s_emitter_pool[i + 1];
        } else {
            s_emitter_pool[EMITTER_POOL_SIZE - 1].next = NULL;
        }
    }
    s_emitter_free = s_emitter_pool;
    s_emitter_used = 0;
}

Emitter *RR_emitterAlloc(void) {
    Emitter *emitter = s_emitter_free;

    if (emitter != NULL) {
        s_emitter_free = emitter->next;
        s_emitter_used++;
        return emitter;
    }
    return NULL;
}

void RR_emitterFree(Emitter *emitter) {
    Emitter *old = s_emitter_free;
    s32 used = s_emitter_used;

    s_emitter_free = emitter;
    emitter->unused_kind = -1;
    emitter->count = -1;
    emitter->next = old;
    s_emitter_used = used - 1;
}

// Particles.
void RR_particlePoolInit(void) {
    s32 i;

    for (i = 0; i < PARTICLE_POOL_SIZE; i++) {
        s_particle_pool[i].kind = PARTICLE_HIDDEN;
        if (i != PARTICLE_POOL_SIZE - 1) {
            s_particle_pool[i].next = &s_particle_pool[i + 1];
        } else {
            s_particle_pool[PARTICLE_POOL_SIZE - 1].next = NULL;
        }
    }
    s_particle_free = s_particle_pool;
    g_particle_used = 0;
}

Particle *RR_particleAlloc(void) {
    Particle *particle = s_particle_free;

    if (particle != NULL) {
        s_particle_free = particle->next;
        g_particle_used++;
    }
    return particle;
}

void RR_particleFree(Particle *particle) {
    Particle *old = s_particle_free;
    s32 used = g_particle_used;

    s_particle_free = particle;
    particle->kind = PARTICLE_HIDDEN;
    particle->next = old;
    g_particle_used = used - 1;
}
