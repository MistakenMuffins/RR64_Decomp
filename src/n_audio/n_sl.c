// n_audio's start and end.
#include "n_audio.h"

void n_alInit(ALGlobals *g, ALSynConfig *c) {
    if (n_alGlobals == NULL) {
        n_alGlobals = g;
        if (n_syn == NULL) {
            n_syn = &n_alGlobals->drvr;
            n_alSynNew(c);
        }
    }
}

void n_alClose(ALGlobals *g) {
    if (n_alGlobals != NULL) {
        n_alSynDelete();
        n_alGlobals = NULL;
        n_syn = NULL;
    }
}
