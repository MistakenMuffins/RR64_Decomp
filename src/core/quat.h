#ifndef QUAT_H
#define QUAT_H

// Quaternions: x, y, z is the vector part, w the scalar (quat.c).
#include "common.h"

f32 RR_quatNormalize(Vec4f *q, Vec4f *out);                 // returns the old length
void RR_quatAdd(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatMul(Vec4f *a, Vec4f *b, Vec4f *out);
void RR_quatRotate(Vec4f *q, Vec3f *v, Vec3f *out);         // turns v by q
void RR_quatSlerp(f32 t, Vec4f *a, Vec4f *b, Vec4f *out);   // from a (t = 0) to b (t = 1)
void RR_quatSlerpPacked(f32 t, Vec4c *a, Vec4c *b, Vec4f *out);

// From and to other forms.
void RR_quatFromAxisAngle(Vec3f *axis, f32 angle, Vec4f *q);
void RR_quatFromDir2(f32 x, f32 y, Vec4f *q);   // turns +x towards (x, y)
void RR_quatToMatrix(Vec4f *q, Vec3f *pos, f32 m[4][4]);
void RR_quatToAxes(Vec4f *q, Vec3f *x, Vec3f *y, Vec3f *z);
void RR_axesToEuler(Vec3f *x, Vec3f *y, Vec3f *z, Vec3f *out);
void RR_eulerToQuat(Vec3f *euler, Vec4f *q);

#endif
