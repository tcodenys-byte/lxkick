/*
 * lxkick by byte - the kick voice and one sequencer lane of the LXR-02
 * firmware as a VST3 instrument.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 */
#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND           "byte"
#define DISTRHO_PLUGIN_NAME            "lxkick"
#define DISTRHO_PLUGIN_URI             "urn:byte:lxkick"
#define DISTRHO_PLUGIN_CLAP_ID         "byte.lxkick"

#define DISTRHO_PLUGIN_BRAND_ID        Byte
#define DISTRHO_PLUGIN_UNIQUE_ID       LxKk

#define DISTRHO_PLUGIN_HAS_UI          1
#define DISTRHO_PLUGIN_IS_RT_SAFE      1
#define DISTRHO_PLUGIN_IS_SYNTH        1
#define DISTRHO_PLUGIN_NUM_INPUTS      0
#define DISTRHO_PLUGIN_NUM_OUTPUTS     2
#define DISTRHO_PLUGIN_WANT_MIDI_INPUT 1
#define DISTRHO_PLUGIN_WANT_TIMEPOS    1
#define DISTRHO_PLUGIN_WANT_STATE      1
#define DISTRHO_PLUGIN_WANT_FULL_STATE 1
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Instrument|Drum"

#define DISTRHO_UI_USE_NANOVG          1
#define DISTRHO_UI_FILE_BROWSER        1
#define DISTRHO_UI_USER_RESIZABLE      0
#define DISTRHO_UI_DEFAULT_WIDTH       1060
#define DISTRHO_UI_DEFAULT_HEIGHT      640

#endif // DISTRHO_PLUGIN_INFO_H_INCLUDED
