// Object pools (0x80046030 - 0x80046724): seven free lists, each with an init (link every
// entry to the next), an alloc (pop the head) and a free (push back). Four are heap-allocated
// by RR_poolsAlloc with sizes from RR_memLayoutInit (core/mem_layout.c), three are static arrays.
// None of the frees checks whether the entry is free already.
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/mem_layout.h"
#include "menu/menu.h"
#include "world/link.h"
#include "world/pool.h"

// Entries in use.
static s32 s_emitter_used = 0;      // UNUSED: only counted, nothing asks for it
s32 g_particle_used = 0;            // RR_emitterInit looks whether enough are left
static s32 s_obstacle_used = 0;     // UNUSED: only counted, nothing asks for it
static Bike *s_bike_free = NULL; // the free lists
static Rider *s_rider_free = NULL;
static Prop *s_prop_free = NULL;
static Traffic *s_traffic_free = NULL;
static s32 s_bike_used = 0;         // UNUSED: only counted, nothing asks for it
static s32 s_rider_used = 0;        // UNUSED: the same
static s32 s_prop_used = 0;         // UNUSED: the same
static s32 s_traffic_used = 0;      // UNUSED: the same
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

// Allocates the four big pools (bikes, riders, props, vehicles), once at start-up, and fills them with zeros. There are
// as many riders as bikes. The menus use the first bikes and riders directly, through g_bikes and g_riders.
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

// Puts all bikes on the free list: links each to the next and marks it free (state 0). Called whenever a new state
// empties the pools.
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

// Takes the first bike off the free list and returns it, for a racer at the start of a race (NULL: none left).
Bike *RR_bikeAlloc(void) {
    Bike *bike = s_bike_free;

    if (bike != NULL) {
        s_bike_free = bike->next;
        s_bike_used++;
    }
    return bike;
}

// Marks a bike free and puts it at the head of the free list.
// UNUSED: nothing calls it; RR_bikePoolInit takes all bikes back at once.
void RR_bikeFree(Bike *bike) {
    Bike *old = s_bike_free;
    s32 used = s_bike_used;

    s_bike_free = bike;
    bike->state = 0;
    bike->next = old;
    s_bike_used = used - 1;
}

// Puts all riders on the free list: links each to the next and marks it free (state 0). Called whenever a new state
// empties the pools.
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

// Takes the first rider off the free list and returns it, for a racer at the start of a race (NULL: none left).
Rider *RR_riderAlloc(void) {
    Rider *rider = s_rider_free;

    if (rider != NULL) {
        s_rider_free = rider->next;
        s_rider_used++;
    }
    return rider;
}

// Marks a rider free and puts it at the head of the free list.
// UNUSED: nothing calls it; RR_riderPoolInit takes all riders back at once.
void RR_riderFree(Rider *rider) {
    Rider *old = s_rider_free;
    s32 used = s_rider_used;

    s_rider_free = rider;
    rider->state = 0;
    rider->next = old;
    s_rider_used = used - 1;
}

// Puts all props (the pedestrians) on the free list: links each to the next and marks it free (state 0, number -1).
// Called whenever a new state empties the pools.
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

// Takes the first prop off the free list and returns it, for a new pedestrian (NULL: none left).
Prop *RR_propAlloc(void) {
    Prop *prop = s_prop_free;

    if (prop != NULL) {
        s_prop_free = prop->next;
        s_prop_used++;
    }
    return prop;
}

// Marks a prop free and puts it at the head of the free list. Called for one that can't be hit any more, once it is out
// of sight.
void RR_propFree(Prop *prop) {
    Prop *old = s_prop_free;
    s32 used = s_prop_used;

    s_prop_free = prop;
    prop->state = 0;
    prop->next = old;
    s_prop_used = used - 1;
}

// Puts all vehicles on the free list: links each to the next and marks it free (not driving, number -1). Called
// whenever a new state empties the pools.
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

// Takes the first vehicle off the free list and returns it, unlinked (NULL: none left).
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

// Marks a vehicle free and puts it at the head of the free list. Called for one that has stopped driving, once it is
// out of sight.
void RR_trafficFree(Traffic *car) {
    Traffic *old = s_traffic_free;
    s32 used = s_traffic_used;
    s_traffic_free = car;
    car->drive_mode = 0;
    car->index = -1;
    car->next = old;
    s_traffic_used = used - 1;
}

// Puts all obstacles on the free list and links each to the next; dist -1 marks them as not placed. Obstacles are the
// roadside objects along the path that computer riders steer around (ai/route.c); called when their list is made for a
// new path.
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

// Takes the first obstacle off the free list and returns it (NULL: none left).
Obstacle *RR_obstacleAlloc(void) {
    Obstacle *obstacle = s_obstacle_free;

    if (obstacle != NULL) {
        s_obstacle_free = obstacle->next;
        s_obstacle_used++;
    }
    return obstacle;
}

// Puts an obstacle at the head of the free list.
void RR_obstacleFree(Obstacle *obstacle) {
    Obstacle *old = s_obstacle_free;
    s32 used = s_obstacle_used;

    s_obstacle_free = obstacle;
    obstacle->next = old;
    s_obstacle_used = used - 1;
}

// Puts all particle emitters on the free list: links each to the next, count -1. Called when everything on the track is
// taken away (RR_instsFreeAll).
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

// Takes the first emitter off the free list and returns it (NULL: none left). RR_emitterNew also gives it particles.
Emitter *RR_emitterAlloc(void) {
    Emitter *emitter = s_emitter_free;

    if (emitter != NULL) {
        s_emitter_free = emitter->next;
        s_emitter_used++;
        return emitter;
    }
    return NULL;
}

// Puts an emitter at the head of the free list, count -1. Its particles must have been freed before (RR_emitterClear),
// and it must be out of the list g_emitters.
void RR_emitterFree(Emitter *emitter) {
    Emitter *old = s_emitter_free;
    s32 used = s_emitter_used;

    s_emitter_free = emitter;
    emitter->unused_kind = -1;
    emitter->count = -1;
    emitter->next = old;
    s_emitter_used = used - 1;
}

// Puts all particles on the free list, hidden, and links each to the next. Called with RR_emitterPoolInit.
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

// Takes the first particle off the free list and returns it (NULL: none left).
Particle *RR_particleAlloc(void) {
    Particle *particle = s_particle_free;

    if (particle != NULL) {
        s_particle_free = particle->next;
        g_particle_used++;
    }
    return particle;
}

// Hides a particle and puts it at the head of the free list.
void RR_particleFree(Particle *particle) {
    Particle *old = s_particle_free;
    s32 used = g_particle_used;

    s_particle_free = particle;
    particle->kind = PARTICLE_HIDDEN;
    particle->next = old;
    g_particle_used = used - 1;
}
