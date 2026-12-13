/*
 * kick_params.c - parameter table of the LXR kick voice
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * Names, ranges and defaults from the LXR firmware, Copyright (C) 2012-2026
 * Erica Synths.
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "kick_params.h"
#include <stdio.h>
#include <string.h>

static const char* const menuWave[]   = { "Sin","Tri","Saw","Rec","Noi","PWM", 0 };
static const char* const menuMixFm[]  = { "FM","Mix", 0 };
static const char* const menuTrans[]  = { "Snp","Ofs","Clk","Ck2","Tik","Kik","Rim","Drp","Hat","Clp","Kk2","Snr","Tom","Sp2", 0 };
static const char* const menuFilter[] = { "LP","HP","BP","UBP","Nch","Pek","LP2","off", 0 };
static const char* const menuSync[]   = { "off","4/1","2/1","1/1","1/2","1/3","1/4","1/6","1/8","1/12","1/16","1/32", 0 };
static const char* const menuLfoWave[]= { "sin","tri","sup","sdn","sqr","rnd","xup","xdn", 0 };
static const char* const menuRetrig[] = { "off","on", 0 };
static const char* const menuOnOff[]  = { "off","on", 0 };

const char* const lxk_sectionNames[LXK_NUM_SECTIONS] =
{
	"OSC", "AMP EG", "PITCH / VELO", "FM", "TRANSIENT", "FILTER", "LFO", "MIX"
};

/* defaults: LXR init kit (initKit.c), except Vel>Vol which is on so step and
   MIDI velocities are heard out of the box */
const LxkParamInfo lxk_params[KP_NUM] =
{
	/* symbol          name                     label      type          max def section */
	{ "coarse",        "Coarse",                "Coarse",  LXK_T_PM63,   127, 31, LXK_SEC_OSC,    0 },
	{ "fine",          "Fine",                  "Fine",    LXK_T_PM63,   127, 63, LXK_SEC_OSC,    0 },
	{ "osc_wave",      "Osc Waveform",          "Wave",    LXK_T_MENU,     5,  0, LXK_SEC_OSC,    menuWave },
	{ "pwm",           "PWM",                   "PWM",     LXK_T_0B127,  127,  0, LXK_SEC_OSC,    0 },

	{ "attack",        "Amp Attack",            "Attack",  LXK_T_0B127,  127,  0, LXK_SEC_AMP,    0 },
	{ "decay",         "Amp Decay",             "Decay",   LXK_T_0B127,  127, 21, LXK_SEC_AMP,    0 },
	{ "amp_slope",     "Amp EG Slope",          "Slope",   LXK_T_0B127,  127, 46, LXK_SEC_AMP,    0 },

	{ "pitch_decay",   "Pitch Decay",           "P.Decay", LXK_T_0B127,  127, 26, LXK_SEC_MOD,    0 },
	{ "pitch_slope",   "Pitch EG Slope",        "P.Slope", LXK_T_0B127,  127, 22, LXK_SEC_MOD,    0 },
	{ "mod_amount",    "Pitch Mod Amount",      "P.Amt",   LXK_T_0B127,  127, 44, LXK_SEC_MOD,    0 },
	{ "vel_dest",      "Velocity Destination",  "V.Dest",  LXK_T_TARGET, LXK_NUM_TARGETS-1, 0, LXK_SEC_MOD, 0 },
	{ "vel_amount",    "Velocity Mod Amount",   "V.Amt",   LXK_T_0B127,  127,  0, LXK_SEC_MOD,    0 },
	{ "vel_vol",       "Velocity to Volume",    "V>Vol",   LXK_T_MENU,     1,  1, LXK_SEC_MOD,    menuOnOff },

	{ "fm_amount",     "FM Amount",             "Amount",  LXK_T_0B127,  127,  0, LXK_SEC_FM,     0 },
	{ "fm_freq",       "FM Frequency",          "Freq",    LXK_T_PM63,   127,  0, LXK_SEC_FM,     0 },
	{ "mod_wave",      "Mod Osc Waveform",      "Wave",    LXK_T_MENU,     5,  0, LXK_SEC_FM,     menuWave },
	{ "fm_mode",       "FM / Mix Mode",         "Mode",    LXK_T_MENU,     1,  0, LXK_SEC_FM,     menuMixFm },

	{ "trans_wave",    "Transient Waveform",    "Wave",    LXK_T_MENU,    13,  0, LXK_SEC_TRANS,  menuTrans },
	{ "trans_vol",     "Transient Volume",      "Volume",  LXK_T_0B127,  127,  0, LXK_SEC_TRANS,  0 },
	{ "trans_freq",    "Transient Frequency",   "Freq",    LXK_T_0B127,  127,  0, LXK_SEC_TRANS,  0 },

	{ "filter_freq",   "Filter Frequency",      "Freq",    LXK_T_0B127,  127,127, LXK_SEC_FILTER, 0 },
	{ "filter_reso",   "Filter Resonance",      "Reso",    LXK_T_0B127,  127,  0, LXK_SEC_FILTER, 0 },
	{ "filter_type",   "Filter Type",           "Type",    LXK_T_MENU,     7,  0, LXK_SEC_FILTER, menuFilter },
	{ "filter_drive",  "Filter Drive",          "Drive",   LXK_T_0B127,  127,  0, LXK_SEC_FILTER, 0 },

	{ "lfo_freq",      "LFO Frequency",         "Freq",    LXK_T_0B127,  127,  0, LXK_SEC_LFO,    0 },
	{ "lfo_sync",      "LFO Sync",              "Sync",    LXK_T_MENU,    11,  0, LXK_SEC_LFO,    menuSync },
	{ "lfo_amount",    "LFO Amount",            "Amount",  LXK_T_0B127,  127,  0, LXK_SEC_LFO,    0 },
	{ "lfo_wave",      "LFO Waveform",          "Wave",    LXK_T_MENU,     7,  0, LXK_SEC_LFO,    menuLfoWave },
	{ "lfo_retrig",    "LFO Retrigger",         "Retrig",  LXK_T_MENU,     1,  0, LXK_SEC_LFO,    menuRetrig },
	{ "lfo_offset",    "LFO Phase Offset",      "Offset",  LXK_T_0B127,  127,  0, LXK_SEC_LFO,    0 },
	{ "lfo_target",    "LFO Destination",       "Dest",    LXK_T_TARGET, LXK_NUM_TARGETS-1, 0, LXK_SEC_LFO, 0 },

	{ "volume",        "Volume",                "Volume",  LXK_T_0B127,  127,127, LXK_SEC_MIX,    0 },
	{ "pan",           "Pan",                   "Pan",     LXK_T_PM63,   127, 63, LXK_SEC_MIX,    0 },
	{ "sample_rate",   "Sample Rate Reduction", "S.Rate",  LXK_T_0B127,  127,127, LXK_SEC_MIX,    0 },
	{ "drive",         "Drive",                 "Drive",   LXK_T_0B127,  127, 63, LXK_SEC_MIX,    0 },
};

/* the voice-1 slice of modTargets[] in Cc2Text.c, without the two
   destination selectors and the global FX parameters */
const int8_t lxk_targets[LXK_NUM_TARGETS] =
{
	-1,
	KP_COARSE, KP_FINE, KP_OSC_WAVE, KP_PWM,
	KP_ATTACK, KP_DECAY, KP_AMP_SLOPE,
	KP_PITCH_DECAY, KP_PITCH_SLOPE, KP_MOD_AMOUNT, KP_VEL_AMOUNT, KP_VEL_VOL,
	KP_FM_AMOUNT, KP_FM_FREQ, KP_MOD_WAVE, KP_FM_MODE,
	KP_TRANS_WAVE, KP_TRANS_VOL, KP_TRANS_FREQ,
	KP_FILTER_FREQ, KP_FILTER_RESO, KP_FILTER_TYPE, KP_FILTER_DRIVE,
	KP_LFO_FREQ, KP_LFO_SYNC, KP_LFO_AMOUNT, KP_LFO_WAVE, KP_LFO_RETRIG, KP_LFO_OFFSET,
	KP_VOLUME, KP_PAN, KP_DECIMATION, KP_DRIVE,
};

static const char* const targetNames[LXK_NUM_TARGETS] =
{
	"off",
	"Coarse", "Fine", "Wave", "PWM",
	"Attack", "Decay", "A.Slope",
	"P.Decay", "P.Slope", "P.Amt", "V.Amt", "V>Vol",
	"FM Amt", "FM Frq", "M.Wave", "FM Mode",
	"T.Wave", "T.Vol", "T.Freq",
	"Cutoff", "Reso", "F.Type", "F.Drive",
	"L.Freq", "L.Sync", "L.Amt", "L.Wave", "L.Retr", "L.Offs",
	"Volume", "Pan", "S.Rate", "Drive",
};

const char* lxk_targetName(int targetIdx)
{
	if(targetIdx < 0 || targetIdx >= LXK_NUM_TARGETS) return "?";
	return targetNames[targetIdx];
}

void lxk_formatValue(int paramId, int raw, char* buf, int bufSize)
{
	if(paramId < 0 || paramId >= KP_NUM) { snprintf(buf,bufSize,"?"); return; }
	const LxkParamInfo* p = &lxk_params[paramId];
	if(raw < 0) raw = 0;
	if(raw > p->maxRaw) raw = p->maxRaw;
	switch(p->type)
	{
		case LXK_T_PM63:   snprintf(buf,bufSize,"%d", raw-63); break;
		case LXK_T_MENU:   snprintf(buf,bufSize,"%s", p->menu[raw]); break;
		case LXK_T_TARGET: snprintf(buf,bufSize,"%s", lxk_targetName(raw)); break;
		default:           snprintf(buf,bufSize,"%d", raw); break;
	}
}
