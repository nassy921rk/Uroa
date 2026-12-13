// 声の高さを見つけて、波を1周期ずつ並べ直す部分(PSOLA という方法)
//   ・並べる間隔を変える → 音の高さが変わる
//   ・切り出した1周期を伸び縮みさせる → 声の太さ・幼さ(フォルマント)が変わる
#pragma once
#include <array>
#include <vector>
#include "Common.h"

namespace uro
{

inline constexpr int kRing = 1 << 15;          // 約 170ms(192kHz)
inline constexpr int kMask = kRing - 1;
inline constexpr int kNumVoices = 4;           // 0=KERO だけ 1=SHAPE 2=1オクターブ下 3=1オクターブ上

// 0 = CHROMA(半音すべて) / 1〜12 = C〜B の長調 / 13〜24 = C〜B の短調
inline bool noteAllowed (int key, int midiNote)
{
    if (key <= 0) return true;
    const int root = (key - 1) % 12, degree = ((midiNote - root) % 12 + 12) % 12;
    const int major[12] = { 1,0,1,0,1,1,0,1,0,1,0,1 }, minor[12] = { 1,0,1,1,0,1,0,1,1,0,1,0 };
    return (key <= 12 ? major : minor)[degree] != 0;
}

class VoiceShifter
{
public:
    struct Settings
    {
        bool  kero = false;
        int   key = 0;
        float snap = 1.0f, amount = 1.0f;
        float ratio[kNumVoices]   = { 1, 1, 1, 1 };   // 高さの倍率
        float formant[kNumVoices] = { 1, 1, 1, 1 };
        bool  use[kNumVoices]     = { false, false, false, false };
    };

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        in.assign (kRing, 0.0f); low.assign (kRing / 2, 0.0f);
        for (auto& v : voices) { v.acc.assign (kRing, 0.0f); v.sum.assign (kRing, 0.0f); }
        decimate = std::max (1, static_cast<int> (std::lround (sr / 12000.0f)));
        antiA.setCutoff (1800.0f, sr); antiB.setCutoff (1800.0f, sr);
        setMode (live);
    }

    // LIVE: 遅れが小さい(低すぎる声は苦手) / MIX: 低い声まで丁寧に
    void setMode (bool isLive)
    {
        live = isLive;
        delay  = static_cast<int> (std::lround (sr * (live ? 0.018f : 0.033f)));
        maxLag = static_cast<int> (sr / static_cast<float> (decimate) / (live ? 90.0f : 65.0f));
        minLag = std::max (4, static_cast<int> (sr / static_cast<float> (decimate) / 1000.0f));
        unvoiced = static_cast<int> (sr * 0.005f);
        reset();
    }

    int getDelay() const       { return delay; }
    float getFrequency() const { return lastVoiced ? sr / lastPeriod : 0.0f; }

    void reset()
    {
        std::fill (in.begin(), in.end(), 0.0f); std::fill (low.begin(), low.end(), 0.0f);
        for (auto& v : voices) { std::fill (v.acc.begin(), v.acc.end(), 0.0f); std::fill (v.sum.begin(), v.sum.end(), 0.0f); v.next = 0.0; v.active = false; }
        antiA.reset(); antiB.reset();
        now = 0; lowCount = 0; decimCount = 0; hopCount = 0;
        for (auto& m : marks) m = Mark {};
        markCount = 1; marks[0].period = static_cast<float> (unvoiced);
        lastPeriod = sr / 200.0f; lastVoiced = false; correction = 0.0f; heldNote = -1000;
    }

    // x を1つ入れて、delay サンプル前の「元の声」と、各声を受け取る
    void process (float x, const Settings& s, float& dry, std::array<float, kNumVoices>& out)
    {
        in[idx (now)] = x;
        const float f = antiB.process (antiA.process (x));
        if (++decimCount >= decimate) { decimCount = 0; low[static_cast<size_t> (lowCount++ & (kRing / 2 - 1))] = f; }
        if (++hopCount >= static_cast<int> (sr * 0.004f)) { hopCount = 0; detect(); }
        addMarks (s);

        const long long read = now - delay;
        dry = read >= 0 ? in[idx (read)] : 0.0f;
        for (int i = 0; i < kNumVoices; ++i)
        {
            auto& v = voices[static_cast<size_t> (i)];
            out[static_cast<size_t> (i)] = 0.0f;
            if (! s.use[i]) { v.active = false; continue; }
            if (! v.active) { std::fill (v.acc.begin(), v.acc.end(), 0.0f); std::fill (v.sum.begin(), v.sum.end(), 0.0f); v.next = static_cast<double> (read); v.active = true; }
            place (v, s.ratio[i], s.formant[i]);
            if (read >= 0)
            {
                const size_t k = idx (read);
                out[static_cast<size_t> (i)] = v.acc[k] / std::max (1.0f, v.sum[k]);
                v.acc[k] = v.sum[k] = 0.0f;
            }
        }
        ++now;
    }

private:
    struct Mark { long long at = 0; float period = 240.0f, correction = 0.0f; bool voiced = false; };
    struct Voice { std::vector<float> acc, sum; double next = 0.0; bool active = false; };

    static size_t idx (long long i) { return static_cast<size_t> (i & kMask); }

    // YIN という方法で、1周期の長さを測る
    void detect()
    {
        const int window = maxLag;
        if (lowCount < window + maxLag + 2) return;
        const long long start = lowCount - window - maxLag - 1;
        auto at = [this] (long long i) { return low[static_cast<size_t> (i & (kRing / 2 - 1))]; };

        float energy = 0.0f;
        for (int i = 0; i < window; ++i) { const float a = at (start + maxLag + i); energy += a * a; }
        if (energy / static_cast<float> (window) < 3.0e-6f) { lastVoiced = false; return; }

        float running = 0.0f, best = 1.0f;
        int found = -1;
        std::array<float, 512> d {};
        const int top = std::min (maxLag, 510);
        for (int lag = 1; lag <= top + 1; ++lag)
        {
            float diff = 0.0f;
            const long long b = lowCount - 1 - window;
            for (int i = 0; i < window; ++i) { const float e = at (b + i + 1) - at (b + i + 1 - lag); diff += e * e; }
            running += diff;
            d[static_cast<size_t> (lag)] = running > 0.0f ? diff * static_cast<float> (lag) / running : 1.0f;
        }
        for (int lag = minLag; lag <= top; ++lag)
        {
            const float v = d[static_cast<size_t> (lag)];
            if (v < 0.15f && v <= d[static_cast<size_t> (lag + 1)]) { found = lag; best = v; break; }
            if (v < best && v <= d[static_cast<size_t> (lag + 1)] && v <= d[static_cast<size_t> (lag - 1)]) { best = v; found = lag; }
        }
        if (found < 0 || best > 0.3f) { lastVoiced = false; return; }

        // 元の細かさで、前後を調べ直す
        const int centre = found * decimate, size = window * decimate;
        float scores[64] = {};
        const int span = std::min (decimate + 1, 30);
        int bestOffset = 0; float bestScore = 1.0e30f;
        for (int o = -span - 1; o <= span + 1; ++o)
        {
            const int lag = std::max (2, centre + o);
            float diff = 0.0f;
            for (int i = 0; i < size; i += 2) { const float e = in[idx (now - i)] - in[idx (now - i - lag)]; diff += e * e; }
            scores[o + 32] = diff;
            if (o >= -span && o <= span && diff < bestScore) { bestScore = diff; bestOffset = o; }
        }
        const float a = scores[bestOffset + 31], b = scores[bestOffset + 32], c = scores[bestOffset + 33];
        const float curve = a - 2.0f * b + c;
        const float frac = curve > 1.0e-12f ? clampf (0.5f * (a - c) / curve, -0.5f, 0.5f) : 0.0f;
        lastPeriod = static_cast<float> (centre + bestOffset) + frac;
        lastVoiced = true;
    }

    // 入力の中に、1周期ごとの印を付ける
    void addMarks (const Settings& s)
    {
        for (;;)
        {
            const Mark last = marks[static_cast<size_t> ((markCount - 1) % kMarks)];
            Mark m;
            m.voiced = lastVoiced;
            m.period = lastVoiced ? lastPeriod : static_cast<float> (unvoiced);
            const int p = static_cast<int> (m.period + 0.5f);
            const int search = lastVoiced ? p / 5 : 0;
            m.at = last.at + (lastVoiced && last.voiced ? static_cast<int> (last.period + 0.5f) : p);
            // 印の前後1周期が、まだ届いていなければ待つ
            if (m.at + search + p > now) return;
            // 大きく遅れた(高さが急に変わった)ときは追いつく
            if (m.at < now - p - search - static_cast<int> (sr * 0.02f)) m.at = now - p - search;

            if (lastVoiced && last.voiced)
            {
                float bestScore = -1.0e30f; int bestShift = 0;
                for (int shift = -search; shift <= search; ++shift)
                {
                    float xy = 0.0f, yy = 1.0e-9f;
                    for (int i = -p / 2; i < p / 2; i += 3)
                    {
                        const float x = in[idx (last.at + i)], y = in[idx (m.at + shift + i)];
                        xy += x * y; yy += y * y;
                    }
                    const float score = xy / std::sqrt (yy);
                    if (score > bestScore) { bestScore = score; bestShift = shift; }
                }
                m.at += bestShift;
            }
            else if (lastVoiced)
            {
                float top = -1.0f; long long where = m.at;
                for (long long i = m.at - p / 2; i < m.at + p / 2 && i + p <= now; ++i)
                    if (std::fabs (in[idx (i)]) > top) { top = std::fabs (in[idx (i)]); where = i; }
                m.at = where;
            }
            if (m.at <= last.at) m.at = last.at + std::max (1, p / 2);

            m.correction = correctionFor (s, m);
            marks[static_cast<size_t> (markCount % kMarks)] = m;
            ++markCount;
        }
    }

    // KERO: 近くの音階の音まで、何半音ずらすか
    float correctionFor (const Settings& s, const Mark& m)
    {
        if (! s.kero || ! m.voiced) { correction = 0.0f; heldNote = -1000; return 0.0f; }
        const float note = 69.0f + 12.0f * std::log2 (sr / m.period / 440.0f);
        int nearest = -1000; float distance = 100.0f;
        for (int n = static_cast<int> (note) - 2; n <= static_cast<int> (note) + 3; ++n)
            if (noteAllowed (s.key, n) && std::fabs (note - static_cast<float> (n)) < distance) { distance = std::fabs (note - static_cast<float> (n)); nearest = n; }
        // 境目で行ったり来たりしないように、少しだけ今の音を優先する
        if (heldNote > -1000 && noteAllowed (s.key, heldNote) && std::fabs (note - static_cast<float> (heldNote)) < distance + 0.2f) nearest = heldNote;
        const float target = static_cast<float> (nearest) - note;
        const bool jumped = heldNote == -1000;
        heldNote = nearest;
        // SNAP が 1 ならすぐ吸い付く。0 に近いほどゆっくり
        const float seconds = (1.0f - s.snap) * (1.0f - s.snap) * 0.25f;
        const float k = seconds < 0.0005f ? 1.0f : 1.0f - std::exp (-m.period / sr / seconds);
        if (jumped && k >= 1.0f) correction = target;
        else correction += k * (target - correction);
        return correction * s.amount;
    }

    void place (Voice& v, float ratio, float formant)
    {
        const long long read = now - delay;
        if (v.next < static_cast<double> (read) - delay) v.next = static_cast<double> (read);
        for (int guard = 0; guard < 16; ++guard)
        {
            // v.next にいちばん近い印を選ぶ
            const int available = std::min (markCount, kMarks);
            int pick = markCount - 1;
            for (int k = 1; k < available; ++k)
            {
                const auto& here  = marks[static_cast<size_t> ((markCount - k) % kMarks)];
                const auto& older = marks[static_cast<size_t> ((markCount - k - 1) % kMarks)];
                pick = markCount - k;
                if (std::fabs (static_cast<double> (older.at) - v.next) >= std::fabs (static_cast<double> (here.at) - v.next)) break;
                pick = markCount - k - 1;
            }
            const Mark& m = marks[static_cast<size_t> (pick % kMarks)];
            const float f = m.voiced ? formant : 1.0f;
            const float source = m.voiced ? m.period : static_cast<float> (unvoiced);
            const float half = std::min (source / f, static_cast<float> (delay) * 0.95f);
            if (v.next - static_cast<double> (half) > static_cast<double> (read)) return;

            // 声でない部分は、そのままの位置から取る(そのまま元どおりになる)
            const double centre = m.voiced ? static_cast<double> (m.at) : std::floor (v.next);
            const double at = m.voiced ? v.next : std::floor (v.next);
            const long long first = static_cast<long long> (std::ceil (at - half)), end = static_cast<long long> (std::floor (at + half));
            for (long long k = std::max (first, std::max (0LL, read)); k <= end; ++k)
            {
                const float t = static_cast<float> (static_cast<double> (k) - at);
                const float w = 0.5f + 0.5f * std::cos (kPi * t / half);
                const double from = centre + static_cast<double> (t * f);
                const long long i = static_cast<long long> (std::floor (from));
                if (i + 1 > now) continue;
                const float a = in[idx (i)], b = in[idx (i + 1)];
                v.acc[idx (k)] += w * lerp (a, b, static_cast<float> (from - static_cast<double> (i)));
                v.sum[idx (k)] += w;
            }
            const float total = m.voiced ? ratio * std::exp2 (m.correction / 12.0f) : 1.0f;
            v.next = at + static_cast<double> (std::max (8.0f, source / total));
        }
    }

    static constexpr int kMarks = 128;
    float sr = 48000.0f;
    bool live = true;
    int delay = 864, decimate = 4, maxLag = 133, minLag = 12, unvoiced = 240;
    std::vector<float> in, low;
    OnePoleLP antiA, antiB;
    long long now = 0, lowCount = 0;
    int decimCount = 0, hopCount = 0, markCount = 1, heldNote = -1000;
    float lastPeriod = 240.0f, correction = 0.0f;
    bool lastVoiced = false;
    std::array<Mark, kMarks> marks;
    std::array<Voice, kNumVoices> voices;
};

} // namespace uro
