#pragma once

#include "Pattern.h"

// Operacje edycyjne na krokach ścieżki (narzędzia COPY / PASTE / CLEAR / RAND).
// Czyste funkcje bez JUCE — testowane w tests/LaneEditTests.cpp.
namespace harpagan::edit
{

struct Range
{
    int from = 0, to = 0; // włącznie, from <= to

    static Range of (int a, int b) noexcept
    {
        a = std::clamp (a, 0, kMaxSteps - 1);
        b = std::clamp (b, 0, kMaxSteps - 1);
        return { std::min (a, b), std::max (a, b) };
    }
    int size() const noexcept { return to - from + 1; }
};

// Skopiowane kroki jednej ścieżki. Wklejać można tylko do tej samej ścieżki (jak w Cream).
struct Clip
{
    Lane lane = Lane::Order;
    int count = 0;
    std::array<std::int16_t, kMaxSteps> values {};
    std::array<bool, kMaxSteps> enabled {};
};

inline Clip copySteps (const LaneData& d, Lane l, Range r) noexcept
{
    Clip c;
    c.lane = l;
    c.count = r.size();
    for (int i = 0; i < c.count; ++i)
    {
        c.values[std::size_t (i)] = d.values[std::size_t (r.from + i)];
        c.enabled[std::size_t (i)] = d.enabled[std::size_t (r.from + i)];
    }
    return c;
}

// Wkleja schowek do zakresu. Zakres jednokrokowy = wklejenie całego schowka od tego kroku;
// dłuższy zakres jest wypełniany schowkiem powtarzanym w kółko.
inline bool pasteSteps (LaneData& d, Lane l, const Clip& c, Range r) noexcept
{
    if (c.count <= 0 || c.lane != l)
        return false;
    const int n = r.size() == 1 ? std::min (c.count, kMaxSteps - r.from) : r.size();
    for (int i = 0; i < n; ++i)
    {
        d.values[std::size_t (r.from + i)] = c.values[std::size_t (i % c.count)];
        d.enabled[std::size_t (r.from + i)] = c.enabled[std::size_t (i % c.count)];
    }
    return true;
}

inline void clearSteps (LaneData& d, Lane l, Range r) noexcept
{
    for (int i = r.from; i <= r.to; ++i)
    {
        d.values[std::size_t (i)] = std::int16_t (spec (l).def);
        d.enabled[std::size_t (i)] = true;
    }
}

// Losowanie: zakresy dobrane muzycznie, nie cały zakres ścieżki.
inline void randomizeSteps (LaneData& d, Lane l, Range r, std::uint32_t& rng) noexcept
{
    auto next = [&rng]
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    auto between = [&] (int lo, int hi) { return lo + int (next() % std::uint32_t (hi - lo + 1)); };

    for (int i = r.from; i <= r.to; ++i)
    {
        int v = 0;
        switch (l)
        {
            case Lane::Order:
            {
                // połowa kroków to zwykłe Next, reszta — pozostałe tryby po równo
                constexpr OrderMode others[] { OrderMode::Prev, OrderMode::First, OrderMode::Last, OrderMode::Hi,
                                               OrderMode::Low, OrderMode::Rnd, OrderMode::Off };
                v = (next() & 1) ? int (OrderMode::Next) : int (others[next() % 7]);
                break;
            }
            case Lane::Length: v = between (1, 4); break;
            case Lane::Gate:   v = between (-50, 50); break;
            case Lane::Accent: v = between (20, 100); break;
            case Lane::Transp: v = between (-12, 12); break;
            case Lane::Div:    v = (next() % 3 == 0) ? between (2, 4) : 1; break;
            case Lane::Shift:  v = between (-25, 25); break;
            case Lane::Seq:
            {
                // 1–2 nuty spośród czterech najniższych
                v = 1 << between (0, 3);
                if (next() & 1)
                    v |= 1 << between (0, 3);
                break;
            }
        }
        d.values[std::size_t (i)] = std::int16_t (std::clamp (v, spec (l).min, spec (l).max));
    }
}

// Czy ścieżka ma jakąkolwiek wartość różną od domyślnej (znacznik na zakładce).
inline bool hasNonDefaultValues (const LaneData& d, Lane l) noexcept
{
    for (int i = 0; i < kMaxSteps; ++i)
        if (d.values[std::size_t (i)] != spec (l).def || ! d.enabled[std::size_t (i)])
            return true;
    return false;
}

} // namespace harpagan::edit
