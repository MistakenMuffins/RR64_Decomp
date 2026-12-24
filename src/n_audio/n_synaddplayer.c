#include "n_audio.h"

// n_alSynAddPlayer: the synthesizer calls the player from the present sample on.
void func_80086C70(ALPlayer *client) {
    u32 mask = osSetIntMask(1);

    client->samples_left = n_syn->cur_samples;
    client->next = n_syn->head;
    n_syn->head = client;
    osSetIntMask(mask);
}
