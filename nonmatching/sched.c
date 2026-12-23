// Attempts for sched.c's unmatched functions (0x8001C1C0 - 0x8001C844).
// RR_schedRetraceThread (0xB8): 26 of 46 differ, registers only. Code and block order match
//   (the pre-NMI shutdown has to sit inside the loop so the lui of D_8009CC50 is hoisted).
//   The ROM keeps &sc->retraceQ in $s0 for the first osRecvMesg, then copies it to $s1 for
//   the loop and reuses $s0 for %hi(D_800BBD80); it also has 4 in $s5 and %hi(D_8009CC50) in
//   $s4. Ours keeps the queue in $s0 throughout. Tried: a separate mq pointer, while(1), goto
//   form, a switch (in or after the loop), `while (!done)`, s32 msg, a Sched * parameter.
// Types and prototypes: see src/sched.c.

void RR_schedRetraceThread(void *arg) {
    Sched *sc = arg;
    OSMesg msg = 0;
    s32 done;

    osRecvMesg(&sc->retraceQ, &msg, 1);
    done = 0;
    D_800BBD80 = 0;
    while (!done) {
        osRecvMesg(&sc->retraceQ, &msg, 1);
        switch ((s32)msg) {
            case 0x4004:
                D_800BBD80++;
                RR_schedNotifyClients(sc);
                break;
            case 4:
                done = 1;
                break;
        }
    }
    osViBlack(1);
    func_80058CBC();
    D_8009CC50 = 0;
    func_8000B2D0();
    for (;;) {
    }
}

