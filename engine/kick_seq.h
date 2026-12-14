/*
 * kick_seq.h - one track of the LXR step sequencer
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * Based on the LXR firmware sequencer (sequencer.c, SeqStep.h),
 * Copyright (C) 2012-2026 Erica Synths.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef KICK_SEQ_H_
#define KICK_SEQ_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LXK_SEQ_STEPS        64   /* NUM_STEPS: 4 bars of 16 steps */
#define LXK_PULSES_PER_STEP  24   /* 96 ppq internal clock */
#define LXK_DEFAULT_NOTE     60   /* SEQ_DEFAULT_NOTE */
#define LXK_SHIFT_CENTER     7    /* shift index 7 = no shift */

/* Step + StepTiming of the firmware for one step */
typedef struct
{
	uint8_t active;     /* main step on/off            */
	uint8_t volume;     /* 0..127 step velocity        */
	uint8_t prob;       /* 1..100 % probability        */
	uint8_t note;       /* 0..127 (60 = no transpose)  */
	uint8_t flam;       /* 0..5: off x2 x3 x4 x6 x8    */
	uint8_t shift;      /* 0..14: -7..+7 (7 = none)    */
	uint8_t lockTarget[2]; /* parameter lock targets (0 = none) */
	uint8_t lockValue[2];  /* raw values                 */
} LxkStep;

typedef struct
{
	LxkStep steps[LXK_SEQ_STEPS];
	uint8_t length;     /* 1..64 */
} LxkPattern;

typedef struct
{
	uint8_t prev, current, next;
} LxkRnd;

typedef void (*LxkSeqTriggerFn)(void* user, uint8_t velocity, uint8_t note, const LxkStep* step);

typedef struct
{
	LxkPattern pattern;
	int        stepIndex;      /* current step, -1 = not started */
	LxkRnd     rnd;
	uint8_t    chokeCurrent, chokeNext;
	uint32_t   rng;
} LxkSeq;

void lxkseq_initStep(LxkStep* s);
void lxkseq_initPattern(LxkPattern* p);          /* four on the floor, 16 steps */
void lxkseq_init(LxkSeq* s);

/** jump to a step without playing anything (start, locate, loop) */
void lxkseq_locate(LxkSeq* s, int stepIndex);

/** seq_nextStep() for the track: go to step stepIndex and roll the dice */
void lxkseq_enterStep(LxkSeq* s, int stepIndex);

/** seq_processFlam(): handle pulse idx (0..23) of the current step */
void lxkseq_processPulse(LxkSeq* s, uint8_t idx, LxkSeqTriggerFn fn, void* user);

/** Euclidean rhythm: spread hits as evenly as possible over the first
    length steps, rotated right by rotate steps. Only the on/off state of
    those steps changes. */
void lxkseq_euclid(LxkPattern* p, int length, int hits, int rotate);

/* pattern <-> text, for plugin state. Returns bytes written / 1 on success */
int  lxkseq_serialize(const LxkPattern* p, char* buf, int bufSize);
int  lxkseq_deserialize(LxkPattern* p, const char* text);

#ifdef __cplusplus
}
#endif

#endif /* KICK_SEQ_H_ */
