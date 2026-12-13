// 音の部分の自動テスト(JUCE なし)。引数にフォルダーを渡すと、試聴用の WAV も書き出します
#include <cstdio>
#include <string>
#include <vector>
#include "../Source/dsp/Engine.h"
#include "../Source/Presets.h"

using namespace uro;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    if (! ok) { ++failures; std::printf ("FAIL: %s\n", what.c_str()); }
}

// 「あ」に近い声を計算で作る: 声帯のパルス + 口の響き3つ
static std::vector<float> voice (double sr, double seconds, float f0, float vibrato = 0.0f)
{
    std::vector<float> out (static_cast<size_t> (sr * seconds), 0.0f);
    const float formants[3] = { 730.0f, 1090.0f, 2440.0f }, widths[3] = { 90.0f, 110.0f, 160.0f }, gains[3] = { 1.0f, 0.5f, 0.25f };
    float y1[3] = {}, y2[3] = {}, phase = 0.0f;
    for (size_t i = 0; i < out.size(); ++i)
    {
        const float hz = f0 * std::exp2 (vibrato / 12.0f * std::sin (kTwoPi * 5.0f * static_cast<float> (i) / static_cast<float> (sr)));
        phase += hz / static_cast<float> (sr);
        float pulse = 0.0f;
        if (phase >= 1.0f) { phase -= 1.0f; pulse = 1.0f; }
        float sum = 0.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float r = std::exp (-kPi * widths[k] / static_cast<float> (sr));
            const float y = pulse + 2.0f * r * std::cos (kTwoPi * formants[k] / static_cast<float> (sr)) * y1[k] - r * r * y2[k];
            y2[k] = y1[k]; y1[k] = y;
            sum += y * gains[k];
        }
        out[i] = sum * 0.07f * 48000.0f / static_cast<float> (sr);
    }
    return out;
}

struct Stereo { std::vector<float> l, r; };

static Stereo run (const Params& p, const std::vector<float>& in, double sr)
{
    Engine e;
    e.setParams (p);
    e.prepare (sr);
    Stereo o { std::vector<float> (in.size()), std::vector<float> (in.size()) };
    for (size_t at = 0; at < in.size(); at += 256)
    {
        const int n = static_cast<int> (std::min<size_t> (256, in.size() - at));
        e.process (in.data() + at, in.data() + at, o.l.data() + at, o.r.data() + at, n);
    }
    return o;
}
static int latencyOf (const Params& p, double sr) { Engine e; e.setParams (p); e.prepare (sr); return e.getLatency(); }

static float peak (const std::vector<float>& v) { float m = 0; for (float x : v) m = std::max (m, std::fabs (x)); return m; }
static float rms (const std::vector<float>& v, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < v.size(); ++i) s += double (v[i]) * v[i]; return float (std::sqrt (s / double (v.size() - from)));
}
static bool finite (const Stereo& s)
{
    for (float x : s.l) if (! std::isfinite (x)) return false;
    for (float x : s.r) if (! std::isfinite (x)) return false;
    return true;
}
// 自己相関で音の高さを測る
static float pitchOf (const std::vector<float>& v, double sr, size_t from, float lowest = 50.0f, float highest = 1000.0f)
{
    const int n = std::min (8192, int (v.size() - from) - int (sr / lowest) - 2), lo = int (sr / highest), hi = int (sr / lowest);
    std::vector<double> c (size_t (hi + 2), 0.0);
    double best = 0; 
    for (int lag = lo; lag <= hi + 1; ++lag)
    {
        double xy = 0, xx = 1e-12, yy = 1e-12;
        for (int i = 0; i < n; ++i) { const double a = v[from + size_t (i)], b = v[from + size_t (i + lag)]; xy += a * b; xx += a * a; yy += b * b; }
        c[size_t (lag)] = xy / std::sqrt (xx * yy);
        best = std::max (best, c[size_t (lag)]);
    }
    for (int lag = lo + 1; lag <= hi; ++lag)
        if (c[size_t (lag)] > best * 0.92 && c[size_t (lag)] >= c[size_t (lag - 1)] && c[size_t (lag)] >= c[size_t (lag + 1)])
        {
            const double a = c[size_t (lag - 1)], b = c[size_t (lag)], d = c[size_t (lag + 1)];
            return float (sr / (lag + 0.5 * (a - d) / (a - 2 * b + d)));
        }
    return 0;
}
static float cents (float a, float b) { return 1200.0f * std::log2 (a / b); }

static Params allOff()
{
    Params p; p.keroOn = p.shapeOn = p.stackOn = p.wornOn = p.hazeOn = 0; p.fade = 0; return p;
}
static Params fromPreset (int i)
{
    Params p;
    for (int k = 0; k < kNumPresetParams; ++k) p.*(kParams[k].field) = kPresets[i].values[k];
    return p;
}

static void writeWav (const std::string& path, const Stereo& s, int sr)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return;
    const std::uint32_t bytes = static_cast<std::uint32_t> (s.l.size() * 4);
    auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (std::uint32_t (sr)); u32 (std::uint32_t (sr * 4)); u16 (4); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (size_t i = 0; i < s.l.size(); ++i)
    {
        u16 (std::uint16_t (std::int16_t (clampf (s.l[i], -1, 1) * 32767)));
        u16 (std::uint16_t (std::int16_t (clampf (s.r[i], -1, 1) * 32767)));
    }
    std::fclose (f);
}

int main (int argc, char** argv)
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    for (float mode : { 0.0f, 1.0f })
    {
        const std::string tag = " (" + std::to_string (int (sr)) + (mode < 0.5f ? " LIVE)" : " MIX)");
        const auto in = voice (sr, 1.5, 220.0f);
        const size_t from = size_t (sr * 0.5);

        // 全部 OFF なら、遅れるだけでそのまま通る
        {
            Params p = allOff(); p.mode = mode;
            const auto o = run (p, in, sr);
            const int d = latencyOf (p, sr);
            float worst = 0;
            for (size_t i = size_t (d); i < in.size(); ++i) worst = std::max (worst, std::fabs (o.l[i] - in[i - size_t (d)]));
            check (worst < 1.0e-6f, "all off passes the voice unchanged" + tag);
            if (sr == 48000.0) std::printf ("latency %s %.1f ms\n", mode < 0.5f ? "LIVE" : "MIX ", d * 1000.0 / sr);
        }
        // PITCH: 指定した半音だけ上下する
        for (float st : { -12.0f, -5.0f, 3.0f, 7.0f, 12.0f })
        {
            Params p = allOff(); p.mode = mode; p.shapeOn = 1; p.pitch = st; p.air = 0;
            const auto o = run (p, in, sr);
            const float f = pitchOf (o.l, sr, from), want = 220.0f * std::exp2 (st / 12.0f);
            check (std::fabs (cents (f, want)) < 25.0f, "pitch " + std::to_string (int (st)) + " gave " + std::to_string (f) + tag);
            const float ratio = rms (o.l, from) / rms (in, from);
            check (ratio > 0.35f && ratio < 2.0f, "pitch loudness " + std::to_string (ratio) + tag);
        }
        // KERO: ずれた声が、半音の位置に吸い付く。キーを選ぶと音階の音になる
        {
            const auto off = voice (sr, 1.5, 227.0f);   // A3 より 54 セント高い → A#3
            Params p = allOff(); p.mode = mode; p.keroOn = 1; p.snap = 1;
            float f = pitchOf (run (p, off, sr).l, sr, from);
            check (std::fabs (cents (f, 233.08f)) < 12.0f, "kero chroma gave " + std::to_string (f) + tag);
            p.key = 1;                                  // C MAJ には A# がないので A
            f = pitchOf (run (p, off, sr).l, sr, from);
            check (std::fabs (cents (f, 220.0f)) < 12.0f, "kero C major gave " + std::to_string (f) + tag);
        }
        // LOW / HIGH: 1オクターブ下と上が足される
        {
            Params p = allOff(); p.mode = mode; p.stackOn = 1; p.doubled = 0; p.low = 1;
            const auto o = run (p, in, sr);
            check (std::fabs (cents (pitchOf (o.l, sr, from), 110.0f)) < 30.0f, "octave down is added" + tag);
        }
    }

    const double sr = 48000.0;
    // ビブラートのある声・低い声・高い声・無音・雑音でも壊れない
    {
        std::vector<float> noise (48000); Random rng; for (auto& x : noise) x = rng.nextBipolar() * 0.5f;
        const std::vector<std::vector<float>> inputs = { voice (sr, 2.0, 196.0f, 1.0f), voice (sr, 1.0, 72.0f), voice (sr, 1.0, 880.0f),
                                                          std::vector<float> (48000, 0.0f), noise, std::vector<float> (48000, 1.0f) };
        for (int i = 0; i < kNumPresets; ++i)
            for (float mode : { 0.0f, 1.0f })
            {
                Params p = fromPreset (i); p.mode = mode;
                for (const auto& in : inputs)
                {
                    const auto o = run (p, in, sr);
                    check (finite (o) && peak (o.l) < 1.0f && peak (o.r) < 1.0f, std::string ("finite and below full scale: ") + kPresets[i].name);
                }
                const auto quiet = run (p, inputs[3], sr);
                check (peak (quiet.l) < 1.0e-4f, std::string ("silent in, silent out: ") + kPresets[i].name);
                const auto loud = run (p, inputs[0], sr);
                const float level = rms (loud.l, 24000) / rms (inputs[0], 24000);
                check (level > 0.15f && level < 4.0f, std::string ("preset loudness ") + kPresets[i].name + " " + std::to_string (level));
            }
    }
    // それぞれの効果が、実際に音を変える
    {
        const auto in = voice (sr, 2.0, 220.0f);
        const auto base = run (allOff(), in, sr);
        auto differs = [&] (Params p, const char* name)
        {
            const auto o = run (p, in, sr);
            std::vector<float> d (in.size()); for (size_t i = 0; i < in.size(); ++i) d[i] = o.l[i] - base.l[i];
            check (rms (d, 24000) > 0.003f, std::string (name) + " changes the sound");
        };
        Params p = allOff(); p.shapeOn = 1; p.air = 1; differs (p, "AIR");
        p = allOff(); p.shapeOn = 1; p.air = 0; p.formant = 0.8f; differs (p, "FORMANT");
        p = allOff(); p.stackOn = 1; differs (p, "DOUBLE");
        p = allOff(); p.wornOn = 1; differs (p, "TAPE");
        p = allOff(); p.wornOn = 1; p.wornMode = 1; differs (p, "RADIO");
        p = allOff(); p.hazeOn = 1; differs (p, "HAZE");
        p = allOff(); p.fade = 0.8f; differs (p, "FADE");
    }

    // 音のなめらかさ: ずらした声や KERO の声が、ざらついていないか(1周期ごとの似かた)
    for (float mode : { 0.0f, 1.0f })
    for (float f0 : { 110.0f, 165.0f, 262.0f, 440.0f, 620.0f })
    for (float st : { -5.0f, 0.0f, 4.0f })
    {
        const auto in = voice (sr, 2.0, f0);
        Params p = allOff(); p.mode = mode; p.shapeOn = 1; p.air = 0; p.pitch = st; p.formant = st == 0.0f ? 0.3f : 0.0f;
        const auto o = run (p, in, sr);
        const float f = pitchOf (o.l, sr, 30000);
        const float period = static_cast<float> (sr) / f;
        double xy = 0, xx = 1e-12, yy = 1e-12;
        for (int i = 30000; i < 80000; ++i)
        {
            const float at = static_cast<float> (i) - period; const int k = static_cast<int> (std::floor (at));
            const double a = o.l[size_t (i)], b = lerp (o.l[size_t (k)], o.l[size_t (k + 1)], at - static_cast<float> (k));
            xy += a * b; xx += a * a; yy += b * b;
        }
        const double same = xy / std::sqrt (xx * yy);
        const float want = f0 * std::exp2 (st / 12.0f);
        std::printf ("%s %3.0f Hz %+3.0f st -> %6.1f Hz (%+5.1f cent) clean %.3f\n", mode < 0.5f ? "LIVE" : "MIX ", f0, st, f, cents (f, want), same);
        check (same > 0.93 && std::fabs (cents (f, want)) < 25.0f, "shifted voice is clean");
    }
    // ビブラートのある声に KERO をかけると、高さがまっすぐになる
    {
        const auto in = voice (sr, 3.0, 220.0f, 0.4f);
        Params p = allOff(); p.keroOn = 1; p.snap = 1;
        const auto o = run (p, in, sr);
        float worstIn = 0, worstOut = 0;
        for (size_t at = 24000; at + 12000 < in.size(); at += 2400)
        {
            worstIn = std::max (worstIn, std::fabs (cents (pitchOf (std::vector<float> (in.begin() + long (at), in.begin() + long (at + 2800)), sr, 0, 150, 400), 220.0f)));
            worstOut = std::max (worstOut, std::fabs (cents (pitchOf (std::vector<float> (o.l.begin() + long (at), o.l.begin() + long (at + 2800)), sr, 0, 150, 400), 220.0f)));
        }
        std::printf ("vibrato %.0f cent -> %.0f cent\n", worstIn, worstOut);
        check (worstOut < 8.0f, "kero flattens vibrato");
    }

    if (argc > 1)
    {
        const auto in = voice (48000.0, 4.0, 227.0f, 0.6f);
        const std::string folder = argv[1];
        writeWav (folder + "/dry.wav", { in, in }, 48000);
        for (int i : { 0, 12, 18, 24 })
            writeWav (folder + "/preset_" + std::to_string (i) + ".wav", run (fromPreset (i), in, 48000.0), 48000);
    }

    std::printf (failures == 0 ? "ALL SOUND TESTS PASSED\n" : "%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
