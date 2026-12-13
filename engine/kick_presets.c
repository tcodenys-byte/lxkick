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
