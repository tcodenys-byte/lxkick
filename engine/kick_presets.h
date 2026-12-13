/*
 * kick_presets.h - factory presets of lxkick
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef KICK_PRESETS_H_
#define KICK_PRESETS_H_

#include "kick_params.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
	const char* name;
	int16_t values[KP_NUM][2];  /* {paramId, raw} pairs on top of the defaults, ended by {-1,0} */
} LxkPreset;

extern const LxkPreset lxk_factoryPresets[];
extern const int lxk_numFactoryPresets;

/** fill raw[KP_NUM] with the values of a factory preset */
void lxk_presetValues(int index, uint8_t raw[KP_NUM]);

/** read the kick (drum voice 1) of an LXR-02 kit file (*.SND).
    name receives the kit name (at least 9 bytes). Returns 1 on success. */
int lxk_importLxrKit(const uint8_t* data, int size, uint8_t raw[KP_NUM], char* name);

#ifdef __cplusplus
}
#endif

#endif
