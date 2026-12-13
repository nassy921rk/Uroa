// 他のシリーズ作(MOYARI)から持ってきた効果: TAPE / HAZE / 目の粗さ
#pragma once
#include "Common.h"

namespace uro
{

// 2次のローパス(歪みの折り返しノイズを抑える)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void lowpass (float hz, float q, float sr)
    {
        const float w = kTwoPi * std::min (hz, sr * 0.45f) / sr;
        const float cw = std::cos (w), alpha = std::sin (w) / (2.0f * q), a0 = 1.0f + alpha;
        b0 = (1.0f - cw) * 0.5f / a0; b1 = (1.0f - cw) / a0; b2 = b0;
        a1 = -2.0f * cw / a0; a2 = (1.0f - alpha) / a0;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = flush (b1 * x - a1 * y + z2);
        z2 = flush (b2 * x - a2 * y);
        return y;
    }
    void reset() { z1 = z2 = 0.0f; }
};

// TAPE: 音程のよれ、ときどき遠のく音、こもり、砂嵐
struct Tape
{
    DelayLine lineL, lineR;
    OnePoleLP toneL, toneR, muffleL, muffleR, hissLp, hissHp;
    Random rng;
    float follow = 0.0f;
    float wowPhase = 0.0f, flutterPhase = 0.0f;
    float randomValue = 0.0f, randomTarget = 0.0f, dip = 0.0f, dipTarget = 0.0f;
    int randomCount = 0, dipCount = 0;

    void prepare (float sr)
    {
        const int n = static_cast<int> (sr * 0.03f);
        lineL.prepare (n); lineR.prepare (n);
        hissLp.setCutoff (7000.0f, sr); hissHp.setCutoff (1500.0f, sr);
        reset();
    }
    void reset()
    {
        lineL.reset(); lineR.reset(); toneL.reset(); toneR.reset(); muffleL.reset(); muffleR.reset();
        hissLp.reset(); hissHp.reset(); follow = 0.0f;
        dip = dipTarget = randomValue = randomTarget = 0.0f; dipCount = randomCount = 0;
    }

    void process (float& l, float& r, float wobble, float rot, float muffle, float hiss, float sr)
    {
        if (--randomCount <= 0)
        {
            randomCount = static_cast<int> (sr * (0.15f + 0.5f * rng.next01()));
            randomTarget = rng.nextBipolar();
        }
        randomValue += (5.0f / sr) * (randomTarget - randomValue);
        wowPhase     = wrap01 (wowPhase + (0.55f + 0.2f * randomValue) / sr);
        flutterPhase = wrap01 (flutterPhase + 6.7f / sr);

        const float depth = wobble * 0.0035f * sr;
        const float mod = 0.75f * std::sin (kTwoPi * wowPhase) + 0.04f * std::sin (kTwoPi * flutterPhase) + 0.35f * randomValue;
        const float delay = std::max (1.0f, 1.0f + depth * (1.2f + mod));
        lineL.push (l); lineR.push (r);
        l = lineL.read (delay); r = lineR.read (delay);

        if (--dipCount <= 0)
        {
            dipCount = static_cast<int> (sr * (0.08f + 0.35f * rng.next01()));
            dipTarget = rng.next01() < rot * 0.35f ? 0.4f + 0.6f * rng.next01() : 0.0f;
        }
        dip += (30.0f / sr) * (dipTarget - dip);
        const float volume = 1.0f - dip * rot * 0.75f;
        toneL.setCutoff (18000.0f * std::pow (0.2f, rot) * (1.0f - 0.7f * dip * rot), sr); toneR.a = toneL.a;
        const float wet = std::min (1.0f, rot * 3.0f);
        l = lerp (l, toneL.process (l), wet) * volume;
        r = lerp (r, toneR.process (r), wet) * volume * (1.0f - 0.15f * dip * rot);

        muffleL.setCutoff (16000.0f * std::pow (0.07f, muffle), sr); muffleR.a = muffleL.a;
        const float mw = std::min (1.0f, muffle * 4.0f);
        l = lerp (l, muffleL.process (l), mw);
        r = lerp (r, muffleR.process (r), mw);

        // 砂嵐は、声が入っているときだけ(黙るとゆっくり消える)
        const float in = std::fabs (l) + std::fabs (r);
        follow = in > follow ? in : flush (follow * (1.0f - 1.0f / (0.7f * sr)));
        float n = hissLp.process (rng.nextBipolar());
        n -= hissHp.process (n);
        n *= hiss * hiss * 0.08f * std::min (1.0f, follow * 8.0f);
        l += n; r += n;
    }
};

// HAZE: 曇っていくこだま + 広い部屋の残響。send を 0 にすると、余韻だけが残ります
struct Haze
{
    struct Comb
    {
        DelayLine line; float length = 1.0f, store = 0.0f;
        float process (float x, float feedback, float damp)
        {
            const float y = line.read (length);
            store = flush (y * (1.0f - damp) + store * damp);
            line.push (flush (x + store * feedback));
            return y;
        }
    };
    struct AllPass
    {
        DelayLine line; float length = 1.0f;
        float process (float x)
        {
            const float y = line.read (length);
            line.push (flush (x + y * 0.5f));
            return y - x;
        }
    };

    DelayLine echoL, echoR;
    OnePoleLP lpL, lpR, hpL, hpR;
    Smooth time;
    Comb combs[2][8];
    AllPass passes[2][4];

    void prepare (float sr)
    {
        const int n = static_cast<int> (sr * 1.05f);
        echoL.prepare (n); echoR.prepare (n);
        lpL.setCutoff (2800.0f, sr); lpR.a = lpL.a;
        hpL.setCutoff (180.0f, sr);  hpR.a = hpL.a;
        time.setTime (0.25f, sr);
        const int combTunes[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        const int passTunes[4] = { 556, 441, 341, 225 };
        for (int c = 0; c < 2; ++c)
        {
            for (int i = 0; i < 8; ++i)
            {
                combs[c][i].length = std::floor (static_cast<float> (combTunes[i] + c * 23) * sr / 44100.0f);
                combs[c][i].line.prepare (static_cast<int> (combs[c][i].length) + 1);
            }
            for (int i = 0; i < 4; ++i)
            {
                passes[c][i].length = std::floor (static_cast<float> (passTunes[i] + c * 23) * sr / 44100.0f);
                passes[c][i].line.prepare (static_cast<int> (passes[c][i].length) + 1);
            }
        }
        reset();
    }
    void reset()
    {
        echoL.reset(); echoR.reset(); lpL.reset(); lpR.reset(); hpL.reset(); hpR.reset();
        for (auto& ch : combs)  for (auto& c : ch) { c.line.reset(); c.store = 0.0f; }
        for (auto& ch : passes) for (auto& p : ch) p.line.reset();
    }

    void process (float& l, float& r, float send, float repeat, float space, float mix, float sr)
    {
        const float d = time.next() * 0.001f * sr;
        const float eL = echoL.read (d), eR = echoR.read (d);
        float fbL = lpL.process (eL); fbL -= hpL.process (fbL);
        float fbR = lpR.process (eR); fbR -= hpR.process (fbR);
        echoL.push (flush (softClip ((l + r) * 0.5f * send + fbR * repeat)));
        echoR.push (flush (softClip (fbL * repeat)));

        const float input = ((l + r) * send + (eL + eR) * mix * 0.6f) * 0.015f;
        const float feedback = 0.72f + 0.26f * space;
        float wet[2] = { 0.0f, 0.0f };
        for (int c = 0; c < 2; ++c)
        {
            for (auto& comb : combs[c]) wet[c] += comb.process (input, feedback, 0.35f);
            for (auto& p : passes[c])   wet[c] = p.process (wet[c]);
        }

        const float dry = 1.0f - 0.35f * mix * send;
        l = l * dry + (eL * 0.7f + wet[0] * 1.2f) * mix;
        r = r * dry + (eR * 0.7f + wet[1] * 1.2f) * mix;
    }
};

// FADE で加える、音の目の粗さ
struct Crumble
{
    float phase = 1.0f, heldL = 0.0f, heldR = 0.0f;
    OnePoleLP smoothL, smoothR;

    void reset() { phase = 1.0f; heldL = heldR = 0.0f; smoothL.reset(); smoothR.reset(); }

    void process (float& l, float& r, float amount, float sr)
    {
        if (amount <= 0.001f) { heldL = l; heldR = r; smoothL.z = l; smoothR.z = r; return; }
        const float rate = 40000.0f * std::pow (7000.0f / 40000.0f, amount);
        phase += rate / sr;
        if (phase >= 1.0f)
        {
            phase -= std::floor (phase);
            const float levels = std::exp2 (lerp (14.0f, 7.0f, amount));
            heldL = std::floor (l * levels + 0.5f) / levels;
            heldR = std::floor (r * levels + 0.5f) / levels;
        }
        smoothL.setCutoff (rate * 0.9f, sr); smoothR.a = smoothL.a;
        const float wet = std::min (1.0f, amount * 3.0f);
        l = lerp (l, smoothL.process (heldL), wet);
        r = lerp (r, smoothR.process (heldR), wet);
    }
};

} // namespace uro
