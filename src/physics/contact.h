#ifndef CONTACT_H
#define CONTACT_H

// The forces between the ground and what stands on it (contact.c).
#include "common.h"
#include "physics/bike.h"

void RR_bikeForces(Bike *bike);
f32 RR_groundSpringForce(f32 depth, Vec3f *normal, f32 mass);

#endif
