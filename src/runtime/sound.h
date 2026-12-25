/* sound.h - DIGPAK and MIDPAK, the game's sound drivers, answered by the host (sound.c). */
#pragma once
#include <stdint.h>

/* The drivers are in memory before the game starts, as if loaded: call at the program's entry. */
void sound_resident(void);
/* dos32_code_at: the interrupt's handler, a host function. */
void (*sound_code_at(uint32_t va))(void);
/* The test clock (--fast): the mix up to guest time t, so clips and songs end when they should. */
void sound_advance(double t);
