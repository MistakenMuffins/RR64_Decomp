// Part of an original source file with 2D vector helpers (func_80012870 ..).
// Only the functions matched so far are here; the rest are still assembly.

float sqrtf(float);

// Scale a 2D vector to length 1 in place. Returns its old length.
float func_80012890(float *v) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1]);

    if (len != 0.0f) {
        float inv = 1.0f / len;
        v[0] *= inv;
        v[1] *= inv;
    }
    return len;
}
