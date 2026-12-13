/*
 * kick_engine.h - one LXR kick voice with its LFO and velocity modulation
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * Based on the LXR firmware (mixer.c, MidiParser.c, modulationNode.c,
 * lfo.c), Copyright (C) 2012-2026 Erica Synths.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef KICK_ENGINE_H_
#define KICK_ENGINE_H_

#include "lxr/lxr_port.h"
#include "lxr/DrumVoice.h"
#include "lxr/lfo.h"
#include "kick_params.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LXK_NUM_LOCKS 2

typedef struct LxKickEngine
{
	LxrContext ctx;

	DrumVoice voice;
	Lfo       lfo;

	uint8_t base[KP_NUM];          /**< values set by the user (raw)            */
	int16_t lockTarget[LXK_NUM_LOCKS]; /**< parameter locks of the playing step */
	uint8_t lockValue[LXK_NUM_LOCKS];
	float   applied[KP_NUM];       /**< last value handed to the voice (0..1)   */

	float   lfoAmount;
	uint8_t lfoTarget;             /**< index into lxk_targets                  */
	float   velAmount;
	uint8_t velTarget;
	float   lastVelocity;          /**< 0..1, velocity of the last trigger      */

	float   decimationRate;        /**< mixer_decimation_rate[0]                */
	float   decimationCnt;
	int16_t decimationSample;

	uint16_t blockLen;             /**< samples per block at the host rate      */
	uint16_t blockFill;
	uint16_t blockPos;
	int16_t  block[LXR_MAX_BLOCK];
} LxKickEngine;

void  lxk_init(LxKickEngine* e, float sampleRate);
void  lxk_setSampleRate(LxKickEngine* e, float sampleRate);
void  lxk_setTempo(LxKickEngine* e, float bpm);
void  lxk_setParam(LxKickEngine* e, int paramId, int raw);
int   lxk_getParam(const LxKickEngine* e, int paramId);

/** clear all parameter locks (back to the user values) */
void  lxk_clearLocks(LxKickEngine* e);

/** trigger the kick. The next rendered sample is the first one of the hit.
    lockTargets/lockValues: LXK_NUM_LOCKS sequencer parameter locks
    (target index, raw value) or NULL to keep the current locks. */
void  lxk_trigger(LxKickEngine* e, uint8_t velocity, uint8_t note,
                  const uint8_t* lockTargets, const uint8_t* lockValues);

/** render frames samples, adding to nothing (outputs are overwritten) */
void  lxk_render(LxKickEngine* e, float* outL, float* outR, uint32_t frames);

/** is the voice still sounding? (amp envelope running) */
int   lxk_isActive(const LxKickEngine* e);

#ifdef __cplusplus
}
#endif

#endif /* KICK_ENGINE_H_ */
