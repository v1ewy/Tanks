#ifndef SOUND_H
#define SOUND_H

#include "miniaudio.h"

void sound_init(void);

void sound_play(const char* name);

void sound_play_music(const char* name);

void sound_stop_music(void);

void sound_cleanup(void);
void sound_play_delayed(const char* name, double delay_seconds);
void sound_update_delayed(double currentTime);
#endif
