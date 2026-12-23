// RR_riderExtrasDraw (model_draw.c): 7 off, 132/133 instructions.
// Draws the two extra models of each rider that is near (they look like the shadows of the rider and
// the bike). Farther away only for riders with unk4D4 set.
// The second distance is the one left: the ROM reads it at D_8009DC58 + 0x10, through the address of
// D_8009DC58, though that is a Vec4f and + 0x10 is the next variable, D_8009DC68. With D_8009DC68.x
// one instruction is missing. As one array (Vec4f D_8009DC58[2], here [1].x) this function matches, but
// RR_instUpdateLod (inst.c) then keeps the array's address in a saved register: 10 off, and none of 20
// ways to write its two calls helps. That one needs two variables.
#define SURFACE_NONE 13     // Obj.surface: nothing to cast a shadow on

extern u16 D_800B1A18;
extern u16 D_800B1A1A;
extern u16 D_800B1A28;
extern u16 D_800B1A2E;
extern Node *D_800DAC50[];
extern Node *D_800DAC88[];

void RR_riderExtrasDraw(void) {
    Inst *inst = D_800A1450;
    s32 i;

    RR_envColorWhite();
    for (; inst != NULL; inst = inst->next) {
        if (inst->model->flags & 1) {
            continue;
        }
        if (inst->lod_dist[D_8009DBA8] < D_8009DC58.z) {
            i = inst->unk40;
            D_800B1A28 = 1;
            if (inst->owner.rider->obj[2].surface != SURFACE_NONE) {
                RR_modelDraw(D_800DAC50[i], 0x1000000);
            }
            D_800B1A28 = 0;
            D_800B1A2E = 1;
            if (inst->owner.rider->unk7F8) {
                if (inst->owner.rider->obj[2].surface != SURFACE_NONE) {
                    RR_modelDraw(D_800DAC88[i], 0x1000000);
                }
            } else if (inst->owner.rider->bike->wheel[0].surface != SURFACE_NONE &&
                       inst->owner.rider->bike->body.flags == 2) {
                RR_modelDraw(D_800DAC88[i], 0x1000000);
            }
            D_800B1A2E = 0;
        } else if (inst->lod_dist[D_8009DBA8] < D_8009DC68.x && inst->owner.rider->unk4D4 > 0.0f) {
            i = inst->unk40;
            D_800B1A18 = 1;
            if (inst->owner.rider->obj[2].surface != SURFACE_NONE) {
                RR_modelDraw(D_800DAC50[i], 0x1000000);
            }
            D_800B1A18 = 0;
            D_800B1A1A = 1;
            if (inst->owner.rider->unk7F8) {
                if (inst->owner.rider->obj[2].surface != SURFACE_NONE) {
                    RR_modelDraw(D_800DAC88[i], 0x1000000);
                }
            } else if (inst->owner.rider->bike->wheel[0].surface != SURFACE_NONE) {
                RR_modelDraw(D_800DAC88[i], 0x1000000);
            }
            D_800B1A1A = 0;
        }
    }
}
