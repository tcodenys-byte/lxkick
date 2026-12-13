/*
 * kick_params.h - the sound parameters of the LXR kick (drum voice 1)
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * Parameter set, value ranges, names and defaults follow the LXR firmware
 * (menuPages.h, menu.c, MenuText.h, Cc2Text.c and the init kit in initKit.c),
 * Copyright (C) 2012-2026 Erica Synths.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef KICK_PARAMS_H_
#define KICK_PARAMS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Order = the LXR menu pages of voice 1: OSC, AMP EG, MOD/VELO, FM,
   TRANSIENT, FILTER, LFO, MIX */
typedef enum
{
	KP_COARSE,
	KP_FINE,
	KP_OSC_WAVE,
	KP_PWM,

	KP_ATTACK,
	KP_DECAY,
	KP_AMP_SLOPE,

	KP_PITCH_DECAY,
	KP_PITCH_SLOPE,
	KP_MOD_AMOUNT,
	KP_VEL_DEST,
	KP_VEL_AMOUNT,
	KP_VEL_VOL,

	KP_FM_AMOUNT,
	KP_FM_FREQ,
	KP_MOD_WAVE,
	KP_FM_MODE,

	KP_TRANS_WAVE,
	KP_TRANS_VOL,
	KP_TRANS_FREQ,

	KP_FILTER_FREQ,
	KP_FILTER_RESO,
	KP_FILTER_TYPE,
	KP_FILTER_DRIVE,

	KP_LFO_FREQ,
	KP_LFO_SYNC,
	KP_LFO_AMOUNT,
	KP_LFO_WAVE,
	KP_LFO_RETRIG,
	KP_LFO_OFFSET,
	KP_LFO_TARGET,

	KP_VOLUME,
	KP_PAN,
	KP_DECIMATION,
	KP_DRIVE,

	KP_NUM
} LxkParamId;

typedef enum
{
	LXK_T_0B127,   /* 0..127                                  */
	LXK_T_PM63,    /* raw 0..127 shown as -63..64             */
	LXK_T_MENU,    /* raw 0..maxRaw, shown with menu names    */
	LXK_T_TARGET   /* modulation target (index into lxk_targets) */
} LxkParamType;

typedef struct
{
	const char*  symbol;    /* stable id for hosts/presets */
	const char*  name;      /* long name                   */
	const char*  label;     /* short name for the panel    */
	uint8_t      type;      /* LxkParamType                */
	uint8_t      maxRaw;    /* highest raw value           */
	uint8_t      defRaw;    /* default (LXR init kit)      */
	uint8_t      section;   /* LxkSection                  */
	const char* const* menu;/* names for LXK_T_MENU        */
} LxkParamInfo;

typedef enum
{
	LXK_SEC_OSC, LXK_SEC_AMP, LXK_SEC_MOD, LXK_SEC_FM,
	LXK_SEC_TRANS, LXK_SEC_FILTER, LXK_SEC_LFO, LXK_SEC_MIX,
	LXK_NUM_SECTIONS
} LxkSection;

extern const LxkParamInfo lxk_params[KP_NUM];
extern const char* const lxk_sectionNames[LXK_NUM_SECTIONS];

/* Modulation / parameter lock targets: index 0 = none */
#define LXK_NUM_TARGETS 34
extern const int8_t lxk_targets[LXK_NUM_TARGETS];   /* target index -> LxkParamId (-1 = none) */
const char* lxk_targetName(int targetIdx);

/* text for a raw value, e.g. "-32", "Sin", "1/16" */
void lxk_formatValue(int paramId, int raw, char* buf, int bufSize);

#ifdef __cplusplus
}
#endif

#endif /* KICK_PARAMS_H_ */
