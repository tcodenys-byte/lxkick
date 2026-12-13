/*
 * kick_presets.c - factory presets of lxkick
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * Each preset lists the parameters that differ from the defaults (the LXR
 * init kit). Raw values: Coarse/Fine/FM Freq/Pan are 63 = centre.
 */
#include "kick_presets.h"
#include <string.h>

#define END {-1,0}

const LxkPreset lxk_factoryPresets[] =
{
	{ "Init Kit", { END } },
	{ "Deep 808", { {KP_COARSE,27},{KP_DECAY,52},{KP_AMP_SLOPE,82},{KP_PITCH_DECAY,30},{KP_PITCH_SLOPE,30},
	                {KP_MOD_AMOUNT,40},{KP_DRIVE,30}, END } },
	{ "Punchy",   { {KP_COARSE,33},{KP_DECAY,28},{KP_AMP_SLOPE,40},{KP_PITCH_DECAY,18},{KP_MOD_AMOUNT,60},
	                {KP_TRANS_WAVE,2},{KP_TRANS_VOL,90},{KP_TRANS_FREQ,50},{KP_DRIVE,80}, END } },
	{ "Tight Click", { {KP_COARSE,36},{KP_DECAY,14},{KP_PITCH_DECAY,10},{KP_MOD_AMOUNT,70},
	                {KP_TRANS_WAVE,3},{KP_TRANS_VOL,110},{KP_TRANS_FREQ,70},{KP_DRIVE,60}, END } },
	{ "Boom",     { {KP_COARSE,24},{KP_DECAY,50},{KP_AMP_SLOPE,90},{KP_PITCH_DECAY,45},{KP_MOD_AMOUNT,35},
	                {KP_FILTER_FREQ,90},{KP_DRIVE,20}, END } },
	{ "FM Thump", { {KP_COARSE,31},{KP_DECAY,30},{KP_PITCH_DECAY,25},{KP_MOD_AMOUNT,50},
	                {KP_FM_AMOUNT,60},{KP_FM_FREQ,55},{KP_DRIVE,50}, END } },
	{ "Distorted",{ {KP_COARSE,31},{KP_DECAY,32},{KP_DRIVE,120},{KP_FILTER_FREQ,100},{KP_FILTER_RESO,40},
	                {KP_FILTER_DRIVE,80},{KP_TRANS_WAVE,5},{KP_TRANS_VOL,70},{KP_TRANS_FREQ,40}, END } },
	{ "Lo-Fi",    { {KP_OSC_WAVE,1},{KP_DECAY,35},{KP_DECIMATION,50},{KP_DRIVE,90}, END } },
	{ "Snap",     { {KP_COARSE,33},{KP_DECAY,22},{KP_TRANS_WAVE,0},{KP_TRANS_VOL,120},{KP_TRANS_FREQ,100}, END } },
	{ "Tom-ish",  { {KP_COARSE,40},{KP_DECAY,34},{KP_PITCH_DECAY,35},{KP_MOD_AMOUNT,30},
	                {KP_FILTER_FREQ,100},{KP_FILTER_RESO,60}, END } },
	{ "Wobble",   { {KP_DECAY,36},{KP_LFO_TARGET,2},{KP_LFO_AMOUNT,40},{KP_LFO_FREQ,50},{KP_LFO_SYNC,10},
	                {KP_LFO_RETRIG,1}, END } },
	{ "Hard Techno", { {KP_COARSE,31},{KP_DECAY,36},{KP_AMP_SLOPE,60},{KP_PITCH_DECAY,20},{KP_MOD_AMOUNT,55},
	                {KP_FILTER_TYPE,6},{KP_FILTER_FREQ,110},{KP_TRANS_WAVE,4},{KP_TRANS_VOL,80},{KP_DRIVE,110}, END } },
};

const int lxk_numFactoryPresets = (int)(sizeof(lxk_factoryPresets)/sizeof(lxk_factoryPresets[0]));

void lxk_presetValues(int index, uint8_t raw[KP_NUM])
{
	for(int i=0;i<KP_NUM;i++) raw[i] = lxk_params[i].defRaw;
	if(index < 0 || index >= lxk_numFactoryPresets) return;
	const LxkPreset* p = &lxk_factoryPresets[index];
	for(int k=0;k<KP_NUM && p->values[k][0] >= 0;k++)
	{
		const int id = p->values[k][0];
		int v = p->values[k][1];
		if(v > lxk_params[id].maxRaw) v = lxk_params[id].maxRaw;
		raw[id] = (uint8_t)v;
	}
}

/* LXR kit files (presetManager.c): 8 bytes name, then byte 8+n = parameter n
   of enum ParamEnums (Parameters.h). The numbers below are the voice 1
   parameters. */
static const struct { int16_t id; int16_t par; } lxrKick[] =
{
	{KP_COARSE,8},{KP_FINE,9},{KP_OSC_WAVE,1},{KP_PWM,228},
	{KP_ATTACK,49},{KP_DECAY,50},{KP_AMP_SLOPE,62},
	{KP_PITCH_DECAY,70},{KP_PITCH_SLOPE,78},{KP_MOD_AMOUNT,74},{KP_VEL_DEST,149},{KP_VEL_AMOUNT,143},{KP_VEL_VOL,137},
	{KP_FM_AMOUNT,82},{KP_FM_FREQ,83},{KP_MOD_WAVE,20},{KP_FM_MODE,134},
	{KP_TRANS_WAVE,203},{KP_TRANS_VOL,197},{KP_TRANS_FREQ,209},
	{KP_FILTER_FREQ,37},{KP_FILTER_RESO,43},{KP_FILTER_TYPE,191},{KP_FILTER_DRIVE,128},
	{KP_LFO_FREQ,115},{KP_LFO_SYNC,179},{KP_LFO_AMOUNT,121},{KP_LFO_WAVE,155},{KP_LFO_RETRIG,173},{KP_LFO_OFFSET,185},{KP_LFO_TARGET,167},
	{KP_VOLUME,88},{KP_PAN,94},{KP_DECIMATION,108},{KP_DRIVE,102},
};

/* modTargets[] index of the firmware (Cc2Text.c, voice 1 = 2..39) -> lxkick target */
static uint8_t lxrTarget(int t)
{
	if(t >= 2 && t <= 11)  return (uint8_t)(t - 1);   /* Coarse .. P.Amt */
	if(t >= 13 && t <= 35) return (uint8_t)(t - 2);   /* V.Amt .. Drive  */
	return 0;                                         /* other voices, FX, none */
}

int lxk_importLxrKit(const uint8_t* data, int size, uint8_t raw[KP_NUM], char* name)
{
	if(!data || size < 8 + 230) return 0;
	memcpy(name, data, 8);
	name[8] = 0;
	for(int i=0;i<KP_NUM;i++) raw[i] = lxk_params[i].defRaw;
	for(unsigned k=0;k<sizeof(lxrKick)/sizeof(lxrKick[0]);k++)
	{
		const int id = lxrKick[k].id;
		const int off = 8 + lxrKick[k].par;
		int v = off < size ? data[off] : 0;
		switch(id)
		{
		case KP_VEL_DEST:
		case KP_LFO_TARGET: v = lxrTarget(v); break;
		case KP_LFO_RETRIG: v = (v == 1); break;      /* retriggered by voice 1 */
		case KP_VEL_VOL:
		case KP_FM_MODE:    v = (v != 0); break;
		default: if(v > lxk_params[id].maxRaw) v = lxk_params[id].maxRaw; break;
		}
		raw[id] = (uint8_t)v;
	}
	return 1;
}
