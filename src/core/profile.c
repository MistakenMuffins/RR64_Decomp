// CPU time counter, debug bars for the heaps and the world grid, and the speedometer (0x80012110 - 0x80012870).
#include "common.h"
#include "ultra.h"
#include "core/heap.h"
#include "core/profile.h"
#include "core/quat.h"
#include "gfx/model.h"
#include "gfx/video.h"
#include "menu/text.h"
#include "race/race_load.h"
#include "world/spawn.h"
#include "world/world.h"

static u16 s_profile_started = 0;   // set once the first lap has started
static u32 s_profile_end = 0;       // count at the end of the last lap
static u32 s_profile_start = 0;     // count at its start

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

// A bar for a heap, showing its free blocks in two alternating shades of blue.
void RR_heapBarDraw(s32 heap) {
    s32 free_count = 0;
    Gfx *gfx = g_gfx_head;
    s32 top = heap * 6 + 150;
    s32 bottom = heap * 6 + 154;
    f32 scale = 250.0f / (u32)g_heap_size[heap];
    HeapBlock *block;
    u32 start;
    u32 end;

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetRenderMode(gfx++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPPipeSync(gfx++);
    block = g_heap_base[heap];
    if (block != NULL) {
        for (;;) {
            start = (u8 *)block - (u8 *)g_heap_base[heap];
            end = start + block->size;
            if (!block->used) {
                gDPPipeSync(gfx++);
                if (free_count++ & 1) {
                    gDPSetFillColor(gfx++, FILL_DARK_BLUE);
                } else {
                    gDPSetFillColor(gfx++, FILL_BLUE);
                }
                gDPFillRectangle(gfx++, start * scale + 30.0f, top, end * scale + 30.0f, bottom);
            }
            if (block->size != 0) {
                block = BLOCK_NEXT(block);
            } else {
                break;
            }
        }
        g_gfx_head = gfx;
    }
}

// A map of the world grid's used cells, a pixel each, with player 1's place in red.
void RR_gridMapDraw(void) {
    Gfx *gfx = g_gfx_head;
    s32 row;
    s32 col;
    s32 x;
    s32 y;

    gDPPipeSync(gfx++);
    gDPSetCycleType(gfx++, G_CYC_FILL);
    gDPSetRenderMode(gfx++, G_RM_OPA_SURF, G_RM_OPA_SURF2);
    gDPPipeSync(gfx++);
    for (row = 0; row < g_grid_width; row++) {
        for (col = 0; col < g_grid_width; col++) {
            if (g_grid_cells[row * g_grid_width + col].type != LOAD_STATE_EMPTY) {
                gDPSetFillColor(gfx++, FILL_BLACK);
                gDPFillRectangle(gfx++, row + 220, 90 - col, row + 220, 90 - col);
                gDPPipeSync(gfx++);
            }
        }
    }
    gDPSetFillColor(gfx++, FILL_RED);
    x = (g_racers[0].bike->body.pos.x * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    y = (g_racers[0].bike->body.pos.y * 4.0f + ((g_grid_width * g_cell_size) >> 1)) / g_cell_size;
    gDPFillRectangle(gfx++, x + 219, 89 - y, x + 221, 91 - y);
    gDPPipeSync(gfx++);
    g_gfx_head = gfx;
}

// The speedometer at x, y on the screen: dial, needle at rpm (0 - 1) and the speed as text. gear is not used.
void RR_speedometerDraw(f32 x, f32 y, f32 scale, f32 rpm, s32 speed, s32 gear) {
    Vec3f rot;
    Vec4f unused;           // set, never read
    char buf[16];
    Node *dial = g_speedometer_dial;
    Node *needle = g_speedometer_needle;
    f32 to_ortho_x = 640.0f / g_screen_width;
    f32 to_ortho_y = 480.0f / g_screen_height;

    unused.x = 0.0f;
    unused.y = 0.0f;
    unused.z = 0.0f;
    unused.w = 0.2f;
    RR_orthoInit(scale);
    rot.x = 1.5707964f;             // PI / 2: faces the screen
    rot.y = 0.0f;
    rot.z = 0.0f;
    RR_eulerToQuat(&rot, &dial->xform->rot);
    rot.z = rpm * 4.712389f;        // up to three quarters of a turn
    RR_eulerToQuat(&rot, &needle->xform->rot);
    dial->xform->pos.x = x * to_ortho_x * scale;
    dial->xform->pos.y = y * to_ortho_y * scale;
    dial->xform->pos.z = -100.0f;
    needle->xform->pos.x = x * to_ortho_x * scale;
    needle->xform->pos.y = y * to_ortho_y * scale;
    needle->xform->pos.z = -100.0f;
    RR_modelDrawOrtho(needle, 0);
    RR_modelDrawOrtho(dial, 0);
    sprintf(buf, "%.3ld", speed);
    RR_textDrawEx(buf, x + 2.0f, y + 20.0f / to_ortho_y, 0, 255, 50, 255, 0, 0, 0, 64, FONT_MEDIUM, 1, 1, 0.85f);
}
