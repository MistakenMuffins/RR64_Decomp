#ifndef CONTACT_H
#define CONTACT_H

// The forces between the ground and what stands on it (contact.c).
#include "common.h"
#include "physics/bike.h"

void RR_bikeForces(Bike *bk);
f32 RR_groundSpringForce(f32 x, Vec3f *v, f32 mass);

#endif
