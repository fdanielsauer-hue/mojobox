#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <vector>

// Pixelweise berechnete Oberflaechen (gebuerstetes Aluminium, Metall-Beleuchtung).
// Keine Bilddateien: alles entsteht hier aus Rauschen und einem einfachen Lichtmodell.
namespace render
{
    inline float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
    inline float smooth (float a, float b, float x) { const float t = clamp01 ((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
    inline juce::uint8 toByte (float v) { return (juce::uint8) juce::roundToInt (clamp01 (v) * 255.0f); }

    struct Rng
    {
        juce::uint32 s;
        explicit Rng (juce::uint32 seed) : s (seed ? seed : 1u) {}
        float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xffffffu) / 16777216.0f; }
        float gauss() { return (next() + next() + next() + next() - 2.0f) * 1.73f; }   // ca. Standardabweichung 1
    };

    // gleitender Mittelwert (Kanten geklemmt), O(n)
    inline void boxBlur (std::vector<float>& a, std::vector<float>& tmp, int len)
    {
        const int n = (int) a.size();
        if (len < 2 || n < 2) return;
        const int h = len / 2;
        tmp.resize ((size_t) n);
        double sum = 0.0;
        auto at = [&] (int i) { return a[(size_t) juce::jlimit (0, n - 1, i)]; };
        for (int i = -h; i <= h; ++i) sum += at (i);
        const double norm = 1.0 / (2 * h + 1);
        for (int i = 0; i < n; ++i)
        {
            tmp[(size_t) i] = (float) (sum * norm);
            sum += at (i + h + 1) - at (i - h);
        }
        a.swap (tmp);
    }

    // Glattes Werterauschen auf grobem Gitter (bilinear)
    struct ValueNoise2D
    {
        int gw = 0, gh = 0; float cell = 1.0f; std::vector<float> v;
        ValueNoise2D (int w, int h, float cellSize, juce::uint32 seed) : cell (cellSize)
        {
            gw = (int) ((float) w / cellSize) + 3; gh = (int) ((float) h / cellSize) + 3;
            Rng r (seed); v.resize ((size_t) (gw * gh));
            for (auto& x : v) x = r.next() * 2.0f - 1.0f;
        }
        float at (float x, float y) const
        {
            const float fx = x / cell, fy = y / cell;
            const int ix = (int) fx, iy = (int) fy;
            const float tx = fx - (float) ix, ty = fy - (float) iy;
            const float sx = tx * tx * (3 - 2 * tx), sy = ty * ty * (3 - 2 * ty);
            auto g = [&] (int a, int b) { return v[(size_t) (juce::jlimit (0, gh - 1, b) * gw + juce::jlimit (0, gw - 1, a))]; };
            const float a0 = g (ix, iy) + (g (ix + 1, iy) - g (ix, iy)) * sx;
            const float a1 = g (ix, iy + 1) + (g (ix + 1, iy + 1) - g (ix, iy + 1)) * sx;
            return a0 + (a1 - a0) * sy;
        }
    };

    // Gebuerstetes Aluminium (Schliff waagerecht) in einen Bereich des Bildes (physische Pixel)
    inline void brushedAluminium (juce::Image& img, juce::Rectangle<int> area, float ps, juce::uint32 seed)
    {
        area = area.getIntersection (img.getBounds());
        if (area.isEmpty()) return;
        juce::Image::BitmapData bd (img, area.getX(), area.getY(), area.getWidth(), area.getHeight(), juce::Image::BitmapData::writeOnly);
        const int W = area.getWidth(), H = area.getHeight();
        Rng rng (seed);
        ValueNoise2D blot (W, H, 170.0f * ps, seed * 7u + 3u), blotFine (W, H, 38.0f * ps, seed * 13u + 5u);
        std::vector<float> a ((size_t) W), b ((size_t) W), tmp;
        const int L1 = juce::jmax (8, (int) (120.0f * ps)), L2 = juce::jmax (3, (int) (9.0f * ps));
        const float s1 = std::sqrt ((float) L1) * 0.75f, s2 = std::sqrt ((float) L2) * 0.9f;

        for (int y = 0; y < H; ++y)
        {
            for (int x = 0; x < W; ++x) { a[(size_t) x] = rng.gauss(); b[(size_t) x] = rng.gauss(); }
            boxBlur (a, tmp, L1); boxBlur (a, tmp, L1);
            boxBlur (b, tmp, L2);
            const float v = (float) y / (float) H;
            for (int x = 0; x < W; ++x)
            {
                const float u = (float) x / (float) W;
                // Grundhelligkeit, Lichtverlauf von oben, breite Glanzbaender (anisotroper Reflex)
                float val = 0.795f - 0.085f * v;
                val += 0.075f * std::exp (-juce::square ((u - 0.27f) / 0.15f));
                val += 0.050f * std::exp (-juce::square ((u - 0.80f) / 0.10f));
                val -= 0.030f * std::exp (-juce::square ((u - 0.55f) / 0.12f));
                val += 0.022f * blot.at ((float) x, (float) y) + 0.010f * blotFine.at ((float) x, (float) y);
                val += 0.055f * a[(size_t) x] * s1 / 6.0f + 0.036f * b[(size_t) x] * s2 / 3.0f;
                val += 0.012f * rng.gauss();
                auto* p = (juce::PixelARGB*) bd.getPixelPointer (x, y);
                p->setARGB (255, toByte (val * 0.985f), toByte (val * 0.99f), toByte (val));
            }
        }
    }

    // Feines Rauschen auf vorhandene Pixel (z. B. schwarzer Lack)
    inline void addGrain (juce::Image& img, juce::Rectangle<int> area, float amount, juce::uint32 seed)
    {
        area = area.getIntersection (img.getBounds());
        if (area.isEmpty()) return;
        juce::Image::BitmapData bd (img, area.getX(), area.getY(), area.getWidth(), area.getHeight(), juce::Image::BitmapData::readWrite);
        Rng rng (seed);
        for (int y = 0; y < area.getHeight(); ++y)
            for (int x = 0; x < area.getWidth(); ++x)
            {
                auto* p = (juce::PixelARGB*) bd.getPixelPointer (x, y);
                const int d = juce::roundToInt (rng.gauss() * amount * 255.0f);
                p->setARGB (p->getAlpha(), (juce::uint8) juce::jlimit (0, 255, p->getRed() + d),
                            (juce::uint8) juce::jlimit (0, 255, p->getGreen() + d), (juce::uint8) juce::jlimit (0, 255, p->getBlue() + d));
            }
    }

    // ---- Lichtmodell fuer Metall -------------------------------------------------
    struct V3 { float x, y, z; };
    inline V3 norm (V3 v) { const float l = std::sqrt (v.x * v.x + v.y * v.y + v.z * v.z); return { v.x / l, v.y / l, v.z / l }; }
    inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

    struct Light
    {
        V3 L = norm ({ -0.42f, -0.62f, 0.66f });   // Licht von links oben, Richtung Betrachter
        V3 H = norm ({ -0.42f, -0.62f, 1.66f });

        // Studio-Umgebung: helle Flaechenleuchte oben links, dunkler Boden
        float env (V3 n) const
        {
            const V3 R { 2.0f * n.z * n.x, 2.0f * n.z * n.y, 2.0f * n.z * n.z - 1.0f };
            const float up = -(R.y * 0.85f + R.x * 0.45f);
            return 0.16f + 0.64f * smooth (-0.35f, 0.75f, up) + 0.30f * std::pow (juce::jmax (0.0f, dot (R, L)), 20.0f);
        }
        float spec (V3 n, float k) const { return std::pow (juce::jmax (0.0f, dot (n, H)), k); }
    };
}
