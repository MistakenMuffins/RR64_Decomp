// Per-frame ground update for grid objects (0x80014DE4 - 0x80015034).
#include "obj.h"
#include "include_asm.h"

// Not matched yet: 19 instructions off; see nonmatching/code_159E4.c.
INCLUDE_ASM("asm/nonmatchings/code_159E4", RR_objUpdateGround);

// Same as RR_objUpdateGround; with reset set, forgets the cached triangles first.
void RR_objUpdateGroundReset(Obj *o, u16 reset) {
    if (reset) {
        o->tri[0] = NULL;
        o->prev_tri[0] = NULL;
    }
    RR_objUpdateGround(o);
}
