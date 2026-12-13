// UROA だけの効果: AIR(息っぽさ) / DOUBLE(声の重ね) / RADIO(古いラジオ)
#pragma once
#include "Shared.h"

namespace uro
{

struct Air
{
    OnePoleLP split, noiseLo, follow;
    Random rng;
    void prepare (float sr) { split.setCutoff (3500.0f, sr); noiseLo.setCutoff (4500.0f, sr); follow.setCutoff (30.0f, sr); reset(); }
    void reset() { split.reset(); noiseLo.reset(); follow.reset(); }
    float process (float x, float amount)
    {
        const float high = x - split.process (x);
        const float level = follow.process (std::fabs (x));
        float n = rng.nextBipolar();
        n -= noiseLo.process (n);
        return x + amount * (high * 1.2f + n * level * 0.55f);
    }
};

// 少し遅れて、少し音程がずれた声を左右に置く
struct Doubler
{
    DelayLine line;
    float phase[2] = { 0.0f, 0.37f };
    void prepare (float sr) { line.prepare (static_cast<int> (sr * 0.06f)); reset(); }
    void reset() { line.reset(); }
    void process (float x, float& a, float& b, float spread, float sr)
    {
        line.push (x);
        const float base[2] = { 0.017f, 0.029f }, hz[2] = { 0.53f, 0.71f };
        float out[2];
        for (int i = 0; i < 2; ++i)
        {
            phase[i] = wrap01 (phase[i] + hz[i] / sr);
            out[i] = line.read ((base[i] + 0.0022f * spread * std::sin (kTwoPi * phase[i])) * sr);
        }
        a = out[0]; b = out[1];
    }
};

struct Radio
{
    Biquad low1, low2;
    OnePoleLP high1, high2, hissLp;
    DelayLine lineL, lineR;
    Random rng;
    float follow = 0.0f, fadePhase = 0.0f, driftPhase = 0.0f, crackle = 0.0f;

    void prepare (float sr) { lineL.prepare (static_cast<int> (sr * 0.02f)); lineR.prepare (static_cast<int> (sr * 0.02f)); hissLp.setCutoff (4000.0f, sr); reset(); }
    void reset()
    {
        low1.reset(); low2.reset(); high1.reset(); high2.reset(); hissLp.reset(); lineL.reset(); lineR.reset();
        follow = crackle = 0.0f;
    }

    // wobble: 電波がふらつく / rot: 歪んで割れる / muffle: 帯域がせまい / hiss: ザー・パチパチ
    void process (float& l, float& r, float wobble, float rot, float muffle, float hiss, float sr)
    {
        fadePhase = wrap01 (fadePhase + 0.31f / sr);
        driftPhase = wrap01 (driftPhase + 0.83f / sr);
        lineL.push (l); lineR.push (r);
        const float delay = 1.0f + wobble * 0.0022f * sr * (1.0f + std::sin (kTwoPi * driftPhase));
        float x = (lineL.read (delay) + lineR.read (delay)) * 0.5f;

        high1.setCutoff (300.0f + 350.0f * muffle, sr); high2.a = high1.a;
        x -= high1.process (x);
        x -= high2.process (x);
        const float top = 4200.0f * std::pow (0.45f, muffle);
        low1.lowpass (top, 0.9f, sr); low2.lowpass (top, 0.9f, sr);

        const float gain = 1.6f + rot * rot * 14.0f;
        x = softClip (x * gain) / (1.0f + (gain - 1.0f) * 0.35f) * 1.25f;
        x = low2.process (low1.process (x));

        const float s = 0.5f + 0.5f * std::sin (kTwoPi * fadePhase) * std::sin (kTwoPi * driftPhase * 0.37f);
        x *= 1.0f - wobble * 0.55f * s * s;

        follow = std::fabs (x) > follow ? std::fabs (x) : flush (follow * (1.0f - 1.0f / (0.7f * sr)));
        if (rng.next01() < 14.0f / sr) crackle = rng.nextBipolar();
        crackle = flush (crackle * 0.985f);
        const float n = hissLp.process (rng.nextBipolar()) * hiss * hiss * 0.12f + crackle * hiss * 0.25f;
        x += n * std::min (1.0f, follow * 8.0f);
        l = r = x;
    }
};

} // namespace uro
