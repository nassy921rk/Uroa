// 風景: 朝もやの水辺に立つ古いマイクと、遠くの拡声器
#pragma once
#include <vector>
#include "Palette.h"
#include "Raster.h"
#include "dsp/Common.h"

namespace uro
{

class Scene
{
public:
    static constexpr int kWidth = 564, kHeight = 182, kHorizon = 114;

    Scene() : base (kWidth, kHeight) { drawBackground(); }

    // time: 秒, level: 出ている声の大きさ(0〜1), echo: こだまの量, fade: 傷み
    void draw (Raster& r, float time, float level, float echo, float fade) const
    {
        for (int i = 0; i < kWidth * kHeight; ++i) r.px[static_cast<size_t> (i)] = base.px[static_cast<size_t> (i)];

        // 水の波紋(こだまの量が多いほど多い)
        const int rings = 1 + static_cast<int> (echo * 3.9f);
        for (int i = 0; i < rings; ++i)
        {
            const float t = wrap01 (time * 0.12f + static_cast<float> (i) / static_cast<float> (rings));
            const float radius = 34.0f + t * 120.0f + level * 14.0f;
            r.ellipse (272.0f, 160.0f, radius, radius * 0.16f, t < 0.7f ? colour::wave : colour::hillNear);
        }

        // 声の波(声が大きいほど遠くまで)
        const int arcs = static_cast<int> (std::min (1.0f, level * 2.5f) * 3.0f + 0.6f);
        for (int i = 0; i < arcs; ++i)
        {
            const float radius = 36.0f + wrap01 (time * 0.6f) * 17.0f + static_cast<float> (i) * 17.0f;
            for (int k = -9; k <= 9; ++k)
            {
                const float a = static_cast<float> (k) * 0.07f;
                r.set (static_cast<int> (264.0f - std::cos (a) * radius), static_cast<int> (72.0f + std::sin (a) * radius), colour::title);
                r.set (static_cast<int> (280.0f + std::cos (a) * radius), static_cast<int> (72.0f + std::sin (a) * radius), colour::title);
            }
        }

        drawMic (r);

        // ただよう粒
        Random rng;
        for (int i = 0; i < 80; ++i)
        {
            const float x = rng.next01() * kWidth, y = 20.0f + rng.next01() * 150.0f, s = rng.next01();
            r.set (static_cast<int> (wrap01 ((x + time * (1.5f + 4.0f * s)) / kWidth) * kWidth),
                   static_cast<int> (y + 3.0f * std::sin (time * 0.7f + s * 9.0f)), colour::mote);
        }

        // FADE: 画面の一部が横にずれる
        if (fade > 0.3f)
        {
            Random glitch;
            glitch.state = 0x9e3779b9u + static_cast<std::uint32_t> (time * 6.0f) * 2654435761u;
            for (int i = 0; i < static_cast<int> ((fade - 0.3f) * 10.0f); ++i)
            {
                const int y = static_cast<int> (glitch.next01() * (kHeight - 2));
                const int shift = 1 + static_cast<int> (glitch.next01() * 6.0f * fade);
                for (int x = kWidth - 1; x >= shift; --x)
                    r.px[static_cast<size_t> (y * kWidth + x)] = r.px[static_cast<size_t> (y * kWidth + x - shift)];
            }
        }
    }

private:
    void drawBackground()
    {
        Raster& r = base;
        const int bayer[2][2] = { { 0, 2 }, { 3, 1 } };
        for (int y = 0; y < kHorizon; ++y)
        {
            const float t = static_cast<float> (y) / kHorizon * 4.0f;
            const int i = std::min (static_cast<int> (t), 3);
            for (int x = 0; x < kWidth; ++x)
                r.set (x, y, t - i > (bayer[y % 2][x % 2] + 0.5f) / 4.0f ? colour::sky[i + 1] : colour::sky[i]);
        }
        r.octagon (128, 84, 15, colour::sun);

        Random rng;
        auto ridge = [&r, &rng] (float y, float height, std::uint32_t c, int step)
        {
            std::vector<Point> p { { 0.0f, static_cast<float> (kHorizon) } };
            for (int x = 0; x <= kWidth + step; x += step) p.push_back ({ static_cast<float> (x), y - rng.next01() * height });
            p.push_back ({ static_cast<float> (kWidth), static_cast<float> (kHorizon) });
            r.poly (p.data(), static_cast<int> (p.size()), c);
        };
        ridge (106.0f, 20.0f, colour::hillFar, 47);
        ridge (113.0f, 10.0f, colour::hillNear, 31);
        r.rect (0, kHorizon, kWidth, kHeight - kHorizon, colour::water);
        for (int i = 0; i < 150; ++i)
        {
            const int y = kHorizon + 1 + static_cast<int> (rng.next01() * (kHeight - kHorizon - 2));
            const int x = static_cast<int> (rng.next01() * kWidth);
            const int len = 4 + static_cast<int> (rng.next01() * (4 + (y - kHorizon) / 3));
            r.rect (x, y, len, 1, rng.next01() < 0.7f ? colour::wave : colour::hillNear);
        }

        // 拡声器の柱と電線
        r.line (452, 26, 446, 128, colour::pole, 3);
        r.line (436, 40, 470, 36, colour::pole, 2);
        r.poly ({ { 449, 44 }, { 416, 34 }, { 413, 66 }, { 449, 56 } }, colour::horn);
        r.poly ({ { 416, 34 }, { 408, 37 }, { 406, 62 }, { 413, 66 } }, colour::hornIn);
        r.poly ({ { 454, 48 }, { 480, 42 }, { 482, 66 }, { 454, 59 } }, colour::micSide);
        r.poly ({ { 480, 42 }, { 486, 45 }, { 487, 64 }, { 482, 66 } }, colour::hornIn);
        for (int i = 0; i < 2; ++i)
        {
            const float yy = 38.0f + static_cast<float> (i) * 4.0f;
            auto at = [&] (float t) { return Point { 452.0f + 112.0f * t, yy + static_cast<float> (i * 3) * t + 88.0f * t * (1.0f - t) }; };
            for (int k = 0; k < 24; ++k)
            {
                const auto a = at (k / 24.0f), b = at ((k + 1) / 24.0f);
                r.line (a.x, a.y, b.x, b.y, colour::pole);
            }
        }
        r.line (446, 130, 447, 140, colour::wave);

        // 看板
        r.line (58, 70, 62, 152, colour::stand, 2);
        r.poly ({ { 38, 66 }, { 88, 61 }, { 90, 87 }, { 40, 93 } }, colour::sign);
        r.text (64, 73, "UROA", colour::signInk, 0);
    }

    static void drawMic (Raster& r)
    {
        // スタンド
        r.line (268, 100, 272, 154, colour::stand, 4);
        r.line (271, 152, 240, 166, colour::stand, 3);
        r.line (273, 152, 304, 164, colour::stand, 3);
        r.line (273, 152, 276, 170, colour::stand, 3);
        r.line (248, 82, 252, 98, colour::stand, 3);
        r.line (252, 98, 286, 100, colour::stand, 3);
        r.line (286, 100, 294, 86, colour::stand, 3);
        // 本体
        r.poly ({ { 250, 48 }, { 262, 39 }, { 282, 40 }, { 294, 52 }, { 292, 88 }, { 280, 99 }, { 260, 97 }, { 248, 85 } }, colour::micBody);
        r.poly ({ { 282, 40 }, { 294, 52 }, { 292, 88 }, { 280, 99 }, { 276, 86 }, { 278, 52 } }, colour::micSide);
        r.poly ({ { 250, 48 }, { 262, 39 }, { 282, 40 }, { 278, 52 }, { 258, 50 } }, colour::micTop);
        r.poly ({ { 255, 53 }, { 274, 54 }, { 272, 70 }, { 253, 69 } }, colour::grill);
        for (int y = 56; y < 69; y += 4) r.line (255, static_cast<float> (y), 272, static_cast<float> (y + 1), colour::micSide);
        r.poly ({ { 249, 73 }, { 277, 75 }, { 277, 79 }, { 249, 77 } }, colour::band);
        r.poly ({ { 277, 75 }, { 293, 70 }, { 293, 74 }, { 277, 79 } }, colour::signInk);
        // 水に映る影とケーブル
        for (int y = 170; y < 181; y += 3) r.rect (250 + (y % 5), y, 30 - (y - 170), 1, colour::micSide);
        const Point c[] = { { 274, 98 }, { 292, 118 }, { 286, 140 }, { 306, 166 }, { 340, 160 }, { 372, 174 }, { 398, 170 }, { 428, 181 } };
        for (int i = 0; i + 1 < 8; ++i) r.line (c[i].x, c[i].y, c[i + 1].x, c[i + 1].y, colour::stand);
    }

    Raster base;
};

} // namespace uro
