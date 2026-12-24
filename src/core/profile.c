// CPU time counter, debug bars for the heaps and the world grid, and the speedometer (0x80012110 - 0x80012870).
#include "common.h"
#include "bike.h"
#include "gfx.h"
#include "heap.h"
#include "model.h"
#include "obj.h"
#include "racer.h"
#include "text.h"

u32 osGetCount(void);
s32 sprintf(char *buf, const char *fmt, ...);
void RR_eulerToQuat(Vec3f *e, Vec4f *q);

extern u16 s_profile_started;      // set once the first lap has started
extern u32 s_profile_end;      // count at the end of the last lap
extern u32 s_profile_start;      // count at its start
extern Racer g_racers[];
extern Node *g_speedometer_dial;
extern Node *g_speedometer_needle;
extern s32 g_screen_width;
extern s32 g_screen_height;

// CPU ticks since the previous call.
u32 RR_profileLap(void) {
    u32 now;
    u32 last;
    u32 ticks;

    if (!s_profile_started) {
        s_profile_started = 1;
        return s_profile_start = osGetCount();
    }
    now = osGetCount();
    last = s_profile_start;
    s_profile_end = now;
    ticks = now - last;
    if (last >= now) {
        ticks = ~last + now;
    }
    s_profile_start = now;
    return ticks;
}

// A bar showing the heap's free blocks, in alternating colours.
void RR_heapBarDraw(s32 heap) {
    s32 n = 0;
    Gfx *gfx = g_gfx_head;
    s32 y = heap * 6 + 150;
    s32 y2 = heap * 6 + 154;
    f32 scale = 250.0f / (u32)g_heap_size[heap];
    HeapBlock *b;
    u32 start;
    u32 end;

    gDPPipeSync(gfx++);
    gCmd(gfx++, 0xE3000A01, 0x00300000);
    gCmd(gfx++, 0xE200001C, 0x0F0A4000);
    gDPPipeSync(gfx++);
    b = g_heap_base[heap];
    if (b != NULL) {
        for (;;) {
            start = (u8 *)b - (u8 *)g_heap_base[heap];
            end = start + b->size;
            if (!b->used) {
                gDPPipeSync(gfx++);
                if (n++ & 1) {
                    gCmd(gfx++, 0xF7000000, 0x001B001B);
                } else {
                    gCmd(gfx++, 0xF7000000, 0x00350035);
                }
                gDPFillRectangle(gfx++, start * scale + 30.0f, y, end * scale + 30.0f, y2);
            }
            if (b->size != 0) {
                b = BLOCK_NEXT(b);
            } else {
                break;
            }
        }
        g_gfx_head = gfx;
    }
}

// A map of the world grid's used cells, with player 1's place in it.
void RR_gridMapDraw(void) {
    Gfx *gfx = g_gfx_head;
    s32 i;
    s32 j;
    s32 x;
    s32 y;

    gDPPipeSync(gfx++);
    gCmd(gfx++, 0xE3000A01, 0x00300000);
    gCmd(gfx++, 0xE200001C, 0x0F0A4000);
    gDPPipeSync(gfx++);
    for (i = 0; i < g_grid_width; i++) {
        for (j = 0; j < g_grid_width; j++) {
            if (g_grid_cells[i * g_grid_width + j].type != LOAD_STATE_EMPTY) {
                gCmd(gfx++, 0xF7000000, 0x00010001);
                gDPFillRectangle(gfx++, i + 220, 90 - j, i + 220, 90 - j);
                gDPPipeSync(gfx++);
            }
        }
    }
    gCmd(gfx++, 0xF7000000, 0xF801F801);
    x = (g_racers[0].bike->body.pos.x * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    y = (g_racers[0].bike->body.pos.y * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    gDPFillRectangle(gfx++, x + 219, 89 - y, x + 221, 91 - y);
    gDPPipeSync(gfx++);
    g_gfx_head = gfx;
}

// The speedometer: dial, needle at rpm (0 - 1) and the speed as text.
void RR_speedometerDraw(f32 x, f32 y, f32 scale, f32 rpm, s32 speed, s32 gear) {
    Vec3f rot;
    Vec4f unused;           // set, never read
    char buf[16];
    Node *dial = g_speedometer_dial;
    Node *needle = g_speedometer_needle;
    f32 sx = 640.0f / g_screen_width;
    f32 sy = 480.0f / g_screen_height;

    unused.x = 0.0f;
    unused.y = 0.0f;
    unused.z = 0.0f;
    unused.w = 0.2f;
    RR_orthoInit(scale);
    rot.x = 1.5707964f;
    rot.y = 0.0f;
    rot.z = 0.0f;
    RR_eulerToQuat(&rot, &dial->xform->rot);
    rot.z = rpm * 4.712389f;
    RR_eulerToQuat(&rot, &needle->xform->rot);
    dial->xform->pos.x = x * sx * scale;
    dial->xform->pos.y = y * sy * scale;
    dial->xform->pos.z = -100.0f;
    needle->xform->pos.x = x * sx * scale;
    needle->xform->pos.y = y * sy * scale;
    needle->xform->pos.z = -100.0f;
    RR_modelDrawOrtho(needle, 0);
    RR_modelDrawOrtho(dial, 0);
    sprintf(buf, "%.3ld", speed);
    RR_textDrawEx(buf, x + 2.0f, y + 20.0f / sy, 0, 255, 50, 255, 0, 0, 0, 64, FONT_MEDIUM, 1, 1, 0.85f);
}
