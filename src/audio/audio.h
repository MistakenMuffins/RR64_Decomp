#ifndef AUDIO_H
#define AUDIO_H

// The audio thread and the music library's data (audio.c).
#include "common.h"

// The songs' files, in the RAM (g_songs).
extern u8 g_song_data1[0x100];
extern u8 g_song_data2[0x100];
extern u8 g_song_data3[0x100];
extern u8 g_song_data4[0x100];
extern u8 g_song_data5[0x100];
extern u8 g_song_data6[0x100];
extern u8 g_song_data7[0x100];

void RR_audioInit(void);

#endif
