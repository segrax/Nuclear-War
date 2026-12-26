/* scenes.h: the scenes functions of the intro program, in address order. */
#ifndef NW_SCENES_H
#define NW_SCENES_H

#include "intro_globals.h"

/* 0x20013e Intro_FreeMushroomBuffers — release the mushroom frame bitmaps and sound/packed buffers (safe to call twice). */
void Intro_FreeMushroomBuffers(void);
/* 0x202500 Intro_AllocMushroomBuffers — create the mushroom frame bitmaps and the sound/packed buffers. */
void Intro_AllocMushroomBuffers(void);
/* 0x202666 Intro_MushroomScene — siren while loading the mushroom frames, nuke flash, then the mushroom animation with the explosion sound. */
void Intro_MushroomScene(void);
/* 0x202dee Intro_AllocBomberBuffers — create the bomber scene sounds and bitmaps. */
void Intro_AllocBomberBuffers(void);
/* 0x2031cc Intro_FreeBomberBuffers — release the bomber scene sounds and bitmaps (safe to call twice). */
void Intro_FreeBomberBuffers(void);
/* 0x2032aa Intro_BomberScene — the bomber jitters over the village between parallax clouds, opens its doors and drops the bomb. */
void Intro_BomberScene(void);

#endif
