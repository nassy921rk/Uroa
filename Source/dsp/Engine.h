// 声の通り道: 入力 → KERO → SHAPE → STACK → WORN → HAZE → 出力
// (JUCE を使わないので、単体でテストできます)
#pragma once
#include "Effects.h"
#include "Voice.h"
#include "../Params.h"

namespace uro
{

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = static_cast<float> (sampleRate);
        voice.prepare (sr); voice.setMode (params.mode < 0.5f);
        air.prepare (sr); doubler.prepare (sr); tape.prepare (sr); radio.prepare (sr); haze.prepare (sr); crumble.reset();
        for (auto& s : smooth) s.setTime (0.015f, sr);
        snapToParams();
    }

    void setParams (const Params& newParams)
    {
        const bool modeChanged = (newParams.mode < 0.5f) != (params.mode < 0.5f);
        params = newParams;
        if (modeChanged) voice.setMode (params.mode < 0.5f);
        for (int i = 0; i < kNumParams; ++i) smooth[i].target = params.*(kParams[i].field);
        haze.time.target = params.time;
    }

    void snapToParams()
    {
        for (int i = 0; i < kNumParams; ++i) smooth[i].snap (params.*(kParams[i].field));
        haze.time.snap (params.time);
    }

    // 音をすぐ止める(余韻も消す)
    void reset() { voice.reset(); air.reset(); doubler.reset(); tape.reset(); radio.reset(); haze.reset(); crumble.reset(); }

    int getLatency() const        { return voice.getDelay(); }
    float getFrequency() const    { return voice.getFrequency(); }
    float getInputPeak() const    { return inPeak; }
    float getOutputPeak() const   { return outPeak; }

    // inL/inR と outL/outR は同じ場所でもかまいません
    void process (const float* inL, const float* inR, float* outL, float* outR, int count)
    {
        inPeak = outPeak = 0.0f;
        const int source = static_cast<int> (params.inSource + 0.5f);
        const bool radioMode = params.wornMode > 0.5f;

        for (int n = 0; n < count; ++n)
        {
            float v[kNumParams];
            for (int i = 0; i < kNumParams; ++i) v[i] = smooth[i].next();

            float a = inL[n], b = inR != nullptr ? inR[n] : inL[n];
            if (! std::isfinite (a)) a = 0.0f;
            if (! std::isfinite (b)) b = 0.0f;
            float x = source == 0 ? a : source == 1 ? b : (a + b) * 0.5f;
            x *= std::pow (10.0f, v[p_input] / 20.0f);
            inPeak = std::max (inPeak, std::fabs (x));

            const bool kero = params.keroOn > 0.5f;
            const float pitch = std::round (params.pitch);
            const bool shaped = v[p_shapeOn] > 0.001f && (std::fabs (pitch) > 0.5f || std::fabs (v[p_formant]) > 0.005f);
            const float pitchRatio = params.shapeOn > 0.5f ? std::exp2 (pitch / 12.0f) : 1.0f;
            const float formant = std::exp2 ((params.shapeOn > 0.5f ? v[p_formant] : 0.0f) * 0.42f);

            VoiceShifter::Settings s;
            s.kero = kero; s.key = static_cast<int> (params.key + 0.5f); s.snap = v[p_snap]; s.amount = v[p_amount];
            s.ratio[1] = pitchRatio;        s.formant[1] = formant;
            s.ratio[2] = pitchRatio * 0.5f; s.formant[2] = formant;
            s.ratio[3] = pitchRatio * 2.0f; s.formant[3] = formant;
            s.use[0] = kero;
            s.use[1] = shaped;
            s.use[2] = v[p_stackOn] > 0.001f && v[p_low] > 0.001f;
            s.use[3] = v[p_stackOn] > 0.001f && v[p_high] > 0.001f;

            float dry;
            std::array<float, kNumVoices> voices;
            voice.process (x, s, dry, voices);

            float main = kero ? voices[0] : dry;
            if (shaped) main = lerp (main, voices[1], v[p_shapeMix] * v[p_shapeOn]);
            main = lerp (main, air.process (main, v[p_air]), v[p_shapeOn]);

            // STACK
            float l = main, r = main;
            {
                const float on = v[p_stackOn], wide = v[p_wide];
                float da, db;
                doubler.process (main, da, db, 0.5f + 0.5f * wide, sr);
                const float amount = v[p_doubled] * on * 0.75f;
                const float lo = voices[2] * v[p_low] * on * 0.8f, hi = voices[3] * v[p_high] * on * 0.6f;
                const float own = 0.5f + 0.5f * wide, other = 1.0f - own;
                const float level = 1.0f / (1.0f + 0.35f * amount);
                l = (main + amount * (da * own + db * other) + lo * (1.0f + 0.3f * wide) + hi * (1.0f - 0.5f * wide)) * level;
                r = (main + amount * (db * own + da * other) + lo * (1.0f - 0.3f * wide) + hi * (1.0f + 0.5f * wide)) * level;
            }

            const float fade = v[p_fade];

            // WORN(FADE を上げると、WORN が OFF でも傷みが混ざる)
            {
                const float on = v[p_wornOn];
                const float amount = std::max (on, clampf (fade * 100.0f, 0.0f, 1.0f));
                const float wobble = clampf (v[p_wobble] * on + fade * 0.55f, 0.0f, 1.0f);
                const float rot    = clampf (v[p_rot] * on + fade * 0.6f, 0.0f, 1.0f);
                const float muffle = clampf (v[p_muffle] * on + fade * 0.25f, 0.0f, 1.0f);
                float wl = l, wr = r;
                if (radioMode) radio.process (wl, wr, wobble, rot, muffle, v[p_hiss] * on, sr);
                else           tape.process (wl, wr, wobble, rot, muffle, v[p_hiss] * on, sr);
                l = lerp (l, wl, amount);
                r = lerp (r, wr, amount);
            }

            crumble.process (l, r, fade * fade * 0.8f, sr);

            // HAZE(OFF にしても余韻は残る)
            haze.process (l, r, v[p_hazeOn], v[p_repeat], v[p_space], v[p_hazeMix], sr);

            const float outGain = std::pow (10.0f, v[p_output] / 20.0f);
            l = ceiling (l * outGain);
            r = ceiling (r * outGain);
            outPeak = std::max (outPeak, std::max (std::fabs (l), std::fabs (r)));
            outL[n] = outR != nullptr ? l : (l + r) * 0.5f;
            if (outR != nullptr) outR[n] = r;
        }
    }

private:
    // 0.9 までは素通し。それより大きい音だけをなめらかに抑える(必ず 1 未満)
    static float ceiling (float x)
    {
        const float a = std::fabs (x);
        if (a <= 0.9f) return x;
        const float y = 0.9f + 0.099f * std::tanh ((a - 0.9f) / 0.099f);
        return x < 0.0f ? -y : y;
    }

    float sr = 44100.0f, inPeak = 0.0f, outPeak = 0.0f;
    Params params;
    Smooth smooth[kNumParams];
    VoiceShifter voice;
    Air air;
    Doubler doubler;
    Tape tape;
    Radio radio;
    Haze haze;
    Crumble crumble;
};

} // namespace uro
