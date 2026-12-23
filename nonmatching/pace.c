// Attempts for pace.c's unmatched functions (types and globals: see src/pace.c).

// func_80055660 (0x5E0, constants D_80005050 - D_80005084): 7 off, same length. What is left:
// - The zeros at the top. The ROM copies 0.0f through $f0 as well ($f6, $f0, $f26 = dist, $f28 = slow), so a
//   third variable that ends up in $f0 is set in the chain. As the third: acc or sq 7 off, rate 9.
//   Not tried: lean, speed, max, x, load, want, radius.
// - `if (i == 0 && s->unk24 < t) continue;`: the ROM fills the bnez's delay slot with the load of s->unk24;
//   this takes the addiu at the branch target instead, one instruction more. Same code from t > s->unk24,
//   nested ifs and !(i != 0 || ...). Not tried: s->unk24 in a local of its own that is also the third variable
//   above, a goto to the loop's end.
// Also tried: fabsf(sq * have) in one 12 off, want through sq first 18 or more, slow through x no change.
// r: segment and t are where it is on the path.
void func_80055660(Racer *r, s32 seg, f32 t, u16 *held, f32 *throttle) {
    Vec2f at;
    f32 lo;
    f32 hi;
    Rider *rd = r->rider;
    RacerF0 *f = r->unkF0;
    RacerF8 *g = r->unkF8;
    Racer104 *q = r->unk104;
    f32 far;
    f32 grip = rd->unk9C * 0.95f + 0.05f;
    f32 dist;
    f32 slow;
    f32 radius;
    f32 acc;
    f32 want;
    f32 have;
    f32 load;
    f32 lean;
    f32 rate;
    f32 max;
    f32 sq;
    f32 x;
    f32 speed;
    PathSeg *s;
    s32 i;

    if (f->unk0 >= 0.0f) {
        *throttle = rd->params.unk0;
        return;
    }
    slow = dist = acc = 0.0f;
    if (!f->unk24) {
        load = rd->point[1].unk1C >= rd->point[0].unk1C ? rd->point[0].unk1C : rd->point[1].unk1C;
        x = (rd->body.speed - 15.64605f) / (grip * D_8009F260.unk0[0] * load * g->unk18);
        far = x * (rd->body.speed + 15.64605f) * 0.5f;
        at.x = rd->body.pos.x;
        at.y = rd->body.pos.y;
        for (i = -1; i < 6; i++) {
            if (D_800D7620.unk0 != 0 && seg + i == D_800A21C4 - 1) {
                if (i <= 0) {
                    f->unk24 = 1;
                }
                break;
            }
            if (i > 0) {
                s = &D_800A21C8[seg + i];
            } else {
                s = &D_800A21C8[seg];
            }
            if (i < 0) {
                radius = fabsf(RR_bezier2Radius(&s->a, &s->b, &s->c, t));
            } else {
                if (i == 0 && s->unk24 < t) {
                    continue;
                }
                radius = fabsf(s->unk28);
                dist += RR_vec2Distance(&s->mid, &at);
                RR_vec2Copy(&s->mid, &at);
            }
            if (far < dist) {
                break;
            }
            if (q->unk10 < radius || radius <= 0.01f) {
                continue;
            }
            have = grip * D_8009F260.unk0[0] * s->unk40;
            want = rd->body.speed * rd->body.speed / radius;
            hi = (rd->unkA4 * rd->unk4C0 + rd->unk4BC) / (rd->unk4C0 - rd->unkA4 * rd->unk4BC);
            if (rd->unk4C0 * hi - rd->unk4BC < 0.0f) {
                hi = RR_signI(rd->unk4BC) * 1.4835298f;
            }
            lo = rd->unk4BC - rd->unkA4 * rd->unk4C0;
            lo /= rd->unk4C0 + rd->unkA4 * rd->unk4BC;
            if (rd->unk4C0 * lo - rd->unk4BC > 0.0f) {
                lo = RR_signI(rd->unk4BC) * 1.4835298f;
            }
            if (hi < lo) {
                RR_swapF(&lo, &hi);
            }
            if (s->unk28 > 0.0f) {
                sq = lo;
            } else {
                sq = hi;
            }
            sq *= have;
            sq = fabsf(sq);
            acc = want - sq;
            if (acc > 0.0f) {
                slow = sqrtf(radius * acc);
                x = slow / (have * rd->point[0].unk1C * g->unk18);
                if (dist < x * (2.0f * rd->body.speed - slow) * 0.5f) {
                    break;
                }
                slow = 0.0f;
            }
        }
    }
    rate = func_80055C40(r);
    speed = func_80055EC4(r);
    max = func_80055D60(r);
    lean = RR_clampF(rd->unk4A4, 0.3926991f, 2.8274333f);
    if (rd->body.speed <= speed && rd->body.speed <= max && slow <= 0.0f
        && g->unk20 * rd->point[1].unk10 > rd->unk4B0 && q->unk9C <= 0.0f
        && q->unk98 <= rd->unk4A8 + lean && rd->unk4A8 - lean <= q->unk98) {
        *throttle = rd->params.unk0 * (r->unk100->unk20 * 0.25f + 0.75f) * rate;
    } else {
        *throttle = RR_clampF(rd->unk490 - 5000.0f, 1000.0f, rd->params.unk0);
    }
    if (rd->body.speed * 0.03f < slow && rd->point[0].unk20 != 3 && g->unk1C * rd->point[0].unk10 > rd->unk4B0) {
        *held |= 0x10;
    }
}
