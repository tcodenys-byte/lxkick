/*
 * lxr_port.h
 *
 * Portability layer for running the LXR kick voice outside the STM32F765.
 * It replaces the STM32 HAL header, Soundengine/config.h, globals.h and
 * datatypes.h of the original firmware.
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * Based on the LXR firmware, Copyright (C) 2012-2026 Erica Synths.
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * lxkick is not affiliated with or endorsed by Erica Synths.
 */
#ifndef LXR_PORT_H_
#define LXR_PORT_H_

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ---- memory placement attributes of the firmware: meaningless here ---- */
#define IN_ITCM_RAM
#define INDTCM
#define INDTCMZ

#ifndef true
#define true 1
#endif
#ifndef false
#define false 0
#endif

/* ---- settings copied from Soundengine/config.h (firmware values) ---- */
#define USE_BIG_SAMPLE_BUFFER 1
#define SMOOTH_MIXER_VOL_PAN_DRIVE 1
#define UNIT_GAIN_DRIVE 0
#define USE_FILTER_DRIVE 0
#define AMP_EG_SYNC 0
#define ENABLE_MIX_OSC 1
#define ENABLE_DRUM_SVF 1
#define PITCH_AMOUNT_FACTOR 32
#define INTERPOLATE_OSC 1
#define INTERPOLATE_FM_OSC 1
#define FILTER_SHAPER -0.9f

/* The firmware renders 64-sample blocks at its real codec rate of 44140 Hz
   (see REAL_FS in config.h). Envelopes, LFOs and parameter updates run once
   per block, so their timing is defined in blocks. lxkick keeps the block
   *duration* of the hardware at any host sample rate. */
#define LXR_NATIVE_FS      44140.f
#define OUTPUT_DMA_SIZE    64
#define LXR_BLOCK_RATE     (LXR_NATIVE_FS / (float)OUTPUT_DMA_SIZE)
#define LXR_MAX_BLOCK      1024

/* Per-thread render context. Every public lxkick engine call sets it on entry
   so several plugin instances can run in one process. */
typedef struct LxrContext
{
	float sampleRate;   /**< host sample rate in Hz                          */
	float rateRatio;    /**< LXR_NATIVE_FS / sampleRate                       */
	float bpm;          /**< tempo for LFO sync                               */
	uint32_t rng;       /**< xorshift state replacing the STM32 hardware RNG  */
} LxrContext;

#if defined(__cplusplus)
extern thread_local LxrContext lxr_ctx;
#else
extern _Thread_local LxrContext lxr_ctx;
#endif

#define REAL_FS   (lxr_ctx.sampleRate)
#define REAL_FS2  (REAL_FS/2.f)

/* ---- STM32 hardware random number generator ---- */
static inline uint32_t GetRngValue(void)
{
	uint32_t x = lxr_ctx.rng;
	if(x == 0) x = 0x9E3779B9u;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	lxr_ctx.rng = x;
	return x;
}

/* ---- Cortex-M intrinsics used by the DSP code ---- */
static inline int32_t __SSAT(int32_t val, uint32_t bits)
{
	const int32_t max = (int32_t)((1u << (bits - 1)) - 1);
	const int32_t min = -max - 1;
	return val > max ? max : (val < min ? min : val);
}

static inline int16_t lxr_sat16(int32_t v)
{
	return (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
}

/* QADD16/QSUB16 on a single halfword: the firmware only ever uses the lower
   lane of the result when it passes int16_t operands. */
static inline int16_t __QADD16(int16_t a, int16_t b) { return lxr_sat16((int32_t)a + b); }
static inline int16_t __QSUB16(int16_t a, int16_t b) { return lxr_sat16((int32_t)a - b); }

/* ARM CLZ returns 32 for 0; __builtin_clz(0) is undefined. */
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
static inline uint32_t __CLZ(uint32_t v) { unsigned long i; return _BitScanReverse(&i, v) ? 31u - (uint32_t)i : 32u; }
#else
static inline uint32_t __CLZ(uint32_t v) { return v ? (uint32_t)__builtin_clz(v) : 32u; }
#endif

/* On the Cortex-M7 a float to unsigned conversion (VCVT.U32.F32) saturates:
   negative values give 0 and values above 2^32-1 give 0xFFFFFFFF. On x86 the
   same C cast is undefined and wraps, which changes the sound of FM and of
   high oscillator frequencies. Every float -> uint32_t conversion in the
   ported code goes through this helper to keep the hardware behaviour. */
static inline uint32_t lxr_f2u32(float x)
{
	if(!(x > 0.f)) return 0u;               /* also catches NaN */
	if(x >= 4294967295.f) return 0xFFFFFFFFu;
	return (uint32_t)x;
}
static inline uint32_t lxr_d2u32(double x)
{
	if(!(x > 0.0)) return 0u;
	if(x >= 4294967295.0) return 0xFFFFFFFFu;
	return (uint32_t)x;
}

/* float -> int16 store as done by the firmware: VCVT.S32.F32 (saturating to
   int32) followed by a halfword store (keeps the low 16 bits). */
static inline int16_t lxr_f2s16(float x)
{
	int32_t v;
	if(x != x) v = 0;
	else if(x >= 2147483647.f) v = 2147483647;
	else if(x <= -2147483648.f) v = (-2147483647 - 1);
	else v = (int32_t)x;
	return (int16_t)(uint16_t)(uint32_t)v;
}

#ifdef __cplusplus
}
#endif

#endif /* LXR_PORT_H_ */
