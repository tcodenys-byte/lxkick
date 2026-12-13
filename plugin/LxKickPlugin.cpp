/*
 * LxKickPlugin.cpp - DSP side of lxkick
 *
 * Part of lxkick by byte.
 * Copyright (C) 2026 byte
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * The kick voice and the sequencer are the LXR firmware code in engine/.
 * This file connects them to the host: parameters, MIDI notes, pattern state
 * and a 96 ppq clock locked to the host transport (with the LXR shuffle).
 */
#include "DistrhoPlugin.hpp"
#include "LxKickParams.hpp"

#include "kick_engine.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <cmath>
#include <mutex>
#include <string>

START_NAMESPACE_DISTRHO

class LxKickPlugin : public Plugin
{
public:
    LxKickPlugin()
        : Plugin(kParamCount, 0, 2)
    {
        lxk_init(&fEngine, (float)getSampleRate());
        lxkseq_init(&fSeq);

        for (int i = 0; i < KP_NUM; ++i)
            fValues[i] = lxkRawToPlugin(i, lxk_params[i].defRaw);
        fValues[kParamSeqLength] = 16.f;
        fValues[kParamShuffle]   = 0.f;
        fValues[kParamSeqOn]     = 1.f;
        fValues[kParamNotePitch] = 0.f;
        fValues[kParamAudition]  = 0.f;
        fValues[kParamCurStep]   = -1.f;

        char buf[4096];
        lxkseq_serialize(&fSeq.pattern, buf, sizeof(buf));
        fPatternStr = buf;
        fPending = fSeq.pattern;
    }

protected:
    // ---------------------------------------------------------------------------------------------------------
    // Information

    const char* getLabel() const override       { return "lxkick"; }
    const char* getDescription() const override
    {
        return "The kick drum voice and one sequencer lane of the LXR-02 drum machine firmware. "
               "Not affiliated with or endorsed by Erica Synths.";
    }
    const char* getMaker() const override       { return "byte"; }
    const char* getHomePage() const override    { return "https://github.com/tcodenys-byte/lxkick"; }
    const char* getLicense() const override     { return "GPL-3.0-only"; }
    uint32_t getVersion() const override        { return d_version(1, 0, 0); }

    // ---------------------------------------------------------------------------------------------------------
    // Parameters

    void initParameter(uint32_t index, Parameter& p) override
    {
        p.hints = kParameterIsAutomatable | kParameterIsInteger;

        if (index < (uint32_t)KP_NUM)
        {
            const LxkParamInfo& info = lxk_params[index];
            p.name       = info.name;
            p.shortName  = info.label;
            p.symbol     = info.symbol;
            p.groupId    = kPortGroupNone;

            if (info.type == LXK_T_PM63)
            {
                p.ranges.min = -63.f;
                p.ranges.max = 64.f;
            }
            else
            {
                p.ranges.min = 0.f;
                p.ranges.max = (float)info.maxRaw;
            }
            p.ranges.def = lxkRawToPlugin((int)index, info.defRaw);

            if (info.type == LXK_T_MENU || info.type == LXK_T_TARGET)
            {
                const int count = info.maxRaw + 1;
                ParameterEnumerationValue* const values = new ParameterEnumerationValue[count];
                for (int i = 0; i < count; ++i)
                {
                    char text[32];
                    lxk_formatValue((int)index, i, text, sizeof(text));
                    values[i].value = (float)i;
                    values[i].label = text;
                }
                p.enumValues.count = (uint8_t)count;
                p.enumValues.restrictedMode = true;
                p.enumValues.values = values;
            }
            return;
        }

        switch (index)
        {
        case kParamSeqLength:
            p.name = "Track Length";
            p.shortName = "Length";
            p.symbol = "seq_length";
            p.ranges.min = 1.f; p.ranges.max = 64.f; p.ranges.def = 16.f;
            break;
        case kParamShuffle:
            p.name = "Shuffle";
            p.shortName = "Shuffle";
            p.symbol = "shuffle";
            p.ranges.min = 0.f; p.ranges.max = 127.f; p.ranges.def = 0.f;
            break;
        case kParamSeqOn:
            p.hints |= kParameterIsBoolean;
            p.name = "Sequencer On";
            p.shortName = "Seq";
            p.symbol = "seq_on";
            p.ranges.min = 0.f; p.ranges.max = 1.f; p.ranges.def = 1.f;
            break;
        case kParamNotePitch:
            p.hints |= kParameterIsBoolean;
            p.name = "MIDI Note to Pitch";
            p.shortName = "Note>Pitch";
            p.symbol = "note_pitch";
            p.ranges.min = 0.f; p.ranges.max = 1.f; p.ranges.def = 0.f;
            break;
        case kParamAudition:
            p.hints = kParameterIsTrigger;
            p.name = "Trigger";
            p.shortName = "Trig";
            p.symbol = "trigger";
            p.ranges.min = 0.f; p.ranges.max = 1.f; p.ranges.def = 0.f;
            break;
        case kParamCurStep:
            p.hints = kParameterIsOutput | kParameterIsInteger;
            p.name = "Current Step";
            p.shortName = "Step";
            p.symbol = "cur_step";
            p.ranges.min = -1.f; p.ranges.max = 63.f; p.ranges.def = -1.f;
            break;
        }
    }

    float getParameterValue(uint32_t index) const override
    {
        return index < (uint32_t)kParamCount ? fValues[index] : 0.f;
    }

    void setParameterValue(uint32_t index, float value) override
    {
        if (index >= (uint32_t)kParamCount || index == kParamCurStep)
            return;

        fValues[index] = value;

        if (index < (uint32_t)KP_NUM)
        {
            lxk_setParam(&fEngine, (int)index, lxkPluginToRaw((int)index, value));
            return;
        }

        switch (index)
        {
        case kParamAudition:
            if (value > 0.5f)
                fAudition.store(true);
            break;
        default:
            break;
        }
    }

    // ---------------------------------------------------------------------------------------------------------
    // State: the pattern of the sequencer lane

    void initState(uint32_t index, State& state) override
    {
        if (index == 1)
        {
            state.key = LXKICK_STATE_PRESET;
            state.label = "Preset Name";
            state.defaultValue = "Init Kit";
            state.hints = kStateIsHostReadable;
            return;
        }
        if (index != 0)
            return;
        LxkPattern def;
        lxkseq_initPattern(&def);
        char buf[4096];
        lxkseq_serialize(&def, buf, sizeof(buf));
        state.key = LXKICK_STATE_PATTERN;
        state.label = "Pattern";
        state.defaultValue = buf;
        state.hints = kStateIsHostReadable;
    }

    String getState(const char* key) const override
    {
        if (std::strcmp(key, LXKICK_STATE_PRESET) == 0)
        {
            std::lock_guard<std::mutex> lock(fPatternMutex);
            return String(fPresetName.c_str());
        }
        if (std::strcmp(key, LXKICK_STATE_PATTERN) != 0)
            return String();
        std::lock_guard<std::mutex> lock(fPatternMutex);
        return String(fPatternStr.c_str());
    }

    void setState(const char* key, const char* value) override
    {
        if (std::strcmp(key, LXKICK_STATE_PRESET) == 0)
        {
            std::lock_guard<std::mutex> lock(fPatternMutex);
            fPresetName = value;
            return;
        }
        if (std::strcmp(key, LXKICK_STATE_PATTERN) != 0)
            return;
        LxkPattern p;
        if (! lxkseq_deserialize(&p, value))
            return;
        std::lock_guard<std::mutex> lock(fPatternMutex);
        fPending = p;
        fPatternStr = value;
        fPatternPending.store(true);
    }

    // ---------------------------------------------------------------------------------------------------------
    // Audio

    void activate() override
    {
        lxk_setSampleRate(&fEngine, (float)getSampleRate());
        fLastPulse = kNoPulse;
        fWasPlaying = false;
    }

    void sampleRateChanged(double newSampleRate) override
    {
        lxk_setSampleRate(&fEngine, (float)newSampleRate);
    }

    void run(const float**, float** outputs, uint32_t frames,
             const MidiEvent* midiEvents, uint32_t midiEventCount) override
    {
        float* const outL = outputs[0];
        float* const outR = outputs[1];

        // new pattern from the UI or the host
        if (fPatternPending.load())
        {
            std::unique_lock<std::mutex> lock(fPatternMutex, std::try_to_lock);
            if (lock.owns_lock())
            {
                fSeq.pattern = fPending;
                fPatternPending.store(false);
            }
        }
        fSeq.pattern.length = (uint8_t)std::max(1, std::min(64, (int)(fValues[kParamSeqLength] + 0.5f)));

        // ---- host transport -> 96 ppq pulse grid ----
        const TimePosition& tp = getTimePosition();
        const double sr  = getSampleRate();
        const double bpm = tp.bbt.beatsPerMinute > 1.0 ? tp.bbt.beatsPerMinute : 120.0;
        lxk_setTempo(&fEngine, (float)bpm);

        const bool running = tp.playing && fValues[kParamSeqOn] > 0.5f;
        const double qnPerSample = bpm / 60.0 / sr;
        double qn0 = 0.0;
        if (running)
        {
            if (tp.bbt.valid && tp.bbt.beatType > 0.f)
                qn0 = ((tp.bbt.bar - 1) * (double)tp.bbt.beatsPerBar + (tp.bbt.beat - 1)
                       + tp.bbt.tick / tp.bbt.ticksPerBeat) * 4.0 / tp.bbt.beatType;
            else
                qn0 = (double)tp.frame / sr * bpm / 60.0;
        }
        fSwing = fValues[kParamShuffle] / 127.0 * (16.0 / LXK_PULSES_PER_STEP);

        if (! running)
        {
            if (fWasPlaying)
            {
                lxk_clearLocks(&fEngine);
                fSeq.stepIndex = -1;
            }
            fLastPulse = kNoPulse;
            fValues[kParamCurStep] = -1.f;
        }
        else
        {
            // detect start, locate and loop jumps
            const int64_t g0 = pulseAt(qn0);
            if (fLastPulse == kNoPulse || g0 < fLastPulse || g0 > fLastPulse + 2 * LXK_PULSES_PER_STEP)
            {
                // starting right on a pulse: play it, else wait for the next one
                const double start = pulseStartQn(g0);
                fLastPulse = (qn0 - start) * 4.0 * LXK_PULSES_PER_STEP < 0.5 ? g0 - 1 : g0;
                const int64_t n = floorDiv(g0, LXK_PULSES_PER_STEP);
                lxkseq_locate(&fSeq, n >= 0 ? (int)(n % fSeq.pattern.length) : -1);
            }
        }
        fWasPlaying = running;

        // ---- events in time order: MIDI notes and sequencer pulses ----
        uint32_t pos = 0;
        uint32_t midiIndex = 0;

        if (fAudition.exchange(false))
            trigger(127, LXK_DEFAULT_NOTE, nullptr);

        for (;;)
        {
            uint32_t nextMidi = frames;
            if (midiIndex < midiEventCount)
                nextMidi = std::min(midiEvents[midiIndex].frame, frames - 1);

            uint32_t nextPulse = frames;
            int64_t pulse = 0;
            if (running)
            {
                pulse = fLastPulse + 1;
                const double offset = (pulseStartQn(pulse) - qn0) / qnPerSample;
                if (offset < (double)frames)
                    nextPulse = offset <= 0.0 ? 0u : (uint32_t)std::ceil(offset - 1e-9);
                if (nextPulse >= frames)
                    nextPulse = frames;
            }

            const uint32_t next = std::min(std::min(nextMidi, nextPulse), frames);
            if (next > pos)
            {
                lxk_render(&fEngine, outL + pos, outR + pos, next - pos);
                pos = next;
            }
            if (pos >= frames)
                break;

            if (nextMidi <= nextPulse && midiIndex < midiEventCount)
            {
                handleMidi(midiEvents[midiIndex++]);
            }
            else if (nextPulse < frames)
            {
                handlePulse(pulse);
                fLastPulse = pulse;
            }
        }
    }

private:
    static constexpr int64_t kNoPulse = INT64_MIN;

    static int64_t floorDiv(int64_t a, int64_t b)
    {
        int64_t q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0)))
            --q;
        return q;
    }

    /* Start of pulse g in quarter notes. Odd 16th steps are delayed by the
       shuffle (up to 16 of 24 pulses, as on the LXR) and their pulses
       squeezed into the rest of the step. */
    double pulseStartQn(int64_t g) const
    {
        const int64_t n = floorDiv(g, LXK_PULSES_PER_STEP);
        const int k = (int)(g - n * LXK_PULSES_PER_STEP);
        double u = k / (double)LXK_PULSES_PER_STEP;
        if ((n & 1) != 0 && fSwing > 0.0)
            u = fSwing + u * (1.0 - fSwing);
        return (n + u) / 4.0;
    }

    int64_t pulseAt(double qn) const
    {
        const double s = qn * 4.0;
        const int64_t n = (int64_t)std::floor(s);
        double u = s - (double)n;
        if ((n & 1) != 0 && fSwing > 0.0)
        {
            if (u < fSwing)
                return n * LXK_PULSES_PER_STEP - 1;      // still the last pulse of the previous step
            u = (u - fSwing) / (1.0 - fSwing);
        }
        int k = (int)std::floor(u * LXK_PULSES_PER_STEP);
        if (k > LXK_PULSES_PER_STEP - 1) k = LXK_PULSES_PER_STEP - 1;
        return n * LXK_PULSES_PER_STEP + k;
    }

    void handlePulse(int64_t g)
    {
        const int64_t n = floorDiv(g, LXK_PULSES_PER_STEP);
        const int k = (int)(g - n * LXK_PULSES_PER_STEP);
        if (n < 0)
            return;                                     // count-in before bar 1

        if (k == 0)
            lxkseq_enterStep(&fSeq, (int)(n % fSeq.pattern.length));

        if (fSeq.stepIndex < 0)
            return;

        lxkseq_processPulse(&fSeq, (uint8_t)k, &LxKickPlugin::seqTrigger, this);
        fValues[kParamCurStep] = (float)fSeq.stepIndex;
    }

    static void seqTrigger(void* user, uint8_t velocity, uint8_t note, const LxkStep* step)
    {
        static_cast<LxKickPlugin*>(user)->trigger(velocity, note, step);
    }

    void trigger(uint8_t velocity, uint8_t note, const LxkStep* step)
    {
        if (step != nullptr)
            lxk_trigger(&fEngine, velocity, note, step->lockTarget, step->lockValue);
        else
            lxk_trigger(&fEngine, velocity, note, nullptr, nullptr);
    }

    void handleMidi(const MidiEvent& ev)
    {
        if (ev.size < 3)
            return;
        const uint8_t* const d = ev.size > MidiEvent::kDataSize ? ev.dataExt : ev.data;
        if ((d[0] & 0xF0) == 0x90 && d[2] > 0)
        {
            const uint8_t note = fValues[kParamNotePitch] > 0.5f ? d[1] : LXK_DEFAULT_NOTE;
            trigger(d[2], note, nullptr);
        }
    }

    LxKickEngine fEngine;
    LxkSeq fSeq;

    float fValues[kParamCount];
    std::atomic<bool> fAudition { false };

    mutable std::mutex fPatternMutex;
    std::string fPatternStr;
    std::string fPresetName { "Init Kit" };
    LxkPattern fPending;
    std::atomic<bool> fPatternPending { false };

    int64_t fLastPulse = kNoPulse;
    bool fWasPlaying = false;
    double fSwing = 0.0;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LxKickPlugin)
};

Plugin* createPlugin()
{
    return new LxKickPlugin();
}

END_NAMESPACE_DISTRHO
