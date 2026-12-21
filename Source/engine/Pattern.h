#pragma once

#include "Types.h"

#include <algorithm>

namespace harpagan
{

inline constexpr int kMaxSteps = 32;

enum class Lane : int { Order, Length, Gate, Accent, Transp, Div, Shift, Seq };
inline constexpr int kNumLanes = 8;

enum class LoopDir : int { Up, Down, UpAlt, DownAlt };

// Wartości ścieżki ORDER.
enum class OrderMode : int { Off, Next, Prev, First, Last, Hi, Low, Rnd };
inline constexpr std::array<const char*, 8> kOrderNames { "Off", "Next", "Prev", "1st", "Last", "Hi", "Low", "Rnd" };

struct LaneSpec
{
    const char* name;
    int min, max, def;
};

inline constexpr std::array<LaneSpec, kNumLanes> kLaneSpecs {{
    { "ORDER",  0,    7,    1 },   // OrderMode, domyślnie Next
    { "LENGTH", 1,    16,   1 },   // mnożnik długości nuty (× RATE)
    { "GATE",   -100, 100,  0 },   // % długości; nadpisuje globalne GATE
    { "ACCENT", 0,    100,  50 },  // 50 = neutralnie, mnożnik velocity 0..2
    { "TRANSP", -24,  24,   0 },   // półtony
    { "DIV",    1,    8,    1 },   // podział kroku na N powtórzeń
    { "SHIFT",  -50,  50,   0 },   // przesunięcie w czasie, % kroku
    { "SEQ",    0,    255,  0 },   // maska 8 bitów: które nuty (od najniższej) grają
}};

inline const LaneSpec& spec (Lane l) noexcept { return kLaneSpecs[std::size_t (l)]; }

inline constexpr int kLoopFollowsLength = -1;

struct LaneData
{
    std::array<std::int16_t, kMaxSteps> values {};
    std::array<bool, kMaxSteps> enabled {};
    bool on = true;
    int loopStart = 0;
    int loopEnd = kLoopFollowsLength; // -1: koniec pętli = ostatni krok patternu
    LoopDir dir = LoopDir::Up;
    bool resetOnPatternReset = true;

    void resetValues (Lane l) noexcept
    {
        values.fill (std::int16_t (spec (l).def));
        enabled.fill (true);
    }

    // Wartość kroku z uwzględnieniem włączenia ścieżki i kroku.
    int effective (Lane l, int step) const noexcept
    {
        const auto s = std::size_t (std::clamp (step, 0, kMaxSteps - 1));
        return (on && enabled[s]) ? values[s] : spec (l).def;
    }

    bool active (int step) const noexcept { return on && enabled[std::size_t (std::clamp (step, 0, kMaxSteps - 1))]; }

    int resolvedEnd (int patternSteps) const noexcept
    {
        const int e = loopEnd == kLoopFollowsLength ? patternSteps - 1 : loopEnd;
        return std::clamp (e, resolvedStart(), kMaxSteps - 1);
    }
    int resolvedStart() const noexcept { return std::clamp (loopStart, 0, kMaxSteps - 1); }
};

struct Pattern
{
    std::array<LaneData, kNumLanes> lanes {};

    Pattern() noexcept
    {
        for (int i = 0; i < kNumLanes; ++i)
            lanes[std::size_t (i)].resetValues (Lane (i));

        lane (Lane::Gate).on = false;                     // domyślnie działa globalne GATE
        lane (Lane::Order).resetOnPatternReset = false;   // lista nut leci dalej (jak w Cream)
    }

    LaneData& lane (Lane l) noexcept { return lanes[std::size_t (l)]; }
    const LaneData& lane (Lane l) const noexcept { return lanes[std::size_t (l)]; }
};

// Kursor przechodzący po zakresie [start, end] w zadanym kierunku.
// `pos` to pozycja bieżącego (następnego do zagrania) kroku.
struct Cursor
{
    int pos = 0;
    bool forward = true;
    bool fresh = true; // pozycja zostanie ustawiona przy pierwszym użyciu

    void reset() noexcept { fresh = true; }

    int current (int start, int end, LoopDir dir) noexcept
    {
        if (fresh || pos < start || pos > end)
        {
            const bool down = (dir == LoopDir::Down || dir == LoopDir::DownAlt);
            if (fresh)
            {
                pos = down ? end : start;
                forward = ! down;
            }
            else
            {
                pos = start + ((pos - start) % (end - start + 1) + (end - start + 1)) % (end - start + 1);
            }
            fresh = false;
        }
        return pos;
    }

    void advance (int start, int end, LoopDir dir) noexcept
    {
        current (start, end, dir);
        if (start >= end)
        {
            pos = start;
            return;
        }
        switch (dir)
        {
            case LoopDir::Up:   pos = pos + 1 > end ? start : pos + 1; break;
            case LoopDir::Down: pos = pos - 1 < start ? end : pos - 1; break;
            case LoopDir::UpAlt:
            case LoopDir::DownAlt:
                if (forward)
                {
                    if (pos + 1 > end) { forward = false; pos = pos - 1; }
                    else ++pos;
                }
                else
                {
                    if (pos - 1 < start) { forward = true; pos = pos + 1; }
                    else --pos;
                }
                break;
        }
    }
};

} // namespace harpagan
