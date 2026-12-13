/*
 * DrumVoice.c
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
 * lxkick port (byte, 2026): pointer based version of the firmware's
 * DrumVoice.c, reduced to what drum voice 1 (the kick) uses. The DSP is
 * unchanged. Moved out: LFO retrigger and velocity modulation on trigger
 * (kick_engine.c) and the hardware fader (always 1, as in the firmware
 * without USE_FADER_VOLUME).
 */

#include "DrumVoice.h"
#include "Oscillator.h"
#include "BufferTools.h"
#include <math.h>

static const double ampSmoothValue = 0.1;	/* firmware: only used with USE_AMP_FILTER */
//---------------------------------------------------
double drum_scaledOnePoleCoef(double coef)
{
	/* same decay per second: (1-c)^(fsNative) == (1-c')^(fsHost) */
	return 1.0 - pow(1.0 - coef, (double)lxr_ctx.rateRatio);
}
//---------------------------------------------------
void setPan(DrumVoice* v, const uint8_t pan)
{
	v->pan = pan;
}
//---------------------------------------------------
void drum_setPhase(DrumVoice* v, const uint8_t phase)
{
	const uint32_t startPhase = lxr_f2u32((phase/127.f)*0xffffffff);
	v->osc.startPhase = startPhase;
	v->modOsc.startPhase = startPhase;
}
//---------------------------------------------------
void initDrumVoice(DrumVoice* v)
{
	(void)ampSmoothValue;
	memset(v, 0, sizeof(DrumVoice));

	initOnePole(&v->FaderVolumeFilter);
	setOnePoleCoef(&v->FaderVolumeFilter,drum_scaledOnePoleCoef(0.01));

	for(uint8_t j=0;j<2;j++)
	{
		initOnePole(&v->MixerPageFilter[j]);
		setOnePoleCoef(&v->MixerPageFilter[j],drum_scaledOnePoleCoef(0.01));
	}
	initOnePole(&v->distortion.DriveParamFilter);
	setOnePoleCoef(&v->distortion.DriveParamFilter,drum_scaledOnePoleCoef(0.01));

	SnapEg_init(&v->snapEg);
	setPan(v,0);
	v->vol = 0.8f;
	v->fmModAmount = 0.5f;
	transient_init(&v->transGen);
	SVF_init(&v->filter);
	v->filterType = 0x01;

	v->modOsc.freq = 440;
	v->modOsc.waveform = 1;
	v->modOsc.fmMod = 0;
	v->modOsc.midiFreq = 70<<8 | 64;
	v->modOsc.pitchMod = 1.0f;
	v->modOsc.modNodeValue = 1;
	v->modOsc.baseNote = 60;

	v->volumeMod = 1;

	v->osc.freq = 440;
	v->osc.modNodeValue = 1;
	v->osc.waveform = TRI; //firmware: TRI+voiceNr
	v->osc.fmMod = 0;
	v->osc.midiFreq = 70<<8 | 64;
	v->osc.pitchMod = 1.0f;
	v->osc.baseNote = 60;

	DecayEg_init(&v->oscPitchEg);
	v->egPitchModAmount = 0.5f;

	slopeEg2_init(&v->oscVolEg);
	setDistortionShape(&v->distortion, 0.f);

	v->mixOscs = true;
}
//---------------------------------------------------
void Drum_updatePan(DrumVoice* v)
{
	v->triggeredPanL = sqrtf((127-v->pan)/127.f);
	v->triggeredPanR = sqrtf(v->pan/127.f);
}
//---------------------------------------------------
void Drum_trigger(DrumVoice* v, const uint8_t vol, const uint8_t note)
{
	/* firmware: lfo_retrigger() and the velocity modulation update happen
	   here; lxkick does both in kick_engine.c before calling this */

	//only reset phase if envelope is closed
	//(the condition is compiled out in the firmware: the phase is always reset)
	{
		float offset = 1;
		if(v->transGen.waveform==1) //offset mode
		{
			offset -= v->transGen.volume;
		}
		if(v->osc.waveform == SINE)
			v->osc.phase = lxr_f2u32(1024 + ( (0x3ff<<20) - 1024)*offset);
		else if(v->osc.waveform > SINE && v->osc.waveform <= REC)
			v->osc.phase = lxr_f2u32((0xff<<22)*offset);
		else
			v->osc.phase = 0;

		//reset mod osc phase
		if(v->modOsc.waveform == SINE)
			v->modOsc.phase = 1024 + ( (0x3ff<<20) - 1024);
		else if(v->modOsc.waveform > SINE && v->modOsc.waveform <= REC)
			v->modOsc.phase = (0xff<<22);
		else
			v->modOsc.phase = 0;
	}

	osc_setBaseNote(&v->osc,note);
	osc_setBaseNote(&v->modOsc,note);

	DecayEg_trigger(&v->oscPitchEg);
	slopeEg2_trigger(&v->oscVolEg);
	v->velo = vol/127.f;

	transient_trigger(&v->transGen);

	SnapEg_trigger(&v->snapEg);

	//reset filter coeffs to prevent wrong transient
	SVF_reset(&v->filter);

	//update pan value
	Drum_updatePan(v);
}
//---------------------------------------------------
void calcDrumVoiceAsync(DrumVoice* v)
{
	//add modulation eg to osc freq (1 = no change. a+eg = original freq + modulation
	const float egPitchVal = DecayEg_calc(&v->oscPitchEg);
	const float pitchEgValue = egPitchVal*v->egPitchModAmount;
	v->osc.pitchMod = 1+pitchEgValue;

	//calc snap EG if transient sample 0 is activated
	if(v->transGen.waveform == 0)
	{
		const float snapVal = SnapEg_calc(&v->snapEg, v->transGen.pitch);
		v->osc.pitchMod += snapVal*v->transGen.volume;
	}

	// fm amount with pitch eg
	v->osc.fmMod = v->fmModAmount * egPitchVal;

	//calc the osc + noise vol eg (AMP_EG_SYNC==0)
	//check if in attack phase
	if( (v->oscVolEg.attack == 1 ) && ((v->oscVolEg.state == EG_A) || (v->oscVolEg.state == EG_REPEAT)) )
	{
		//if attack is set to 0 -> no interpolation
		v->ampFilterInput = slopeEg2_calc(&v->oscVolEg);
		v->lastGain = v->ampFilterInput;
	}
	else
	{
		v->lastGain = v->ampFilterInput;
		v->ampFilterInput = slopeEg2_calc(&v->oscVolEg);
	}

	//update osc phaseInc
	osc_setFreq(&v->osc);
	osc_setFreq(&v->modOsc);
}
//---------------------------------------------------
void calcDrumVoiceSyncBlock(DrumVoice* v, int16_t* buf, const uint16_t size)
{
	int16_t modBuf[LXR_MAX_BLOCK];

	//calc next mod osc sampleBlock - int16_t processing
	calcNextOscSampleBlock(&v->modOsc,modBuf,size,v->fmModAmount, v->pwm);

	if(v->mixOscs)
	{
		//calc main osc buffer - int16_t processing
		calcNextOscSampleBlock(&v->osc,buf,size, (1.f-v->fmModAmount), v->pwm);
		//add mod buffer to main osc buffer - int16_t processing
		bufferTool_addBuffersSaturating(buf,modBuf,size);
	}
	else
	{
		calcNextOscSampleFmBlock(&v->osc,modBuf,buf,size,1.0f, v->pwm);
	}

	//calc transient sample - int16_t processing
	transient_calcBlock(&v->transGen,modBuf,size);

	//Mix with transient buffer - int16_t processing
	bufferTool_addBuffersSaturating(buf,modBuf,size);

	//calc filter block - float processing
	SVF_calcBlockZDF(&v->filter,v->filterType,buf,size);

	//attentuate main OSCs by amp EG
	bufferTool_addGainInterpolated(buf,v->ampFilterInput, v->lastGain, size);

	//MIDI velocity - float processing
	if(v->volumeMod)
	{
		bufferTool_addGain(buf,v->velo,size);
	}
	//distortion - float processing
	calcDistBlockFiltered(&v->distortion,buf,size);

	for(int i=0; i< size; i++)
	{
		float mixVol 	= calcOnePole( &v->MixerPageFilter[0], v->vol);
		v->combinedVolume = mixVol * calcOnePole( &v->FaderVolumeFilter, 1.f);
		buf[i] *= v->combinedVolume;
	}
}
//---------------------------------------------------
