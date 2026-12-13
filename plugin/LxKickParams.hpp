/*
 * LxKickParams.hpp - plugin parameter list shared by DSP and UI
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef LXKICK_PARAMS_HPP_INCLUDED
#define LXKICK_PARAMS_HPP_INCLUDED

#include "kick_params.h"
#include "kick_seq.h"

/* 0 .. KP_NUM-1 are the sound parameters of kick_params.h, in display units
   (Coarse, Fine, FM Freq and Pan are -63..64, everything else 0..max). */
enum LxKickPluginParams
{
	kParamSeqLength = KP_NUM,   /* 1..64 steps                        */
	kParamShuffle,              /* 0..127 (LXR shuffle)               */
	kParamSeqOn,                /* follow the host transport          */
	kParamNotePitch,            /* MIDI note transposes like the LXR  */
	kParamAudition,             /* trigger                            */
	kParamCurStep,              /* output: playing step, -1 = stopped */
	kParamCount
};

#define LXKICK_STATE_PATTERN "pattern"
#define LXKICK_STATE_PRESET  "preset"

static inline float lxkRawToPlugin(int id, int raw)
{
	return lxk_params[id].type == LXK_T_PM63 ? (float)(raw - 63) : (float)raw;
}
static inline int lxkPluginToRaw(int id, float v)
{
	int r = (int)(v + (v >= 0.f ? 0.5f : -0.5f));
	if (lxk_params[id].type == LXK_T_PM63) r += 63;
	if (r < 0) r = 0;
	if (r > lxk_params[id].maxRaw) r = lxk_params[id].maxRaw;
	return r;
}

#endif
