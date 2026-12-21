#include "NoteList.h"

#include <algorithm>

namespace harpagan
{

void NoteList::noteOn (int channel, int pitch, int velocity) noexcept
{
    for (auto& n : held)
    {
        if (n.channel == channel && n.pitch == pitch)
        {
            n.velocity = std::uint8_t (velocity); // powtórzony note-on: tylko odśwież velocity
            return;
        }
    }
    held.push_back ({ std::uint8_t (pitch), std::uint8_t (velocity), std::uint8_t (channel), counter++ });
}

void NoteList::noteOff (int channel, int pitch) noexcept
{
    for (std::size_t i = 0; i < held.size(); ++i)
    {
        if (held[i].channel == channel && held[i].pitch == pitch)
        {
            held.erase (i);
            return;
        }
    }
}

void NoteList::build (PlayOrder order, int octaves, Expanded& out) const noexcept
{
    out.clear();
    if (held.empty())
        return;

    FixedVector<ListNote, kMaxHeld> base = held;
    const bool byPitch = (order == PlayOrder::LoHi || order == PlayOrder::HiLo);

    std::sort (base.begin(), base.end(), [byPitch] (const ListNote& a, const ListNote& b)
    {
        if (byPitch && a.pitch != b.pitch)
            return a.pitch < b.pitch;
        return a.order < b.order;
    });

    octaves = std::clamp (octaves, 1, kMaxOctaves);

    for (int oct = 0; oct < octaves; ++oct)
    {
        for (auto n : base)
        {
            const int p = n.pitch + 12 * oct;
            if (p > 127)
                continue;
            n.pitch = std::uint8_t (p);
            out.push_back (n);
        }
    }

    if (order == PlayOrder::HiLo || order == PlayOrder::Reversed)
        std::reverse (out.begin(), out.end());
}

} // namespace harpagan
