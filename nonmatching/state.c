// Attempts for state.c's unmatched functions (types and globals: see src/state.c).

// RR_gameStateChange: 5 of 48 differ, all scheduling around the loader call: the ROM loads
// g_state_loaders[new] and the 20.0f constant before the zero store to D_800A1824; egcs keeps
// the store first (any order of the four statements, a loader local, a float local: 5-9).
void RR_gameStateChange(s32 old, s32 new) {
    void (*f)(void);

    g_state_table[old].exit();
    D_800A1818 = 0.0f;
    D_800A181C = 0.0f;
    g_state_frames = 0;
    D_800A1824 = 0;
    g_state = new;
    f = g_state_loaders[new];
    D_800A1828 = 20.0f;
    f();
    g_state_table[g_state].enter();
}
