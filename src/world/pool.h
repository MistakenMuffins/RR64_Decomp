#ifndef POOL_H
#define POOL_H

// The pools of bikes, riders, props, vehicles, obstacles and particles (pool.c). An Alloc takes one
// off the free list, a Free puts it back.
#include "common.h"
#include "physics/bike.h"
#include "world/particle.h"
#include "world/road.h"

extern s32 g_particle_used;

void RR_poolsAlloc(void);
void RR_bikePoolInit(void);
Bike *RR_bikeAlloc(void);
void RR_riderPoolInit(void);
Rider *RR_riderAlloc(void);
void RR_propPoolInit(void);
Prop *RR_propAlloc(void);
void RR_propFree(Prop *p);
void RR_trafficPoolInit(void);
Traffic *RR_trafficAlloc(void);
void RR_trafficFree(Traffic *p);
void RR_obstaclePoolInit(void);
Obstacle *RR_obstacleAlloc(void);
void RR_obstacleFree(Obstacle *p);
void RR_emitterPoolInit(void);
Emitter *RR_emitterAlloc(void);
void RR_emitterFree(Emitter *p);
void RR_particlePoolInit(void);
Particle *RR_particleAlloc(void);
void RR_particleFree(Particle *p);

#endif
