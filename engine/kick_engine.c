/*
 * kick_engine.c - one LXR kick voice with its LFO and velocity modulation
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 *
 * Ported from the LXR firmware, Copyright (C) 2012-2026 Erica Synths:
 *  - applyParam() is the voice-1 part of midiParser_ccHandler() (MidiParser.c)
 *  - runBlock() follows mixer_calcNextSampleBlock() and mixer_decimateBlock()
 *    (mixer.c) for voice 1
 *  - the modulation follows modNode_updateValue() (modulationNode.c): the
 *    target is set to   original + amount * (value*2 - 1)   once per block
 *
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "kick_engine.h"
#include "lxr/valueShaper.h"

_Thread_local LxrContext lxr_ctx;

#define ENTER(e) lxr_ctx = (e)->ctx
#define LEAVE(e) (e)->ctx.rng = lxr_ctx.rng

//---------------------------------------------------------------------------
static inline float calcPitchModAmount(uint8_t data2)
{
	const float val = data2/127.f;
	return val*val*PITCH_AMOUNT_FACTOR;
}
//---------------------------------------------------------------------------
/* voice 1 cases of midiParser_ccHandler(). itg/flt are the value.itg and
   value.flt of the firmware: for a plain value itg = 0..127 and flt = itg/127,
   for a modulated value flt = 0..1 and itg = flt*127. Menu parameters get the
   menu index in itg. */
static void applyParam(LxKickEngine* e, int id, uint8_t itg, float flt)
{
	DrumVoice* v = &e->voice;
	switch(id)
	{
	case KP_COARSE:
		v->osc.midiFreq &= 0x00ff;
		v->osc.midiFreq |= itg << 8;
		osc_recalcFreq(&v->osc);
		break;
	case KP_FINE:
		v->osc.midiFreq &= 0xff00;
		v->osc.midiFreq |= itg;
		osc_recalcFreq(&v->osc);
		break;
	case KP_OSC_WAVE:   v->osc.waveform = itg; break;
	case KP_PWM:        v->pwm = flt; break;

	case KP_ATTACK:     slopeEg2_setAttack(&v->oscVolEg,itg,AMP_EG_SYNC); break;
	case KP_DECAY:      slopeEg2_setDecay(&v->oscVolEg,itg,AMP_EG_SYNC); break;
	case KP_AMP_SLOPE:  slopeEg2_setSlope(&v->oscVolEg,itg); break;

	case KP_PITCH_DECAY:DecayEg_setDecay(&v->oscPitchEg,itg); break;
	case KP_PITCH_SLOPE:DecayEg_setSlope(&v->oscPitchEg,itg); break;
	case KP_MOD_AMOUNT: v->egPitchModAmount = calcPitchModAmount(itg); break;
	case KP_VEL_DEST:   e->velTarget = itg < LXK_NUM_TARGETS ? itg : 0; break;
	case KP_VEL_AMOUNT: e->velAmount = flt; break;
	case KP_VEL_VOL:    v->volumeMod = itg != 0; break;

	case KP_FM_AMOUNT:  v->fmModAmount = flt; break;
	case KP_FM_FREQ:
		v->modOsc.midiFreq &= 0x00ff;
		v->modOsc.midiFreq |= itg << 8;
		osc_recalcFreq(&v->modOsc);
		break;
	case KP_MOD_WAVE:   v->modOsc.waveform = itg; break;
	case KP_FM_MODE:    v->mixOscs = itg != 0; break;

	case KP_TRANS_WAVE: transient_setWaveform(&v->transGen, itg); break;
	case KP_TRANS_VOL:  v->transGen.volume = flt; break;
	case KP_TRANS_FREQ: v->transGen.pitch = 1.f + ((itg/33.9f)-0.75f); break;

	case KP_FILTER_FREQ:
		//exponential full range freq
		SVF_directSetFilterValue(&v->filter,valueShaperF2F(flt,FILTER_SHAPER));
		break;
	case KP_FILTER_RESO: SVF_setReso(&v->filter, flt); break;
	case KP_FILTER_TYPE: v->filterType = itg+1; break;
	case KP_FILTER_DRIVE:SVF_setDrive(&v->filter, flt); break;

	case KP_LFO_FREQ:   lfo_setFreq(&e->lfo,flt); break;
	case KP_LFO_SYNC:   lfo_setSync(&e->lfo, itg); break;
	case KP_LFO_AMOUNT: e->lfoAmount = flt; break;
	case KP_LFO_WAVE:   e->lfo.waveform = itg; break;
	case KP_LFO_RETRIG: e->lfo.retrigger = itg; break;
	case KP_LFO_OFFSET: e->lfo.phaseOffset = lxr_f2u32(flt * 0xffffffff); break;
	case KP_LFO_TARGET: e->lfoTarget = itg < LXK_NUM_TARGETS ? itg : 0; break;

	case KP_VOLUME:     v->vol = flt; break;
	case KP_PAN:        setPan(v,itg); break;
	case KP_DECIMATION: e->decimationRate = valueShaperF2F(flt,-0.7f); break;
	case KP_DRIVE:      setDistortionShape(&v->distortion,flt); break;
	default: break;
	}
}
//---------------------------------------------------------------------------
/* value of a parameter before modulation: the step lock if there is one,
   else the user value */
static int rawValue(const LxKickEngine* e, int id)
{
	for(int l=0;l<LXK_NUM_LOCKS;l++)
	{
		const int t = e->lockTarget[l];
		if(t > 0 && t < LXK_NUM_TARGETS && lxk_targets[t] == id)
		{
			const int r = e->lockValue[l];
			return r > lxk_params[id].maxRaw ? lxk_params[id].maxRaw : r;
		}
	}
	return e->base[id];
}
//---------------------------------------------------------------------------
static void applyValue(LxKickEngine* e, int id, float mod, int force)
{
	const LxkParamInfo* p = &lxk_params[id];
	const int raw = rawValue(e, id);
	const int isMenu = (p->type == LXK_T_MENU || p->type == LXK_T_TARGET);
	uint8_t itg;
	float flt;

	if(mod == 0.f)
	{
		itg = (uint8_t)raw;
		flt = isMenu ? (p->maxRaw ? raw/(float)p->maxRaw : 0.f) : raw/127.f;
	}
	else
	{
		const float orig = isMenu ? (p->maxRaw ? raw/(float)p->maxRaw : 0.f) : raw/127.f;
		float nv = orig + mod;
		nv = nv < 0.f ? 0.f : nv > 1.f ? 1.f : nv;
		if(isMenu)
		{
			/* firmware: uint8_t wave = NUM * value.flt, clipped to NUM-1 */
			int idx = (int)((p->maxRaw+1) * nv);
			if(idx > p->maxRaw) idx = p->maxRaw;
			itg = (uint8_t)idx;
			flt = p->maxRaw ? idx/(float)p->maxRaw : 0.f;
		}
		else
		{
			itg = (uint8_t)(nv*127);
			flt = nv;
		}
	}

	if(force || flt != e->applied[id])
	{
		e->applied[id] = flt;
		applyParam(e, id, itg, flt);
	}
}
//---------------------------------------------------------------------------
static void applyAll(LxKickEngine* e, int force, int skipLfoTarget)
{
	float mod[KP_NUM];
	memset(mod, 0, sizeof(mod));

	/* velocity modulation (modNode_reassignVeloMod) */
	if(e->velTarget > 0 && e->velAmount > 0.f)
		mod[lxk_targets[e->velTarget]] += e->velAmount * (e->lastVelocity*2.f-1.f);

	const int lfoDest = (skipLfoTarget && e->lfoTarget > 0) ? lxk_targets[e->lfoTarget] : -1;

	for(int id=0; id<KP_NUM; id++)
	{
		if(id == lfoDest) continue;
		applyValue(e, id, mod[id], force);
	}
}
//---------------------------------------------------------------------------
static void applyLfo(LxKickEngine* e)
{
	/* lfo_dispatchNextValue(): the LFO is advanced once per block */
	const float val = lfo_calc(&e->lfo);
	if(e->lfoTarget == 0) return;
	const int id = lxk_targets[e->lfoTarget];
	float mod = e->lfoAmount * (val*2.f-1.f);
	if(e->velTarget == e->lfoTarget && e->velAmount > 0.f)
		mod += e->velAmount * (e->lastVelocity*2.f-1.f);
	applyValue(e, id, mod, 0);
}
//---------------------------------------------------------------------------
static void calcBlockLength(LxKickEngine* e)
{
	/* keep the 64 samples @ 44140 Hz block duration of the hardware */
	int len = (int)(OUTPUT_DMA_SIZE * e->ctx.sampleRate / LXR_NATIVE_FS + 0.5f);
	if(len < 16) len = 16;
	if(len > LXR_MAX_BLOCK) len = LXR_MAX_BLOCK;
	e->blockLen = (uint16_t)len;
}
//---------------------------------------------------------------------------
static void runBlock(LxKickEngine* e)
{
	DrumVoice* v = &e->voice;
	const uint16_t len = e->blockLen;

	applyAll(e, 0, 1);
	applyLfo(e);

	SVF_recalcFreq(&v->filter);
	calcDrumVoiceAsync(v);
	calcDrumVoiceSyncBlock(v, e->block, len);

	/* mixer_decimateBlock(). At full rate the firmware passes every sample;
	   at host rates above 44140 Hz the decimator is bypassed there too so
	   "no reduction" really is no reduction. */
	if(e->decimationRate < 1.f)
	{
		const float phaseInc = e->decimationRate * e->ctx.rateRatio;
		for(uint16_t i=0;i<len;i++)
		{
			e->decimationCnt += phaseInc;
			if(e->decimationCnt >= 1.f)
			{
				e->decimationCnt -= 1.f;
				e->decimationSample = e->block[i];
			}
			e->block[i] = e->decimationSample;
		}
	}
	else
	{
		e->decimationCnt = 0.f;
		e->decimationSample = e->block[len-1];
	}

	e->blockFill = len;
	e->blockPos = 0;
}
//---------------------------------------------------------------------------
static void resetVoice(LxKickEngine* e)
{
	initDrumVoice(&e->voice);
	lfo_init(&e->lfo);
	setOnePoleValue(&e->voice.FaderVolumeFilter, 1.0);
	e->decimationRate = 1.f;
	e->decimationCnt = 0.f;
	e->decimationSample = 0;
	e->lastVelocity = 1.f;
	applyAll(e, 1, 0);
	setOnePoleValue(&e->voice.MixerPageFilter[0], e->voice.vol);
	setOnePoleValue(&e->voice.distortion.DriveParamFilter, e->voice.distortion.shape);
	calcBlockLength(e);
	e->blockFill = 0;
	e->blockPos = 0;
}
//---------------------------------------------------------------------------
void lxk_init(LxKickEngine* e, float sampleRate)
{
	memset(e, 0, sizeof(*e));
	e->ctx.sampleRate = sampleRate > 1000.f ? sampleRate : 44100.f;
	e->ctx.rateRatio = LXR_NATIVE_FS / e->ctx.sampleRate;
	e->ctx.bpm = 120.f;
	e->ctx.rng = 0x1234567u;
	for(int i=0;i<KP_NUM;i++) e->base[i] = lxk_params[i].defRaw;
	for(int l=0;l<LXK_NUM_LOCKS;l++) e->lockTarget[l] = 0;
	ENTER(e);
	resetVoice(e);
	LEAVE(e);
}
//---------------------------------------------------------------------------
void lxk_setSampleRate(LxKickEngine* e, float sampleRate)
{
	if(sampleRate <= 1000.f || sampleRate == e->ctx.sampleRate) return;
	e->ctx.sampleRate = sampleRate;
	e->ctx.rateRatio = LXR_NATIVE_FS / sampleRate;
	ENTER(e);
	resetVoice(e);
	LEAVE(e);
}
//---------------------------------------------------------------------------
void lxk_setTempo(LxKickEngine* e, float bpm)
{
	if(bpm < 1.f) bpm = 1.f;
	if(bpm > 999.f) bpm = 999.f;
	if(bpm == e->ctx.bpm) return;
	e->ctx.bpm = bpm;
	ENTER(e);
	lfo_recalc(&e->lfo);
	LEAVE(e);
}
//---------------------------------------------------------------------------
void lxk_setParam(LxKickEngine* e, int id, int raw)
{
	if(id < 0 || id >= KP_NUM) return;
	if(raw < 0) raw = 0;
	if(raw > lxk_params[id].maxRaw) raw = lxk_params[id].maxRaw;
	e->base[id] = (uint8_t)raw;
	/* applied at the start of the next block, like the firmware which
	   restores the modulation targets every block */
}
//---------------------------------------------------------------------------
int lxk_getParam(const LxKickEngine* e, int id)
{
	if(id < 0 || id >= KP_NUM) return 0;
	return e->base[id];
}
//---------------------------------------------------------------------------
void lxk_clearLocks(LxKickEngine* e)
{
	for(int l=0;l<LXK_NUM_LOCKS;l++) e->lockTarget[l] = 0;
}
//---------------------------------------------------------------------------
void lxk_trigger(LxKickEngine* e, uint8_t velocity, uint8_t note,
                 const uint8_t* lockTargets, const uint8_t* lockValues)
{
	ENTER(e);
	if(velocity > 127) velocity = 127;
	if(note > 127) note = 127;

	/* seq_parseAutomationNodes(): the step's parameter locks replace the
	   previous ones before the voice is triggered */
	if(lockTargets && lockValues)
	{
		for(int l=0;l<LXK_NUM_LOCKS;l++)
		{
			e->lockTarget[l] = lockTargets[l] < LXK_NUM_TARGETS ? lockTargets[l] : 0;
			e->lockValue[l] = lockValues[l];
		}
	}

	/* lfo_retrigger(): retrigger 1 = voice 1 */
	if(e->lfo.retrigger == 1)
		e->lfo.phase = e->lfo.phaseOffset;

	/* modNode_updateValue(&velocityModulators[0], vol/127.f) */
	e->lastVelocity = velocity/127.f;
	applyAll(e, 0, 0);

	Drum_trigger(&e->voice, velocity, note);

	/* start a fresh block with the hit, so it is sample accurate */
	e->blockPos = e->blockFill;
	LEAVE(e);
}
//---------------------------------------------------------------------------
void lxk_render(LxKickEngine* e, float* outL, float* outR, uint32_t frames)
{
	ENTER(e);
	const float panL = e->voice.triggeredPanL * (1.f/32768.f);
	const float panR = e->voice.triggeredPanR * (1.f/32768.f);
	uint32_t done = 0;
	while(done < frames)
	{
		if(e->blockPos >= e->blockFill)
			runBlock(e);
		uint32_t n = e->blockFill - e->blockPos;
		if(n > frames - done) n = frames - done;
		const int16_t* src = &e->block[e->blockPos];
		for(uint32_t i=0;i<n;i++)
		{
			outL[done+i] = src[i] * panL;
			outR[done+i] = src[i] * panR;
		}
		e->blockPos += (uint16_t)n;
		done += n;
	}
	LEAVE(e);
}
//---------------------------------------------------------------------------
int lxk_isActive(const LxKickEngine* e)
{
	return e->voice.oscVolEg.state != EG_STOPPED || e->voice.ampFilterInput > 0.0;
}
