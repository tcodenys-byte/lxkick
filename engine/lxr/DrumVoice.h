/*
 * DrumVoice.h
 *
 *  Created on: 03.04.2012
 *
 * Copyright (C) 2012-2026 Erica Synths
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * This file is part of the LXR firmware. It is licensed under the GNU General
 * Public License version 3, with the additional permission and terms in
 * NOTICE.md. See LICENSE and NOTICE.md in the root of the repository.
 */

/*
 * lxkick port (byte, 2026): the voice is passed by pointer instead of being
 * looked up in the global voiceArray[], so every plugin instance owns its own
 * voice. The LFO, the velocity modulation node and the hardware fader moved to
 * kick_engine.c. Everything else is the firmware's drum voice 1 (the kick).
 */

#ifndef DRUMVOICE_H_
#define DRUMVOICE_H_

#include "Oscillator.h"
#include "lxr_port.h"
#include "ResonantFilter.h"
#include "distortion.h"
#include "SlopeEg2.h"
#include "Decay.h"
#include "1PoleLp.h"
#include "transientGenerator.h"
#include "snapEg.h"
//------------------------------------------------------------------------
enum
{
	IS_PLAYING = 0x1,
};
//------------------------------------------------------------------------
typedef struct VoiceStruct
{
	OscInfo 	osc;		// the main fm oscillator
	OscInfo 	modOsc;		// the mod osc

	float		fmModAmount;

	float	 	vol;		// volume of the voice
	float 		velo;
	uint8_t 	pan;
	float 	triggeredPanL; //only updated with the latest pan value when triggered
	float 	triggeredPanR;

	int16_t 	oscSample;

	DecayEg		oscPitchEg;
	float		egPitchModAmount;
	float 		offset;				//the start offset for the waveform - used to generate clicks

	TransientGenerator transGen;
	SlopeEg2	oscVolEg;
	float 		egValueOscVol;
	Distortion distortion;

	ResonantFilter filter;
	uint8_t		filterType; // bit 0 = lp, bit 1 = hp, bit 3 = bp on/off

	double ampFilterInput;
	double lastGain;

	uint8_t mixOscs;

	SnapEg snapEg;

	uint8_t volumeMod;	//modulate volume by midi velocity if 1

	float combinedVolume;
	OnePoleFilter FaderVolumeFilter;
	OnePoleFilter MixerPageFilter[2];

	float pwm;
} DrumVoice;
//------------------------------------------------------------------------

//initialize all the parameters to sane values
void initDrumVoice(DrumVoice* v);

void Drum_trigger(DrumVoice* v, const uint8_t vol, const uint8_t note);

void Drum_updatePan(DrumVoice* v);

/** block based calculation*/
void calcDrumVoiceSyncBlock(DrumVoice* v, int16_t* buf, const uint16_t size);

/** calculate envelopes etc (once per block) */
void calcDrumVoiceAsync(DrumVoice* v);

//0 = left 63 = center 127 = right
void setPan(DrumVoice* v, const uint8_t pan);

/** set the oscillator start phase for all OSCs*/
void drum_setPhase(DrumVoice* v, const uint8_t phase);

/** lxkick: one-pole coefficient that gives the same time constant at the host
    rate as coef does at the 44140 Hz hardware rate */
double drum_scaledOnePoleCoef(double coef);

#endif /* DRUMVOICE_H_ */
