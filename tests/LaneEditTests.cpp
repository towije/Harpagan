#include "engine/LaneEdit.h"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using namespace harpagan;
using namespace harpagan::edit;

namespace
{
    std::vector<int> values (const LaneData& d, int from, int to)
    {
        std::vector<int> v;
        for (int i = from; i <= to; ++i)
            v.push_back (d.values[std::size_t (i)]);
        return v;
    }

    LaneData laneWith (Lane l, std::vector<int> v)
    {
        LaneData d;
        d.resetValues (l);
        for (std::size_t i = 0; i < v.size(); ++i)
            d.values[i] = std::int16_t (v[i]);
        return d;
    }
}

TEST_CASE ("Range::of porządkuje i przycina")
{
    auto r = Range::of (9, 3);
    CHECK (r.from == 3);
    CHECK (r.to == 9);
    CHECK (r.size() == 7);
    CHECK (Range::of (-5, 40).to == kMaxSteps - 1);
}

TEST_CASE ("COPY / PASTE: wklejenie od kroku i wypełnienie zakresu")
{
    auto src = laneWith (Lane::Transp, { 1, 2, 3, 4 });
    src.enabled[1] = false;
    const auto clip = copySteps (src, Lane::Transp, Range::of (0, 2));
    REQUIRE (clip.count == 3);

    LaneData dst;
    dst.resetValues (Lane::Transp);
    REQUIRE (pasteSteps (dst, Lane::Transp, clip, Range::of (5, 5))); // jeden krok → cały schowek
    CHECK (values (dst, 4, 8) == std::vector<int> { 0, 1, 2, 3, 0 });
    CHECK (! dst.enabled[6]);

    LaneData fill;
    fill.resetValues (Lane::Transp);
    pasteSteps (fill, Lane::Transp, clip, Range::of (0, 7)); // zakres → powtarzanie
    CHECK (values (fill, 0, 8) == std::vector<int> { 1, 2, 3, 1, 2, 3, 1, 2, 0 });

    LaneData nearEnd;
    nearEnd.resetValues (Lane::Transp);
    pasteSteps (nearEnd, Lane::Transp, clip, Range::of (30, 30)); // nie wychodzi poza 32 kroki
    CHECK (values (nearEnd, 30, 31) == std::vector<int> { 1, 2 });
}

TEST_CASE ("PASTE tylko do tej samej ścieżki")
{
    const auto clip = copySteps (laneWith (Lane::Transp, { 5 }), Lane::Transp, Range::of (0, 0));
    LaneData d;
    d.resetValues (Lane::Shift);
    CHECK (! pasteSteps (d, Lane::Shift, clip, Range::of (0, 3)));
    CHECK (values (d, 0, 3) == std::vector<int> { 0, 0, 0, 0 });
}

TEST_CASE ("CLEAR przywraca wartości domyślne i włącza kroki")
{
    auto d = laneWith (Lane::Accent, { 10, 20, 30, 40 });
    d.enabled[2] = false;
    clearSteps (d, Lane::Accent, Range::of (1, 2));
    CHECK (values (d, 0, 3) == std::vector<int> { 10, 50, 50, 40 });
    CHECK (d.enabled[2]);
}

TEST_CASE ("RAND: wartości w zakresie ścieżki, tylko w zaznaczeniu, deterministycznie")
{
    for (int li = 0; li < kNumLanes; ++li)
    {
        const auto l = Lane (li);
        LaneData a, b;
        a.resetValues (l);
        b.resetValues (l);
        std::uint32_t ra = 1234, rb = 1234;
        randomizeSteps (a, l, Range::of (4, 27), ra);
        randomizeSteps (b, l, Range::of (4, 27), rb);

        CHECK (a.values == b.values);
        for (int i = 0; i < kMaxSteps; ++i)
        {
            const int v = a.values[std::size_t (i)];
            CHECK (v >= spec (l).min);
            CHECK (v <= spec (l).max);
            if (i < 4 || i > 27)
                CHECK (v == spec (l).def);
        }
        if (l == Lane::Seq)
            for (int i = 4; i <= 27; ++i)
                CHECK (a.values[std::size_t (i)] != 0); // SEQ zawsze wybiera co najmniej jedną nutę
    }
}

TEST_CASE ("hasNonDefaultValues")
{
    LaneData d;
    d.resetValues (Lane::Div);
    CHECK (! hasNonDefaultValues (d, Lane::Div));
    d.enabled[3] = false;
    CHECK (hasNonDefaultValues (d, Lane::Div));
}
