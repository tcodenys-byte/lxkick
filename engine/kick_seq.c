/*
 * kick_seq.c - one track of the LXR step sequencer
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 *
 * Ported from the LXR firmware sequencer (sequencer.c), Copyright (C)
 * 2012-2026 Erica Synths: step probability, flams (x2..x8 inside a step),
 * micro timing shift (-7..+7 of 24 pulses, three pulses per unit) and the
 * pulse by pulse playback of seq_processFlam(). Clock, swing and host sync
 * are done by the plugin.
 *
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "kick_seq.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum { STEP_PREV, STEP_CURRENT, STEP_NEXT } StepPosition;

//------------------------------------------------------------------------------
static uint8_t seqRng(LxkSeq* s)
{
	uint32_t x = s->rng ? s->rng : 0x6D2B79F5u;
	x ^= x << 13; x ^= x >> 17; x ^= x << 5;
	s->rng = x;
	return (uint8_t)(x % 100 + 1); //value between 1 and 100
}
//------------------------------------------------------------------------------
void lxkseq_initStep(LxkStep* st)
{
	/* seq_resetNote() */
	memset(st, 0, sizeof(*st));
	st->volume = 127;
	st->prob   = 100;
	st->note   = LXK_DEFAULT_NOTE;
	st->flam   = 0;
	st->shift  = LXK_SHIFT_CENTER;
}
//------------------------------------------------------------------------------
void lxkseq_initPattern(LxkPattern* p)
{
	for(int i=0;i<LXK_SEQ_STEPS;i++)
	{
		lxkseq_initStep(&p->steps[i]);
		p->steps[i].active = (i % 4) == 0;
	}
	p->length = 16;
}
//------------------------------------------------------------------------------
void lxkseq_init(LxkSeq* s)
{
	memset(s, 0, sizeof(*s));
	lxkseq_initPattern(&s->pattern);
	s->stepIndex = -1;
	s->rng = 0x2545F491u;
}
//------------------------------------------------------------------------------
static int trackLength(const LxkSeq* s)
{
	int l = s->pattern.length;
	return (l < 1 || l > LXK_SEQ_STEPS) ? 16 : l;
}
//------------------------------------------------------------------------------
void lxkseq_locate(LxkSeq* s, int stepIndex)
{
	s->stepIndex = stepIndex;
	s->rnd.prev = seqRng(s);
	s->rnd.current = seqRng(s);
	s->rnd.next = seqRng(s);
	s->chokeCurrent = s->chokeNext = 0;
}
//------------------------------------------------------------------------------
void lxkseq_enterStep(LxkSeq* s, int stepIndex)
{
	s->stepIndex = stepIndex;
	//every step gets a random value
	s->rnd.prev = s->rnd.current;
	s->rnd.current = s->rnd.next;
	s->rnd.next = seqRng(s);
}
//------------------------------------------------------------------------------
static int8_t getShiftValue(uint8_t in)
{
	/* [0:14] => -7..+7 */
	if(in > 14) return 0;
	return (int8_t)in - 7;
}
//------------------------------------------------------------------------------
static uint32_t flamIdxToPattern(uint8_t flamIdx)
{
	switch(flamIdx)
	{
	default:
	case 0: return 0x800000 /* 0b100000000000000000000000 */; //off
	case 1: return 0x800800 /* 0b100000000000100000000000 */; //x2
	case 2: return 0x808080 /* 0b100000001000000010000000 */; //x3
	case 3: return 0x820820 /* 0b100000100000100000100000 */; //x4
	case 4: return 0x888888 /* 0b100010001000100010001000 */; //x6
	case 5: return 0x924924 /* 0b100100100100100100100100 */; //x8
	}
}
//------------------------------------------------------------------------------
//return the 24 pulse pattern of a step as seen from the current step
static uint32_t getShiftFlamPattern(const LxkSeq* s, uint8_t step, StepPosition stepPos)
{
	const LxkStep* st = &s->pattern.steps[step];
	uint8_t currentStepActive = st->active;
	if(!currentStepActive) return 0;

	int8_t shiftCurrentStep = getShiftValue(st->shift);

	//check probability
	switch(stepPos)
	{
	case STEP_PREV:
		if( s->rnd.prev > st->prob ) currentStepActive = 0;
		break;
	default:
	case STEP_CURRENT:
		if( s->rnd.current > st->prob ) currentStepActive = 0;
		break;
	case STEP_NEXT:
		if( s->rnd.next > st->prob ) currentStepActive = 0;
		break;
	}
	if(!currentStepActive) return 0;

	//add step pattern for active steps
	const uint32_t stepPattern = flamIdxToPattern(st->flam);

	//we have 24 pulses per step (96ppq) but only 8 possible shift values (0-7)
	shiftCurrentStep *= 3;

	if(shiftCurrentStep == 0)
	{
		return stepPos == STEP_CURRENT ? (stepPattern & 0xFFFFFF) : 0;
	}
	else if(shiftCurrentStep > 0)
	{
		switch(stepPos)
		{
			case STEP_PREV:
				//data from prev step is shifted forward to this one
				return (stepPattern << (24-shiftCurrentStep)) & 0xFFFFFF;
			default:
			case STEP_CURRENT:
				//data is shifted forward, but a rest remains in this step
				return (stepPattern >> shiftCurrentStep) & 0xFFFFFF;
			case STEP_NEXT:
				return 0;	//nothing from next step is shifted backwards to this one
		}
	}
	else
	{
		shiftCurrentStep = -shiftCurrentStep;
		switch(stepPos)
		{
			case STEP_PREV:
				return 0;
			default:
			case STEP_CURRENT:
				//data is shifted backwards, but a rest remains in this step
				return (stepPattern << shiftCurrentStep) & 0xFFFFFF;
			case STEP_NEXT:
				//data from next step is shifted backwards to this one
				return (stepPattern >> (24-shiftCurrentStep)) & 0xFFFFFF;
		}
	}
}
//------------------------------------------------------------------------------
void lxkseq_processPulse(LxkSeq* s, uint8_t idx, LxkSeqTriggerFn fn, void* user)
{
	if(s->stepIndex < 0 || idx >= LXK_PULSES_PER_STEP) return;

	if(idx==0)
	{
		s->chokeCurrent=0;
		s->chokeNext=0;
	}

	const int length = trackLength(s);
	const uint8_t currentStep = (uint8_t)(s->stepIndex % length);
	const uint8_t nextStep = (uint8_t)((currentStep+1)%length);
	const uint8_t prevStep = currentStep != 0 ? currentStep - 1 : (uint8_t)(length-1);

	/* we have 3 possible step sources:
	 * - flammed AND positive shifted notes from the previous step
	 * - current step data
	 * - negative shifted data from the next step
	 */
	const uint32_t currentStepPattern = getShiftFlamPattern(s, currentStep, STEP_CURRENT);
	const uint32_t nextStepPattern    = getShiftFlamPattern(s, nextStep, STEP_NEXT);
	const uint32_t prevStepPattern    = getShiftFlamPattern(s, prevStep, STEP_PREV);

	//calc priority (next > current > prev)
	const uint8_t prevActive    = (prevStepPattern    & (1UL<<(23-idx)) ) != 0;
	const uint8_t currentActive = (currentStepPattern & (1UL<<(23-idx)) ) != 0;
	const uint8_t nextActive    = (nextStepPattern    & (1UL<<(23-idx)) ) != 0;

	/* The firmware takes the parameter locks of the current step even when a
	   shifted note of the next or previous step plays. lxkick uses the locks
	   of the step that plays. */
	if(nextActive)
	{
		s->chokeNext = 1;
		const LxkStep* st = &s->pattern.steps[nextStep];
		fn(user, st->volume & 0x7f, st->note, st);
	}
	else if(currentActive && (s->chokeNext == 0))
	{
		s->chokeCurrent = 1;
		const LxkStep* st = &s->pattern.steps[currentStep];
		fn(user, st->volume & 0x7f, st->note, st);
	}
	else if(prevActive && (s->chokeNext == 0) && (s->chokeCurrent == 0))
	{
		const LxkStep* st = &s->pattern.steps[prevStep];
		fn(user, st->volume & 0x7f, st->note, st);
	}
}
//------------------------------------------------------------------------------
void lxkseq_euclid(LxkPattern* p, int length, int hits, int rotate)
{
	if(length < 1) length = 1;
	if(length > LXK_SEQ_STEPS) length = LXK_SEQ_STEPS;
	if(hits < 0) hits = 0;
	if(hits > length) hits = length;
	rotate %= length;
	if(rotate < 0) rotate += length;
	for(int i=0;i<length;i++)
	{
		/* step i of the unrotated pattern is a hit when the running sum
		   i*hits crosses a multiple of length (Bresenham), first hit on 0 */
		const int src = (i - rotate + length) % length;
		p->steps[i].active = ((src * hits) % length) < hits;
	}
}
//------------------------------------------------------------------------------
int lxkseq_serialize(const LxkPattern* p, char* buf, int bufSize)
{
	int n = snprintf(buf, bufSize, "lxk1;%d;", p->length);
	for(int i=0;i<LXK_SEQ_STEPS && n < bufSize;i++)
	{
		const LxkStep* s = &p->steps[i];
		n += snprintf(buf+n, bufSize-n, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d;",
		              s->active?1:0, s->volume, s->prob, s->note, s->flam, s->shift,
		              s->lockTarget[0], s->lockValue[0], s->lockTarget[1], s->lockValue[1]);
	}
	return n < bufSize ? n : -1;
}
//------------------------------------------------------------------------------
static int clampi(long v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : (int)v); }

int lxkseq_deserialize(LxkPattern* p, const char* text)
{
	if(!text || strncmp(text, "lxk1;", 5) != 0) return 0;
	LxkPattern tmp;
	lxkseq_initPattern(&tmp);
	const char* c = text + 5;
	char* end;
	long len = strtol(c, &end, 10);
	if(end == c || *end != ';') return 0;
	tmp.length = (uint8_t)clampi(len, 1, LXK_SEQ_STEPS);
	c = end + 1;
	for(int i=0;i<LXK_SEQ_STEPS && *c;i++)
	{
		long v[10];
		for(int k=0;k<10;k++)
		{
			v[k] = strtol(c, &end, 10);
			if(end == c) return 0;
			c = end;
			if(*c == ',' || *c == ';') c++;
		}
		LxkStep* s = &tmp.steps[i];
		s->active = v[0] != 0;
		s->volume = (uint8_t)clampi(v[1], 0, 127);
		s->prob   = (uint8_t)clampi(v[2], 1, 100);
		s->note   = (uint8_t)clampi(v[3], 0, 127);
		s->flam   = (uint8_t)clampi(v[4], 0, 5);
		s->shift  = (uint8_t)clampi(v[5], 0, 14);
		s->lockTarget[0] = (uint8_t)clampi(v[6], 0, 255);
		s->lockValue[0]  = (uint8_t)clampi(v[7], 0, 127);
		s->lockTarget[1] = (uint8_t)clampi(v[8], 0, 255);
		s->lockValue[1]  = (uint8_t)clampi(v[9], 0, 127);
	}
	*p = tmp;
	return 1;
}
