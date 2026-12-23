// Per-frame ground update for grid objects (0x80014DE4 - 0x80015034).
#include "obj.h"
#include "include_asm.h"

// Not matched yet: 19 instructions off; see nonmatching/code_159E4.c.
INCLUDE_ASM("asm/nonmatchings/code_159E4", obj_update_ground);

// Same as obj_update_ground; with reset set, forgets the cached triangles first.
void obj_update_ground_reset(Obj *o, u16 reset) {
    if (reset) {
        o->tri[0] = NULL;
        o->prev_tri[0] = NULL;
    }
    obj_update_ground(o);
}
