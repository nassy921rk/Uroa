// 低い解像度の絵を、1ドットずつ描く小さな道具(描いた絵は拡大して表示します)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <vector>
#include "PixelFont.h"

namespace uro
{

struct Point { float x, y; };

struct Raster
{
    int w, h;
    std::vector<std::uint32_t> px;

    Raster (int width, int height) : w (width), h (height), px (static_cast<size_t> (width * height), 0u) {}

    void set (int x, int y, std::uint32_t c)
    {
        if (x >= 0 && y >= 0 && x < w && y < h) px[static_cast<size_t> (y * w + x)] = c;
    }
    void rect (int x, int y, int rw, int rh, std::uint32_t c)
    {
        for (int j = y; j < y + rh; ++j)
            for (int i = x; i < x + rw; ++i) set (i, j, c);
    }
    void frame (int x, int y, int rw, int rh, std::uint32_t c)
    {
        rect (x, y, rw, 1, c); rect (x, y + rh - 1, rw, 1, c);
        rect (x, y, 1, rh, c); rect (x + rw - 1, y, 1, rh, c);
    }
    void line (float x0, float y0, float x1, float y1, std::uint32_t c, int thickness = 1)
    {
        const int steps = std::max (1, static_cast<int> (std::max (std::fabs (x1 - x0), std::fabs (y1 - y0))));
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps);
            rect (static_cast<int> (std::lround (x0 + (x1 - x0) * t)), static_cast<int> (std::lround (y0 + (y1 - y0) * t)), thickness, thickness, c);
        }
    }
    void poly (const Point* p, int n, std::uint32_t c)
    {
        float top = p[0].y, bottom = p[0].y;
        for (int i = 1; i < n; ++i) { top = std::min (top, p[i].y); bottom = std::max (bottom, p[i].y); }
        std::vector<float> xs;
        for (int y = std::max (0, static_cast<int> (top)); y <= std::min (h - 1, static_cast<int> (bottom)); ++y)
        {
            const float cy = static_cast<float> (y) + 0.5f;
            xs.clear();
            for (int i = 0; i < n; ++i)
            {
                const Point a = p[i], b = p[(i + 1) % n];
                if ((a.y <= cy) != (b.y <= cy)) xs.push_back (a.x + (b.x - a.x) * (cy - a.y) / (b.y - a.y));
            }
            std::sort (xs.begin(), xs.end());
            for (size_t i = 0; i + 1 < xs.size(); i += 2)
                for (int x = static_cast<int> (std::ceil (xs[i] - 0.5f)); x < static_cast<int> (std::ceil (xs[i + 1] - 0.5f)); ++x) set (x, y, c);
        }
    }
    void poly (std::initializer_list<Point> p, std::uint32_t c) { poly (p.begin(), static_cast<int> (p.size()), c); }

    void octagon (float cx, float cy, float r, std::uint32_t c)
    {
        Point p[8];
        for (int i = 0; i < 8; ++i)
        {
            const float a = 0.3926991f + 0.7853982f * static_cast<float> (i);
            p[i] = { cx + r * std::cos (a), cy + r * std::sin (a) };
        }
        poly (p, 8, c);
    }
    void ellipse (float cx, float cy, float rx, float ry, std::uint32_t c)
    {
        const int n = std::max (24, static_cast<int> (rx * 5.0f));
        for (int i = 0; i < n; ++i)
        {
            const float a = 6.2831853f * static_cast<float> (i) / static_cast<float> (n);
            set (static_cast<int> (cx + rx * std::cos (a)), static_cast<int> (cy + ry * std::sin (a)), c);
        }
    }

    static int textWidth (const char* s, int scale = 1)
    {
        int n = 0; while (s[n] != 0) ++n;
        return n > 0 ? (n * 6 - 1) * scale : 0;
    }
    // align: -1 = 左寄せ, 0 = 中央, 1 = 右寄せ。y は文字の上端
    void text (int x, int y, const char* s, std::uint32_t c, int align = -1, int scale = 1)
    {
        if (align == 0) x -= textWidth (s, scale) / 2;
        if (align == 1) x -= textWidth (s, scale);
        for (; *s != 0; ++s, x += 6 * scale)
        {
            char ch = *s;
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char> (ch - 32);
            for (const auto& g : kGlyphs)
                if (g.c == ch)
                {
                    for (int row = 0; row < 7; ++row)
                        for (int col = 0; col < 5; ++col)
                            if (g.rows[row] & (16 >> col)) rect (x + col * scale, y + row * scale, scale, scale, c);
                    break;
                }
        }
    }
};

} // namespace uro
