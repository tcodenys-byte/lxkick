/*
 * LxKickUI.cpp - editor of lxkick
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * One NanoVG window: the eight sound pages of the LXR kick as knob panels and
 * the sequencer lane (4 bars of 16 steps) with a step editor.
 */
#include "DistrhoUI.hpp"
#include "LxKickParams.hpp"
#include "kick_presets.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <sstream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <commdlg.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <random>
#include <vector>

START_NAMESPACE_DISTRHO

namespace {

// ---------------------------------------------------------------------------------------------------------------
// look

// Two colour schemes. Cream: warm panels, black knobs, orange arcs.
// Gunmetal: brushed dark metal, light text, lavender (#918ca9) accents.
// The pads keep blue / rose / olive in both.
struct Theme
{
    Color bg, panel, panelEdge, text, dim, accent, accent2, track, knob, knobTop, knobEdge,
          button, buttonTop, buttonEdge, buttonTxt, buttonDimTxt, underline,
          padOff, padBeat, padEdge, padBlue, padRose, padOlive, padTxt,
          display, displayTxt, displayDim, badgeTxt, overlay, knobDisabled;
    bool brushed;
};

const Theme kThemeCream = {
    Color(208, 203, 190), Color(221, 216, 204), Color(168, 163, 151), Color( 52,  52,  56), Color(112, 108, 100),
    Color(212,  96,  47), Color(255, 138,  60), Color(182, 177, 165), Color( 41,  42,  46), Color( 70,  71,  76), Color( 20,  20,  22),
    Color( 62,  64,  69), Color( 78,  80,  86), Color( 30,  31,  34), Color(236, 234, 228), Color(140, 140, 140), Color(150,  82,  45),
    Color(200, 195, 183), Color(190, 185, 172), Color( 62,  70,  75), Color(113, 145, 159), Color(157, 112, 113), Color(157, 150, 113), Color(245, 243, 238),
    Color( 20,  21,  23), Color(240, 160,  48), Color(150, 110,  50), Color(220, 220, 220), Color(208, 203, 190, 0.72f), Color(150, 147, 140),
    false
};

const Theme kThemeGunmetal = {
    Color( 46,  49,  54), Color( 57,  61,  67), Color( 84,  89,  97), Color(226, 228, 233), Color(152, 157, 168),
    Color(167, 139, 250), Color(205, 190, 255), Color( 80,  84,  94), Color( 22,  23,  26), Color( 58,  61,  68), Color( 10,  10,  12),
    Color( 33,  35,  39), Color( 50,  53,  59), Color( 16,  17,  19), Color(226, 228, 233), Color(110, 114, 122), Color(112,  88, 178),
    // pads: purple = step, pink purple = parameter locks, grey lavender = probability
    Color( 66,  70,  78), Color( 74,  78,  87), Color( 22,  24,  28), Color(139, 108, 230), Color(178, 102, 196), Color(126, 120, 158), Color(245, 245, 248),
    Color( 14,  15,  17), Color(205, 190, 255), Color(130, 110, 190), Color(214, 216, 222), Color( 46,  49,  54, 0.75f), Color( 70,  72,  78),
    true
};

const Theme* gTheme = &kThemeCream;

constexpr float kW = DISTRHO_UI_DEFAULT_WIDTH;
constexpr float kH = DISTRHO_UI_DEFAULT_HEIGHT;
constexpr float kMargin = 12.f;
constexpr float kCellW = 52.f;
constexpr float kCellH = 78.f;
constexpr float kSecPad = 8.f;
constexpr float kSecTitle = 20.f;

constexpr float kSeqY = 282.f;
constexpr float kSeqH = kH - kSeqY - kMargin;

// step editor fields
enum StepField { SF_VEL, SF_PROB, SF_NOTE, SF_FLAM, SF_SHIFT, SF_L1T, SF_L1V, SF_L2T, SF_L2V, SF_COUNT };
const char* const kStepFieldNames[SF_COUNT] = { "Velocity", "Prob", "Note", "Flam", "Shift", "Lock 1", "Value 1", "Lock 2", "Value 2" };
const char* const kFlamNames[6] = { "off", "x2", "x3", "x4", "x6", "x8" };

enum CtrlKind { C_PARAM, C_STEP, C_PAD, C_PAGE, C_TRIG, C_CLEAR, C_FILL, C_RAND_SOUND, C_RAND_SEQ,
                C_PRE_PREV, C_PRE_NEXT, C_PRE_NAME, C_PRE_SAVE, C_PRE_LOAD, C_THEME, C_EUCLID };

struct Ctrl {
    CtrlKind kind;
    int id;
    float x, y, w, h;
    bool hit(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Section {
    const char* name;
    float x, y, w, h;
};

} // namespace

class LxKickUI : public UI
{
public:
    LxKickUI()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT)
    {
        loadSharedResources();
        fFont = findFont(NANOVG_DEJAVU_SANS_TTF);

        fScale = (float)getScaleFactor();
        if (fScale < 0.5f) fScale = 1.f;
        if (std::fabs(fScale - 1.f) > 0.001f)
        {
            setGeometryConstraints((uint)(kW * fScale), (uint)(kH * fScale), true);
            setSize((uint)(kW * fScale), (uint)(kH * fScale));
        }
        else
        {
            setGeometryConstraints((uint)kW, (uint)kH, true);
        }

        for (int i = 0; i < KP_NUM; ++i)
            fParams[i] = lxkRawToPlugin(i, lxk_params[i].defRaw);
        fParams[kParamSeqLength] = 16.f;
        fParams[kParamShuffle]   = 0.f;
        fParams[kParamSeqOn]     = 1.f;
        fParams[kParamNotePitch] = 0.f;
        fParams[kParamAudition]  = 0.f;
        fParams[kParamCurStep]   = -1.f;

        lxkseq_initPattern(&fPattern);
        loadSettings();
        {
            std::mt19937 g(1234);
            std::uniform_real_distribution<float> u(0.f, 1.f);
            for (int i = 0; i < 420; ++i)
            {
                Streak st;
                st.y = u(g);
                st.x = u(g) * 0.9f - 0.1f;
                st.len = 0.15f + u(g) * 0.7f;
                st.light = u(g) < 0.55f;
                st.alpha = 4 + (int)(u(g) * 12.f);
                fStreaks.push_back(st);
            }
        }
        scanPresets();
        buildLayout();
    }

protected:
    // ---------------------------------------------------------------------------------------------------------
    // DSP callbacks

    void parameterChanged(uint32_t index, float value) override
    {
        if (index >= (uint32_t)kParamCount)
            return;
        if (fParams[index] == value)
            return;
        fParams[index] = value;
        repaint();
    }

    void stateChanged(const char* key, const char* value) override
    {
        if (std::strcmp(key, LXKICK_STATE_PRESET) == 0)
        {
            // "name", "name\n*" (older) or "name\n<*|>\npath"
            std::string v(value), lines[3];
            for (int i = 0; i < 3; ++i)
            {
                const size_t nl = v.find('\n');
                lines[i] = v.substr(0, nl);
                if (nl == std::string::npos) { v.clear(); break; }
                v = v.substr(nl + 1);
            }
            fPresetName = lines[0];
            fPresetModified = lines[1] == "*";
            fPresetPath = lines[2];
            refreshPresetIndex();
            repaint();
            return;
        }
        if (std::strcmp(key, LXKICK_STATE_PATTERN) != 0)
            return;
        LxkPattern p;
        if (lxkseq_deserialize(&p, value))
        {
            fPattern = p;
            repaint();
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // layout

    void buildLayout()
    {
        static const int rows[2][4] = {
            { LXK_SEC_OSC, LXK_SEC_AMP, LXK_SEC_MOD, LXK_SEC_FM },
            { LXK_SEC_TRANS, LXK_SEC_FILTER, LXK_SEC_LFO, LXK_SEC_MIX },
        };
        const float rowY[2] = { 56.f, 168.f };

        for (int r = 0; r < 2; ++r)
        {
            int cells[4] = { 0, 0, 0, 0 };
            float total = 0.f;
            for (int s = 0; s < 4; ++s)
            {
                for (int i = 0; i < KP_NUM; ++i)
                    if (lxk_params[i].section == rows[r][s])
                        ++cells[s];
                total += cells[s] * kCellW + 2 * kSecPad;
            }
            const float gap = (kW - 2 * kMargin - total) / 3.f;
            float x = kMargin;
            for (int s = 0; s < 4; ++s)
            {
                const float w = cells[s] * kCellW + 2 * kSecPad;
                Section sec = { lxk_sectionNames[rows[r][s]], x, rowY[r], w, kSecTitle + kCellH + 6.f };
                fSections.push_back(sec);
                int c = 0;
                for (int i = 0; i < KP_NUM; ++i)
                {
                    if (lxk_params[i].section != rows[r][s])
                        continue;
                    fCtrls.push_back({ C_PARAM, i, x + kSecPad + c * kCellW, rowY[r] + kSecTitle, kCellW, kCellH });
                    ++c;
                }
                x += w + gap;
            }
        }

        // header: preset bar in the middle, random sound next to the badge
        {
            const float y = 12.f, h = 32.f;
            float x = 306.f;
            fCtrls.push_back({ C_PRE_PREV, 0, x, y, 32.f, h });  x += 36.f;
            fCtrls.push_back({ C_PRE_NAME, 0, x, y, 250.f, h }); x += 254.f;
            fCtrls.push_back({ C_PRE_NEXT, 0, x, y, 32.f, h });  x += 44.f;
            fCtrls.push_back({ C_PRE_SAVE, 0, x, y, 62.f, h });  x += 68.f;
            fCtrls.push_back({ C_PRE_LOAD, 0, x, y, 62.f, h });
        }
        fCtrls.push_back({ C_THEME, 0, kW - kMargin - 92.f - 8.f - 54.f, 12.f, 54.f, 32.f });
        fCtrls.push_back({ C_RAND_SOUND, 0, kW - kMargin - 92.f - 8.f - 54.f - 8.f - 112.f, 12.f, 112.f, 32.f });

        // sequencer: page buttons, lane settings, tools
        const float sx = kMargin, sw = kW - 2 * kMargin;
        for (int b = 0; b < 4; ++b)
            fCtrls.push_back({ C_PAGE, b, sx + 12.f + b * 50.f, kSeqY + 50.f, 44.f, 28.f });

        const int laneParams[4] = { kParamSeqLength, kParamShuffle, kParamSeqOn, kParamNotePitch };
        for (int i = 0; i < 4; ++i)
            fCtrls.push_back({ C_PARAM, laneParams[i], sx + 236.f + i * kCellW, kSeqY + 26.f, kCellW, kCellH });

        // euclidean generator
        fCtrls.push_back({ C_EUCLID, 0, sx + 540.f, kSeqY + 26.f, kCellW, kCellH });
        fCtrls.push_back({ C_EUCLID, 1, sx + 540.f + kCellW, kSeqY + 26.f, kCellW, kCellH });

        fCtrls.push_back({ C_RAND_SEQ, 0, sx + sw - 12.f - 256.f, kSeqY + 50.f, 80.f, 28.f });
        fCtrls.push_back({ C_FILL,  0, sx + sw - 12.f - 168.f, kSeqY + 50.f, 80.f, 28.f });
        fCtrls.push_back({ C_CLEAR, 0, sx + sw - 12.f - 80.f,  kSeqY + 50.f, 80.f, 28.f });

        // 16 pads
        const float padArea = sw - 24.f;
        const float padStep = padArea / 16.f;
        for (int i = 0; i < 16; ++i)
            fCtrls.push_back({ C_PAD, i, sx + 12.f + i * padStep + 3.f, kSeqY + 112.f, padStep - 6.f, 92.f });

        // step editor
        for (int f = 0; f < SF_COUNT; ++f)
            fCtrls.push_back({ C_STEP, f, sx + 96.f + f * (kCellW + 6.f), kSeqY + kSeqH - kCellH - 6.f, kCellW + 6.f, kCellH });
    }

    // ---------------------------------------------------------------------------------------------------------
    // values

    LxkStep& selStep() { return fPattern.steps[fSelStep]; }

    void stepRange(int f, int& mn, int& mx, int& def)
    {
        const LxkStep& s = selStep();
        mn = 0; def = 0;
        switch (f)
        {
        case SF_VEL:   mx = 127; def = 127; break;
        case SF_PROB:  mn = 1; mx = 100; def = 100; break;
        case SF_NOTE:  mx = 127; def = LXK_DEFAULT_NOTE; break;
        case SF_FLAM:  mx = 5; break;
        case SF_SHIFT: mx = 14; def = LXK_SHIFT_CENTER; break;
        case SF_L1T: case SF_L2T: mx = LXK_NUM_TARGETS - 1; break;
        case SF_L1V: case SF_L2V: {
            const int t = s.lockTarget[f == SF_L1V ? 0 : 1];
            mx = (t > 0 && t < LXK_NUM_TARGETS) ? lxk_params[lxk_targets[t]].maxRaw : 0;
            def = 0;
            break; }
        default: mx = 127; break;
        }
    }

    int stepValue(int f)
    {
        const LxkStep& s = selStep();
        switch (f)
        {
        case SF_VEL:   return s.volume;
        case SF_PROB:  return s.prob;
        case SF_NOTE:  return s.note;
        case SF_FLAM:  return s.flam;
        case SF_SHIFT: return s.shift;
        case SF_L1T:   return s.lockTarget[0];
        case SF_L1V:   return s.lockValue[0];
        case SF_L2T:   return s.lockTarget[1];
        case SF_L2V:   return s.lockValue[1];
        }
        return 0;
    }

    void setStepValue(int f, int v)
    {
        int mn, mx, def;
        stepRange(f, mn, mx, def);
        if (v < mn) v = mn;
        if (v > mx) v = mx;
        if (v == stepValue(f))
            return;
        LxkStep& s = selStep();
        switch (f)
        {
        case SF_VEL:   s.volume = (uint8_t)v; break;
        case SF_PROB:  s.prob = (uint8_t)v; break;
        case SF_NOTE:  s.note = (uint8_t)v; break;
        case SF_FLAM:  s.flam = (uint8_t)v; break;
        case SF_SHIFT: s.shift = (uint8_t)v; break;
        case SF_L1T: case SF_L2T: {
            const int l = f == SF_L1T ? 0 : 1;
            s.lockTarget[l] = (uint8_t)v;
            // start the lock at the current knob value of that parameter
            if (v > 0)
            {
                const int pid = lxk_targets[v];
                s.lockValue[l] = (uint8_t)lxkPluginToRaw(pid, fParams[pid]);
            }
            break; }
        case SF_L1V: s.lockValue[0] = (uint8_t)v; break;
        case SF_L2V: s.lockValue[1] = (uint8_t)v; break;
        }
        sendPattern();
    }

    void sendPattern()
    {
        char buf[4096];
        if (lxkseq_serialize(&fPattern, buf, sizeof(buf)) > 0)
            setState(LXKICK_STATE_PATTERN, buf);
        repaint();
    }

    void paramRange(int id, float& mn, float& mx, float& def)
    {
        if (id < KP_NUM)
        {
            const LxkParamInfo& p = lxk_params[id];
            mn = p.type == LXK_T_PM63 ? -63.f : 0.f;
            mx = p.type == LXK_T_PM63 ? 64.f : (float)p.maxRaw;
            def = lxkRawToPlugin(id, p.defRaw);
            return;
        }
        switch (id)
        {
        case kParamSeqLength: mn = 1; mx = 64; def = 16; break;
        case kParamShuffle:   mn = 0; mx = 127; def = 0; break;
        case kParamSeqOn:     mn = 0; mx = 1; def = 1; break;
        case kParamNotePitch: mn = 0; mx = 1; def = 0; break;
        default:              mn = 0; mx = 1; def = 0; break;
        }
    }

    void setParam(int id, float v)
    {
        float mn, mx, def;
        paramRange(id, mn, mx, def);
        v = std::round(v);
        if (v < mn) v = mn;
        if (v > mx) v = mx;
        if (v == fParams[id])
            return;
        fParams[id] = v;
        setParameterValue((uint32_t)id, v);
        if (id < KP_NUM && ! fApplyingPreset)
            setPresetModified(true);
        repaint();
    }

    // range/value of any knob control, as floats
    int seqLength() const
    {
        return std::max(1, std::min(64, (int)(fParams[kParamSeqLength] + 0.5f)));
    }

    void ctrlRange(const Ctrl& c, float& mn, float& mx, float& def)
    {
        if (c.kind == C_EUCLID)
        {
            mn = 0.f;
            mx = c.id == 0 ? (float)seqLength() : (float)(seqLength() - 1);
            def = c.id == 0 ? 4.f : 0.f;
            return;
        }
        if (c.kind == C_PARAM)
        {
            paramRange(c.id, mn, mx, def);
        }
        else
        {
            int a, b, d;
            stepRange(c.id, a, b, d);
            mn = (float)a; mx = (float)b; def = (float)d;
        }
    }

    float ctrlValue(const Ctrl& c)
    {
        if (c.kind == C_EUCLID)
            return (float)std::min(c.id == 0 ? fEuclidHits : fEuclidRotate, c.id == 0 ? seqLength() : seqLength() - 1);
        return c.kind == C_PARAM ? fParams[c.id] : (float)stepValue(c.id);
    }

    void setCtrlValue(const Ctrl& c, float v)
    {
        if (c.kind == C_EUCLID)
        {
            const int len = seqLength();
            const int iv = (int)std::lround(v);
            if (c.id == 0) fEuclidHits = std::max(0, std::min(len, iv));
            else           fEuclidRotate = std::max(0, std::min(len - 1, iv));
            lxkseq_euclid(&fPattern, len, fEuclidHits, fEuclidRotate);
            sendPattern();
            return;
        }
        if (c.kind == C_PARAM)
            setParam(c.id, v);
        else
            setStepValue(c.id, (int)std::lround(v));
    }

    bool ctrlIsMenu(const Ctrl& c)
    {
        if (c.kind == C_PARAM)
        {
            if (c.id < KP_NUM)
                return lxk_params[c.id].type == LXK_T_MENU || lxk_params[c.id].type == LXK_T_TARGET;
            return c.id == kParamSeqOn || c.id == kParamNotePitch;
        }
        return c.id == SF_FLAM || c.id == SF_L1T || c.id == SF_L2T;
    }

    bool ctrlIsBipolar(const Ctrl& c)
    {
        if (c.kind == C_PARAM)
            return c.id < KP_NUM && lxk_params[c.id].type == LXK_T_PM63;
        return c.id == SF_SHIFT;
    }

    void ctrlText(const Ctrl& c, char* buf, int size, const char*& label)
    {
        if (c.kind == C_EUCLID)
        {
            label = c.id == 0 ? "Hits" : "Rotate";
            if (c.id == 0) std::snprintf(buf, size, "%d/%d", (int)ctrlValue(c), seqLength());
            else           std::snprintf(buf, size, "%d", (int)ctrlValue(c));
            return;
        }
        if (c.kind == C_PARAM)
        {
            const int id = c.id;
            const float v = fParams[id];
            if (id < KP_NUM)
            {
                label = lxk_params[id].label;
                lxk_formatValue(id, lxkPluginToRaw(id, v), buf, size);
                return;
            }
            switch (id)
            {
            case kParamSeqLength: label = "Length";  std::snprintf(buf, size, "%d", (int)v); break;
            case kParamShuffle:   label = "Shuffle"; std::snprintf(buf, size, "%d", (int)v); break;
            case kParamSeqOn:     label = "Seq";     std::snprintf(buf, size, "%s", v > 0.5f ? "on" : "off"); break;
            case kParamNotePitch: label = "Note>Ptch"; std::snprintf(buf, size, "%s", v > 0.5f ? "on" : "off"); break;
            default:              label = "";        buf[0] = 0; break;
            }
            return;
        }

        label = kStepFieldNames[c.id];
        const LxkStep& s = selStep();
        const int v = stepValue(c.id);
        switch (c.id)
        {
        case SF_VEL:   std::snprintf(buf, size, "%d", v); break;
        case SF_PROB:  std::snprintf(buf, size, "%d%%", v); break;
        case SF_NOTE: {
            static const char* const names[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
            std::snprintf(buf, size, "%s%d", names[v % 12], v / 12 - 1);
            break; }
        case SF_FLAM:  std::snprintf(buf, size, "%s", kFlamNames[v < 6 ? v : 0]); break;
        case SF_SHIFT: if (v == LXK_SHIFT_CENTER) std::snprintf(buf, size, "0"); else std::snprintf(buf, size, "%+d", v - LXK_SHIFT_CENTER); break;
        case SF_L1T: case SF_L2T: std::snprintf(buf, size, "%s", lxk_targetName(v)); break;
        case SF_L1V: case SF_L2V: {
            const int t = s.lockTarget[c.id == SF_L1V ? 0 : 1];
            if (t > 0 && t < LXK_NUM_TARGETS)
                lxk_formatValue(lxk_targets[t], v, buf, size);
            else
                std::snprintf(buf, size, "-");
            break; }
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // drawing

    void label(float x, float y, const char* s, float size, const Color& col, int align)
    {
        fontSize(size);
        fillColor(col);
        textAlign(align);
        text(x, y, s, nullptr);
    }

    void drawKnob(const Ctrl& c)
    {
        float mn, mx, def;
        ctrlRange(c, mn, mx, def);
        const float v = ctrlValue(c);
        const float norm = mx > mn ? (v - mn) / (mx - mn) : 0.f;
        const bool active = (fDrag == &c - fCtrls.data());
        const bool disabled = (c.kind == C_STEP && (c.id == SF_L1V || c.id == SF_L2V) && mx <= 0.f);

        char buf[32];
        const char* lbl = "";
        ctrlText(c, buf, sizeof(buf), lbl);

        const float cx = c.x + c.w * 0.5f;
        const float cy = c.y + 34.f;
        const float r = 15.f;
        const float a0 = 0.75f * (float)M_PI;
        const float a1 = 2.25f * (float)M_PI;

        label(cx, c.y + 10.f, lbl, 10.5f, disabled ? gTheme->track : gTheme->text, ALIGN_CENTER | ALIGN_MIDDLE);

        // tick dots around the knob
        if (! disabled)
        {
            const int ticks = (ctrlIsMenu(c) && mx - mn < 11.f) ? (int)(mx - mn) + 1 : 11;
            for (int t = 0; t < ticks && ticks > 1; ++t)
            {
                const float ta = a0 + (a1 - a0) * t / (float)(ticks - 1);
                beginPath();
                circle(cx + std::cos(ta) * (r + 4.5f), cy + std::sin(ta) * (r + 4.5f), 0.9f);
                fillColor(gTheme->text);
                fill();
            }
        }

        if (! disabled)
        {
            // orange value arc just outside the knob
            float from = a0, to = a0 + (a1 - a0) * norm;
            if (ctrlIsBipolar(c))
            {
                const float mid = a0 + (a1 - a0) * ((c.kind == C_STEP ? (float)LXK_SHIFT_CENTER : 0.f) - mn) / (mx - mn);
                from = std::fmin(mid, to);
                to = std::fmax(mid, to);
            }
            if (to - from > 0.01f)
            {
                beginPath();
                arc(cx, cy, r + 1.5f, from, to, CW);
                strokeColor(active ? gTheme->accent2 : gTheme->accent);
                strokeWidth(2.5f);
                lineCap(ROUND);
                stroke();
            }
        }

        // black knob body with a soft top light
        beginPath();
        circle(cx, cy, r - 2.f);
        fillPaint(linearGradient(cx, cy - r, cx, cy + r, gTheme->knobTop, disabled ? gTheme->knobDisabled : gTheme->knob));
        fill();
        beginPath();
        circle(cx, cy, r - 2.f);
        strokeColor(gTheme->knobEdge);
        strokeWidth(1.f);
        stroke();

        if (! disabled)
        {
            // orange pointer
            const float pa = a0 + (a1 - a0) * norm;
            beginPath();
            moveTo(cx + std::cos(pa) * 3.f, cy + std::sin(pa) * 3.f);
            lineTo(cx + std::cos(pa) * (r - 4.f), cy + std::sin(pa) * (r - 4.f));
            strokeColor(active ? gTheme->accent2 : gTheme->accent);
            strokeWidth(2.5f);
            lineCap(ROUND);
            stroke();
        }
        lineCap(BUTT);

        label(cx, c.y + 63.f, buf, ctrlIsMenu(c) ? 11.5f : 12.f, disabled ? gTheme->track : (active ? gTheme->accent : gTheme->text), ALIGN_CENTER | ALIGN_MIDDLE);
    }

    void drawButton(const Ctrl& c, const char* s, bool on, bool enabled, bool orangeText = false)
    {
        beginPath();
        roundedRect(c.x, c.y, c.w, c.h, 4.f);
        fillPaint(linearGradient(c.x, c.y, c.x, c.y + c.h, gTheme->buttonTop, gTheme->button));
        fill();
        strokeColor(gTheme->buttonEdge);
        strokeWidth(1.f);
        stroke();
        // orange underline, bright when on
        beginPath();
        roundedRect(c.x + 6.f, c.y + c.h - 6.f, c.w - 12.f, 3.f, 1.5f);
        fillColor(on ? gTheme->accent2 : gTheme->underline);
        fill();
        label(c.x + c.w * 0.5f, c.y + c.h * 0.5f - 2.f, s, 11.5f,
              (on || orangeText) ? gTheme->accent2 : (enabled ? gTheme->buttonTxt : gTheme->buttonDimTxt), ALIGN_CENTER | ALIGN_MIDDLE);
    }

    void drawPad(const Ctrl& c)
    {
        const int step = fPage * 16 + c.id;
        const LxkStep& s = fPattern.steps[step];
        const int len = std::max(1, std::min(64, (int)(fParams[kParamSeqLength] + 0.5f)));
        const int cur = (int)fParams[kParamCurStep];

        const bool locked = s.lockTarget[0] > 0 || s.lockTarget[1] > 0;
        beginPath();
        roundedRect(c.x, c.y, c.w, c.h, 5.f);
        fillColor((c.id % 4) == 0 ? gTheme->padBeat : gTheme->padOff);
        fill();

        if (s.active)
        {
            // blue = plain step, rose = parameter locks, olive = probability
            const Color col = locked ? gTheme->padRose : (s.prob < 100 ? gTheme->padOlive : gTheme->padBlue);
            // velocity as fill height
            const float vh = (c.h - 4.f) * (0.25f + 0.75f * s.volume / 127.f);
            beginPath();
            roundedRect(c.x + 2.f, c.y + c.h - 2.f - vh, c.w - 4.f, vh, 4.f);
            fillPaint(linearGradient(c.x, c.y + c.h - vh, c.x, c.y + c.h,
                                     Color(std::min(255, (int)(col.red*255)+18), std::min(255, (int)(col.green*255)+18), std::min(255, (int)(col.blue*255)+18)), col));
            fill();
        }
        beginPath();
        roundedRect(c.x + 0.5f, c.y + 0.5f, c.w - 1.f, c.h - 1.f, 5.f);
        strokeColor(gTheme->padEdge);
        strokeWidth(1.2f);
        stroke();

        // details
        char buf[16];
        const Color tc = s.active ? gTheme->padTxt : gTheme->dim;
        if (s.prob < 100)
        {
            std::snprintf(buf, sizeof(buf), "%d%%", s.prob);
            label(c.x + 5.f, c.y + 11.f, buf, 10.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        }
        if (s.flam > 0)
            label(c.x + 5.f, c.y + c.h - 9.f, kFlamNames[s.flam < 6 ? s.flam : 0], 10.f, tc, ALIGN_LEFT | ALIGN_MIDDLE);
        if (s.shift != LXK_SHIFT_CENTER)
        {
            std::snprintf(buf, sizeof(buf), "%+d", (int)s.shift - LXK_SHIFT_CENTER);
            label(c.x + c.w - 5.f, c.y + c.h - 9.f, buf, 10.f, tc, ALIGN_RIGHT | ALIGN_MIDDLE);
        }
        if (locked)
        {
            beginPath();
            circle(c.x + c.w - 8.f, c.y + 9.f, 3.f);
            fillColor(gTheme->brushed ? gTheme->padTxt : gTheme->accent);
            fill();
        }

        // beyond the track length
        if (step >= len)
        {
            beginPath();
            roundedRect(c.x, c.y, c.w, c.h, 6.f);
            fillColor(gTheme->overlay);
            fill();
        }

        // selection and play position
        if (step == fSelStep)
        {
            beginPath();
            roundedRect(c.x - 2.f, c.y - 2.f, c.w + 4.f, c.h + 4.f, 7.f);
            strokeColor(gTheme->accent);
            strokeWidth(2.f);
            stroke();
        }
        if (step == cur)
        {
            beginPath();
            roundedRect(c.x + 4.f, c.y + c.h + 5.f, c.w - 8.f, 4.f, 2.f);
            fillColor(gTheme->accent);
            fill();
        }

        std::snprintf(buf, sizeof(buf), "%d", step + 1);
        label(c.x + c.w * 0.5f, c.y + c.h + 19.f, buf, 10.f, step == fSelStep ? gTheme->accent : gTheme->text, ALIGN_CENTER | ALIGN_MIDDLE);
    }

    Color panelFill() const
    {
        Color c = gTheme->panel;
        if (gTheme->brushed)
            c.alpha = 0.78f;   // let the brushing show through
        return c;
    }

    /* brushed metal: a soft vertical sheen plus thin horizontal streaks */
    void drawBrushed(float x, float y, float w, float h)
    {
        beginPath();
        rect(x, y, w, h);
        fillPaint(linearGradient(x, y, x, y + h, Color(255, 255, 255, 0.06f), Color(0, 0, 0, 0.14f)));
        fill();
        for (const Streak& st : fStreaks)
        {
            beginPath();
            rect(x + st.x * w, y + st.y * h, st.len * w, 1.f);
            fillColor(st.light ? Color(255, 255, 255, st.alpha / 255.f) : Color(0, 0, 0, st.alpha / 255.f));
            fill();
        }
    }

    static std::filesystem::path settingsFile()
    {
        return presetDir().parent_path() / "settings.txt";
    }

    void loadSettings()
    {
        std::ifstream in(settingsFile());
        std::string line;
        while (std::getline(in, line))
            if (line.rfind("theme=", 0) == 0)
                gTheme = line.substr(6) == "dark" ? &kThemeGunmetal : &kThemeCream;
    }

    void saveSettings()
    {
        std::error_code ec;
        std::filesystem::create_directories(settingsFile().parent_path(), ec);
        std::ofstream out(settingsFile(), std::ios::trunc);
        out << "theme=" << (gTheme->brushed ? "dark" : "light") << "\n";
    }

    void onNanoDisplay() override
    {
        fontFaceId(fFont);
        save();
        scale(fScale, fScale);

        beginPath();
        rect(0, 0, kW, kH);
        fillColor(gTheme->bg);
        fill();
        if (gTheme->brushed)
            drawBrushed(0, 0, kW, kH);

        // header
        label(kMargin + 2.f, 30.f, "lxkick", 30.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        beginPath();
        rect(kMargin + 104.f, 14.f, 1.5f, 32.f);
        fillColor(gTheme->text);
        fill();
        label(kMargin + 116.f, 24.f, "KICK VOICE +", 11.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        label(kMargin + 116.f, 38.f, "SEQUENCER", 11.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);

        // [byte] badge, top right
        beginPath();
        roundedRect(kW - kMargin - 92.f, 12.f, 92.f, 32.f, 4.f);
        fillColor(gTheme->display);
        fill();
        label(kW - kMargin - 46.f, 28.f, "[byte]", 17.f, gTheme->badgeTxt, ALIGN_CENTER | ALIGN_MIDDLE);

        // sound sections
        for (const Section& s : fSections)
        {
            beginPath();
            roundedRect(s.x, s.y, s.w, s.h, 8.f);
            fillColor(panelFill());
            fill();
            strokeColor(gTheme->panelEdge);
            strokeWidth(1.f);
            stroke();
            label(s.x + s.w * 0.5f, s.y + 12.f, s.name, 11.f, gTheme->text, ALIGN_CENTER | ALIGN_MIDDLE);
        }

        // sequencer panel
        beginPath();
        roundedRect(kMargin, kSeqY, kW - 2 * kMargin, kSeqH, 8.f);
        fillColor(panelFill());
        fill();
        strokeColor(gTheme->panelEdge);
        strokeWidth(1.f);
        stroke();
        label(kMargin + 12.f, kSeqY + 14.f, "SEQUENCER", 11.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        label(kMargin + 12.f, kSeqY + 40.f, "BAR", 10.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        label(kMargin + 536.f, kSeqY + 66.f, "EUCLID", 10.f, gTheme->text, ALIGN_RIGHT | ALIGN_MIDDLE);
        label(kW - kMargin - 12.f, kSeqY + 14.f, "click: step on/off   right-click: edit step   drag knobs, double-click to reset", 10.f, gTheme->dim, ALIGN_RIGHT | ALIGN_MIDDLE);

        char buf[32];
        std::snprintf(buf, sizeof(buf), "STEP %d", fSelStep + 1);
        label(kMargin + 14.f, kSeqY + kSeqH - kCellH + 12.f, buf, 13.f, gTheme->text, ALIGN_LEFT | ALIGN_MIDDLE);
        label(kMargin + 14.f, kSeqY + kSeqH - kCellH + 30.f, selStep().active ? "on" : "off", 11.f, selStep().active ? gTheme->accent : gTheme->dim, ALIGN_LEFT | ALIGN_MIDDLE);

        const int len = std::max(1, std::min(64, (int)(fParams[kParamSeqLength] + 0.5f)));
        const int cur = (int)fParams[kParamCurStep];

        for (size_t i = 0; i < fCtrls.size(); ++i)
        {
            const Ctrl& c = fCtrls[i];
            switch (c.kind)
            {
            case C_PARAM:
            case C_STEP:
            case C_EUCLID:
                drawKnob(c);
                break;
            case C_PAD:
                drawPad(c);
                break;
            case C_PAGE: {
                std::snprintf(buf, sizeof(buf), "%d", c.id + 1);
                const bool inLen = c.id * 16 < len;
                drawButton(c, buf, fPage == c.id, inLen);
                if (cur >= 0 && cur / 16 == c.id)
                {
                    beginPath();
                    circle(c.x + c.w - 7.f, c.y + 7.f, 2.5f);
                    fillColor(gTheme->accent2);
                    fill();
                }
                break; }
            case C_TRIG:
                break;
            case C_THEME:
                drawButton(c, gTheme->brushed ? "LIGHT" : "DARK", false, true);
                break;
            case C_PRE_PREV:
                drawButton(c, "<", false, true);
                break;
            case C_PRE_NEXT:
                drawButton(c, ">", false, true);
                break;
            case C_PRE_SAVE:
                drawButton(c, "SAVE", false, true);
                break;
            case C_PRE_LOAD:
                drawButton(c, "LOAD", false, true);
                break;
            case C_PRE_NAME: {
                beginPath();
                roundedRect(c.x, c.y, c.w, c.h, 4.f);
                fillColor(gTheme->display);
                fill();
                std::string n = fPresetName + (fPresetModified ? " *" : "");
                if (n.size() > 26) n = n.substr(0, 25) + "~";
                save();
                scissor(c.x + 4.f, c.y, c.w - 8.f, c.h);
                fontSize(16.f);
                fillColor(gTheme->displayTxt);
                textAlign(ALIGN_CENTER | ALIGN_MIDDLE);
                text(c.x + c.w * 0.5f, c.y + c.h * 0.5f + 1.f, n.c_str(), nullptr);
                restore();
                if (fPresetIndex >= 0)
                {
                    std::snprintf(buf, sizeof(buf), "%d/%d", fPresetIndex + 1, (int)fPresetList.size());
                    label(c.x + c.w - 6.f, c.y + c.h - 7.f, buf, 8.5f, gTheme->displayDim, ALIGN_RIGHT | ALIGN_MIDDLE);
                }
                break; }
            case C_CLEAR:
                drawButton(c, "Clear", false, true);
                break;
            case C_FILL:
                drawButton(c, "4 on floor", false, true);
                break;
            case C_RAND_SOUND:
                drawButton(c, "RANDOM", false, true, true);
                break;
            case C_RAND_SEQ:
                drawButton(c, "Random", false, true, true);
                break;
            }
        }

        restore();
    }

    // ---------------------------------------------------------------------------------------------------------
    // input

    int hitTest(float x, float y)
    {
        for (size_t i = 0; i < fCtrls.size(); ++i)
            if (fCtrls[i].hit(x, y))
                return (int)i;
        return -1;
    }

    bool isKnob(const Ctrl& c) { return c.kind == C_PARAM || c.kind == C_STEP || c.kind == C_EUCLID; }

    bool onMouse(const MouseEvent& ev) override
    {
        const float x = (float)ev.pos.getX() / fScale;
        const float y = (float)ev.pos.getY() / fScale;

        if (! ev.press)
        {
            if (fDrag >= 0)
            {
                const Ctrl& c = fCtrls[fDrag];
                if (c.kind == C_PARAM)
                    editParameter((uint32_t)c.id, false);
                fDrag = -1;
                repaint();
            }
            if (fTrigDown)
            {
                fTrigDown = false;
                setParameterValue(kParamAudition, 0.f);
                repaint();
            }
            return false;
        }

        const int hit = hitTest(x, y);
        if (hit < 0)
            return false;
        const Ctrl& c = fCtrls[hit];

        switch (c.kind)
        {
        case C_PARAM:
        case C_STEP:
        case C_EUCLID: {
            float mn, mx, def;
            ctrlRange(c, mn, mx, def);
            const bool dbl = (hit == fLastClickCtrl && ev.time - fLastClickTime < 350);
            fLastClickCtrl = hit;
            fLastClickTime = ev.time;
            if (dbl || ev.button == kMouseButtonMiddle)
            {
                if (c.kind == C_PARAM) editParameter((uint32_t)c.id, true);
                setCtrlValue(c, def);
                if (c.kind == C_PARAM) editParameter((uint32_t)c.id, false);
                return true;
            }
            if (mx <= mn)
                return true;
            fDrag = hit;
            fDragStartY = y;
            fDragStartValue = ctrlValue(c);
            if (c.kind == C_PARAM)
                editParameter((uint32_t)c.id, true);
            repaint();
            return true; }

        case C_PAD: {
            const int step = fPage * 16 + c.id;
            fSelStep = step;
            if (ev.button == kMouseButtonLeft)
            {
                fPattern.steps[step].active = ! fPattern.steps[step].active;
                sendPattern();
            }
            repaint();
            return true; }

        case C_PAGE:
            fPage = c.id;
            fSelStep = fPage * 16 + (fSelStep % 16);
            repaint();
            return true;

        case C_TRIG:
            fTrigDown = true;
            setParameterValue(kParamAudition, 1.f);
            repaint();
            return true;

        case C_CLEAR:
            for (int i = 0; i < LXK_SEQ_STEPS; ++i)
                lxkseq_initStep(&fPattern.steps[i]);
            sendPattern();
            return true;

        case C_FILL:
            for (int i = 0; i < LXK_SEQ_STEPS; ++i)
                fPattern.steps[i].active = (i % 4) == 0;
            sendPattern();
            return true;

        case C_RAND_SOUND:
            randomizeSound();
            return true;

        case C_THEME:
            gTheme = gTheme->brushed ? &kThemeCream : &kThemeGunmetal;
            saveSettings();
            repaint();
            return true;

        case C_PRE_PREV:
            stepPreset(-1);
            return true;
        case C_PRE_NEXT:
            stepPreset(+1);
            return true;
        case C_PRE_SAVE:
            browse(true);
            return true;
        case C_PRE_NAME:
        case C_PRE_LOAD:
            browse(false);
            return true;

        case C_RAND_SEQ:
            randomizeSequence();
            return true;
        }
        return false;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        if (fDrag < 0)
            return false;
        const Ctrl& c = fCtrls[fDrag];
        const float y = (float)ev.pos.getY() / fScale;
        float mn, mx, def;
        ctrlRange(c, mn, mx, def);
        const float range = mx - mn;
        float pixelsForRange = ctrlIsMenu(c) ? std::fmax(60.f, range * 14.f) : 220.f;
        if (ev.mod & kModifierShift)
            pixelsForRange *= 5.f;
        setCtrlValue(c, fDragStartValue + (fDragStartY - y) * range / pixelsForRange);
        return true;
    }

    bool onScroll(const ScrollEvent& ev) override
    {
        const float x = (float)ev.pos.getX() / fScale;
        const float y = (float)ev.pos.getY() / fScale;
        const int hit = hitTest(x, y);
        if (hit < 0 || ! isKnob(fCtrls[hit]))
            return false;
        const Ctrl& c = fCtrls[hit];
        const float dir = ev.delta.getY() > 0 ? 1.f : (ev.delta.getY() < 0 ? -1.f : 0.f);
        if (dir == 0.f)
            return false;
        if (c.kind == C_PARAM) editParameter((uint32_t)c.id, true);
        setCtrlValue(c, ctrlValue(c) + dir);
        if (c.kind == C_PARAM) editParameter((uint32_t)c.id, false);
        return true;
    }

    // ---------------------------------------------------------------------------------------------------------
    // presets: the 35 sound parameters. Factory presets first, then the
    // *.lxkick files of the user preset folder (Documents/lxkick/Presets).

    struct PresetEntry { std::string name; std::string path; int factory; };

    static std::filesystem::path presetDir()
    {
        std::filesystem::path base;
       #ifdef _WIN32
        wchar_t docs[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs)))
            base = docs;
        else if (const wchar_t* home = _wgetenv(L"USERPROFILE"))
            base = std::filesystem::path(home) / L"Documents";
       #else
        if (const char* home = std::getenv("HOME"))
            base = std::filesystem::path(home) / "Documents";
       #endif
        return base / "lxkick" / "Presets";
    }

    static std::string pathToUtf8(const std::filesystem::path& p)
    {
        const auto u = p.u8string();
        return std::string(u.begin(), u.end());
    }

    static std::string lowerStr(std::string x)
    {
        std::transform(x.begin(), x.end(), x.begin(), ::tolower);
        return x;
    }

    /* the same file? Tolerates different case, slashes and redirected
       folders (OneDrive) on Windows */
    static bool samePath(const std::string& a, const std::string& b)
    {
        if (a.empty() || b.empty())
            return false;
        std::error_code ec;
        const auto pa = std::filesystem::u8path(a), pb = std::filesystem::u8path(b);
        if (std::filesystem::equivalent(pa, pb, ec) && ! ec)
            return true;
        auto norm = [](const std::filesystem::path& p) {
            std::string s = pathToUtf8(p.lexically_normal());
            std::replace(s.begin(), s.end(), '\\', '/');
           #ifdef _WIN32
            s = lowerStr(s);
           #endif
            return s; };
        return norm(pa) == norm(pb);
    }

    static void addFolder(std::vector<PresetEntry>& out, std::vector<std::string>& sortKeys,
                          const std::filesystem::path& dir, bool recursive)
    {
        std::error_code ec;
        auto add = [&](const std::filesystem::directory_entry& de) {
            std::error_code e2;
            if (! de.is_regular_file(e2) || ! isPresetFile(de.path()))
                return;
            const std::string path = pathToUtf8(de.path());
            for (const PresetEntry& x : out)
                if (samePath(x.path, path))
                    return;
            out.push_back({ displayName(de.path()), path, -1 });
            // sort by folder, then by the name shown
            sortKeys.push_back(lowerStr(pathToUtf8(de.path().parent_path())) + "\x01" + lowerStr(out.back().name));
        };
        if (recursive)
        {
            for (auto it = std::filesystem::recursive_directory_iterator(dir, std::filesystem::directory_options::skip_permission_denied, ec);
                 ! ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec))
                add(*it);
        }
        else
        {
            for (auto it = std::filesystem::directory_iterator(dir, ec);
                 ! ec && it != std::filesystem::directory_iterator(); it.increment(ec))
                add(*it);
        }
    }

    /* factory presets, then every preset file in Documents/lxkick/Presets
       (and its sub folders), then the folder of the current preset file if
       it lives somewhere else */
    void scanPresets()
    {
        fPresetList.clear();
        for (int i = 0; i < lxk_numFactoryPresets; ++i)
            fPresetList.push_back({ lxk_factoryPresets[i].name, std::string(), i });

        std::vector<PresetEntry> user;
        std::vector<std::string> keys;
        addFolder(user, keys, presetDir(), true);
        if (! fPresetPath.empty())
            addFolder(user, keys, std::filesystem::u8path(fPresetPath).parent_path(), false);

        std::vector<size_t> order(user.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return keys[a] < keys[b]; });
        for (size_t i : order)
            fPresetList.push_back(user[i]);
    }

    /* position of the current preset in the list, -1 if unknown */
    int currentIndex()
    {
        for (size_t i = 0; i < fPresetList.size(); ++i)
        {
            const PresetEntry& e = fPresetList[i];
            if (! fPresetPath.empty() ? samePath(e.path, fPresetPath)
                                      : (e.factory >= 0 && e.name == fPresetName))
                return (int)i;
        }
        return -1;
    }

    void refreshPresetIndex()
    {
        scanPresets();
        fPresetIndex = currentIndex();
    }

    static std::string lowerExt(const std::filesystem::path& p)
    {
        std::string e = pathToUtf8(p.extension());
        std::transform(e.begin(), e.end(), e.begin(), ::tolower);
        return e;
    }

    static bool isPresetFile(const std::filesystem::path& p)
    {
        const std::string e = lowerExt(p);
        return e == ".lxkick" || e == ".snd";
    }

    /* LXR kits show their kit name; lxkick presets their file name */
    static std::string displayName(const std::filesystem::path& p)
    {
        if (lowerExt(p) == ".snd")
        {
            std::ifstream in(p, std::ios::binary);
            char buf[8] = {};
            in.read(buf, 8);
            std::string n(buf, strnlen(buf, 8));
            while (! n.empty() && n.back() == ' ') n.pop_back();
            if (! n.empty())
                return n;
        }
        return pathToUtf8(p.stem());
    }

    void applyRaw(const uint8_t raw[KP_NUM])
    {
        fApplyingPreset = true;
        for (int i = 0; i < KP_NUM; ++i)
            setRaw(i, raw[i]);
        fApplyingPreset = false;
    }

    bool readPresetFile(const std::string& path, uint8_t raw[KP_NUM])
    {
        if (lowerExt(std::filesystem::u8path(path)) == ".snd")
        {
            // LXR-02 kit: take the kick channel
            std::ifstream bin(std::filesystem::u8path(path), std::ios::binary);
            std::vector<uint8_t> data((std::istreambuf_iterator<char>(bin)), std::istreambuf_iterator<char>());
            char name[16];
            return lxk_importLxrKit(data.data(), (int)data.size(), raw, name) != 0;
        }
        std::ifstream in(std::filesystem::u8path(path));
        if (! in)
            return false;
        std::string line;
        if (! std::getline(in, line) || line.rfind("lxkick-preset", 0) != 0)
            return false;
        for (int i = 0; i < KP_NUM; ++i)
            raw[i] = lxk_params[i].defRaw;
        while (std::getline(in, line))
        {
            const size_t eq = line.find('=');
            if (eq == std::string::npos)
                continue;
            const std::string key = line.substr(0, eq);
            const int value = std::atoi(line.c_str() + eq + 1);
            for (int i = 0; i < KP_NUM; ++i)
                if (key == lxk_params[i].symbol)
                    raw[i] = (uint8_t)std::max(0, std::min((int)lxk_params[i].maxRaw, value));
        }
        return true;
    }

    bool writePresetFile(const std::string& path)
    {
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::u8path(path).parent_path(), ec);
        std::ofstream out(std::filesystem::u8path(path), std::ios::trunc);
        if (! out)
            return false;
        out << "lxkick-preset 1\n";
        for (int i = 0; i < KP_NUM; ++i)
            out << lxk_params[i].symbol << "=" << lxkPluginToRaw(i, fParams[i]) << "\n";
        return (bool)out;
    }

    void setPresetName(const std::string& name, bool modified)
    {
        fPresetName = name;
        fPresetModified = modified;
        setState(LXKICK_STATE_PRESET, (name + "\n" + (modified ? "*" : "") + "\n" + fPresetPath).c_str());
        repaint();
    }

    void setPresetModified(bool modified)
    {
        if (fPresetModified != modified)
            setPresetName(fPresetName, modified);
    }

    void loadPreset(int index)
    {
        if (index < 0 || index >= (int)fPresetList.size())
            return;
        const PresetEntry e = fPresetList[index];
        uint8_t raw[KP_NUM];
        if (e.factory >= 0)
            lxk_presetValues(e.factory, raw);
        else if (! readPresetFile(e.path, raw))
            return;
        applyRaw(raw);
        fPresetPath = e.path;
        fPresetIndex = index;
        setPresetName(e.name, false);
    }

    void stepPreset(int dir)
    {
        scanPresets();
        int idx = currentIndex();
        const int n = (int)fPresetList.size();
        idx = idx < 0 ? (dir > 0 ? 0 : n - 1) : (idx + dir + n) % n;
        loadPreset(idx);
    }

    void browse(bool saving)
    {
        std::error_code ec;
        std::filesystem::create_directories(presetDir(), ec);
        fBrowseSaving = saving;
        const std::string defName = fPresetName.empty() ? std::string("My Kick") : fPresetName;

       #ifdef _WIN32
        // the standard Windows dialog, with a .lxkick filter, the current name
        // filled in and a prompt before overwriting
        std::wstring dir = presetDir().wstring();
        std::vector<wchar_t> file(32768, 0);
        if (saving)
        {
            const std::wstring wname = std::filesystem::u8path(defName).wstring();
            std::wstring safe;
            for (wchar_t ch : wname)
                safe += (wcschr(L"\\/:*?\"<>|", ch) != nullptr) ? L'_' : ch;
            wcsncpy(file.data(), safe.c_str(), file.size() - 1);
        }
        OPENFILENAMEW ofn;
        std::memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = (HWND)getWindow().getNativeWindowHandle();
        ofn.lpstrFilter = saving ? L"lxkick preset (*.lxkick)\0*.lxkick\0"
                                 : L"lxkick preset or LXR-02 kit (*.lxkick;*.snd)\0*.lxkick;*.snd\0All files (*.*)\0*.*\0";
        ofn.lpstrFile = file.data();
        ofn.nMaxFile = (DWORD)file.size();
        ofn.lpstrInitialDir = dir.c_str();
        ofn.lpstrDefExt = L"lxkick";
        ofn.lpstrTitle = saving ? L"Save lxkick preset" : L"Load lxkick preset";
        ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR
                  | (saving ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
        const BOOL ok = saving ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
        if (ok)
            uiFileBrowserSelected(pathToUtf8(std::filesystem::path(file.data())).c_str());
       #else
        fBrowseDir = pathToUtf8(presetDir());
        fBrowseName = defName + ".lxkick";
        FileBrowserOptions opts;
        opts.saving = saving;
        opts.startDir = fBrowseDir.c_str();
        opts.defaultName = saving ? fBrowseName.c_str() : nullptr;
        opts.title = saving ? "Save lxkick preset" : "Load lxkick preset";
        openFileBrowser(opts);
       #endif
    }

    void uiFileBrowserSelected(const char* filename) override
    {
        if (filename == nullptr || filename[0] == '\0')
            return;
        std::string path(filename);
        if (fBrowseSaving)
        {
            if (std::filesystem::u8path(path).extension() != ".lxkick")
                path += ".lxkick";
            if (! writePresetFile(path))
                return;
            fPresetPath = path;
            refreshPresetIndex();
            setPresetName(pathToUtf8(std::filesystem::u8path(path).stem()), false);
        }
        else
        {
            uint8_t raw[KP_NUM];
            if (! readPresetFile(path, raw))
                return;
            applyRaw(raw);
            fPresetPath = path;
            refreshPresetIndex();
            setPresetName(displayName(std::filesystem::u8path(path)), false);
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // randomizers

    int rnd(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(fRng); }
    bool chance(int percent) { return rnd(1, 100) <= percent; }

    void setRaw(int id, int raw)
    {
        editParameter((uint32_t)id, true);
        setParam(id, lxkRawToPlugin(id, raw));
        editParameter((uint32_t)id, false);
    }

    /* new kick settings in ranges that still give a kick. Volume, pan and
       velocity > volume are left alone. */
    void randomizeSound()
    {
        // oscillator: low note, mostly sine
        setRaw(KP_COARSE, rnd(18, 44));
        setRaw(KP_FINE, rnd(43, 83));
        const int w = rnd(1, 100);
        setRaw(KP_OSC_WAVE, w <= 65 ? 0 : w <= 85 ? 1 : rnd(2, 5));
        setRaw(KP_PWM, rnd(0, 127));

        // amp envelope
        setRaw(KP_ATTACK, chance(80) ? 0 : rnd(1, 20));
        setRaw(KP_DECAY, rnd(10, 80));
        setRaw(KP_AMP_SLOPE, rnd(20, 95));

        // pitch envelope
        setRaw(KP_PITCH_DECAY, rnd(8, 60));
        setRaw(KP_PITCH_SLOPE, rnd(0, 90));
        setRaw(KP_MOD_AMOUNT, rnd(20, 85));
        setRaw(KP_VEL_DEST, 0);
        setRaw(KP_VEL_AMOUNT, 0);

        // FM, half of the time
        setRaw(KP_FM_AMOUNT, chance(50) ? rnd(5, 80) : 0);
        setRaw(KP_FM_FREQ, rnd(0, 127));
        setRaw(KP_MOD_WAVE, rnd(0, 5));
        setRaw(KP_FM_MODE, chance(70) ? 0 : 1);

        // transient
        setRaw(KP_TRANS_WAVE, rnd(0, 13));
        setRaw(KP_TRANS_VOL, chance(30) ? 0 : rnd(20, 110));
        setRaw(KP_TRANS_FREQ, rnd(0, 127));

        // filter: mostly low pass
        const int ft = rnd(1, 100);
        const int type = ft <= 60 ? 0 : ft <= 80 ? 6 : ft <= 90 ? 2 : 1;
        setRaw(KP_FILTER_TYPE, type);
        setRaw(KP_FILTER_FREQ, type == 1 ? rnd(0, 40) : rnd(55, 127));
        setRaw(KP_FILTER_RESO, rnd(0, 70));
        setRaw(KP_FILTER_DRIVE, rnd(0, 60));

        // LFO now and then, on a useful destination
        if (chance(30))
        {
            static const int dests[] = { 20 /* Cutoff */, 6 /* Decay */, 2 /* Fine */, 33 /* Drive */, 10 /* P.Amt */, 13 /* FM Amt */ };
            setRaw(KP_LFO_TARGET, dests[rnd(0, 5)]);
            setRaw(KP_LFO_AMOUNT, rnd(10, 60));
            setRaw(KP_LFO_FREQ, rnd(10, 90));
            setRaw(KP_LFO_WAVE, rnd(0, 7));
            setRaw(KP_LFO_SYNC, chance(50) ? rnd(3, 10) : 0);
            setRaw(KP_LFO_RETRIG, chance(50) ? 1 : 0);
            setRaw(KP_LFO_OFFSET, rnd(0, 127));
        }
        else
        {
            setRaw(KP_LFO_TARGET, 0);
            setRaw(KP_LFO_AMOUNT, 0);
        }

        // mix: sometimes bit reduction, always some drive
        setRaw(KP_DECIMATION, chance(80) ? 127 : rnd(45, 120));
        setRaw(KP_DRIVE, rnd(0, 100));
        setPresetModified(true);
        repaint();
    }

    /* a new 4 bar groove: likely on the beat, less likely in between, with
       varied velocity and the odd probability, flam or shift step */
    void randomizeSequence()
    {
        const int density = rnd(0, 2);   // sparse, medium, busy
        static const int onBeat[3] = { 70, 85, 95 }, onEight[3] = { 10, 25, 45 }, onSixteenth[3] = { 4, 10, 22 };
        for (int i = 0; i < LXK_SEQ_STEPS; ++i)
        {
            LxkStep& st = fPattern.steps[i];
            lxkseq_initStep(&st);
            const int pos = i % 4;
            const int p = pos == 0 ? onBeat[density] : pos == 2 ? onEight[density] : onSixteenth[density];
            st.active = (i % 16 == 0) ? 1 : (chance(p) ? 1 : 0);
            st.volume = (uint8_t)(pos == 0 ? rnd(105, 127) : rnd(65, 115));
            if (st.active && pos != 0 && chance(20)) st.prob = (uint8_t)rnd(40, 90);
            if (st.active && chance(8))  st.flam = (uint8_t)rnd(1, 3);
            if (st.active && pos != 0 && chance(10)) st.shift = (uint8_t)(LXK_SHIFT_CENTER + rnd(-3, 3));
        }
        sendPattern();
    }

private:
    FontId fFont = -1;
    float fScale = 1.f;

    float fParams[kParamCount];
    LxkPattern fPattern;
    int fSelStep = 0;
    int fPage = 0;

    std::vector<Section> fSections;
    std::vector<Ctrl> fCtrls;

    int fDrag = -1;
    float fDragStartY = 0.f;
    float fDragStartValue = 0.f;
    int fLastClickCtrl = -1;
    uint fLastClickTime = 0;
    bool fTrigDown = false;
    int fEuclidHits = 4;
    int fEuclidRotate = 0;

    struct Streak { float x, y, len; bool light; int alpha; };
    std::vector<Streak> fStreaks;

    std::vector<PresetEntry> fPresetList;
    int fPresetIndex = 0;
    std::string fPresetName = "Init Kit";
    std::string fPresetPath;          // file of the current preset, empty = factory
    bool fPresetModified = false;
    bool fApplyingPreset = false;
    bool fBrowseSaving = false;
    std::string fBrowseDir, fBrowseName;
    std::mt19937 fRng { (unsigned)std::chrono::steady_clock::now().time_since_epoch().count() };

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LxKickUI)
};

UI* createUI()
{
    return new LxKickUI();
}

END_NAMESPACE_DISTRHO
