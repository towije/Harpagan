#pragma once

#include "Types.h"

namespace harpagan
{

struct ListNote
{
    std::uint8_t pitch = 0;
    std::uint8_t velocity = 0;
    std::uint8_t channel = 0;
    std::uint32_t order = 0; // kolejność naciśnięcia
};

// Trzymane nuty wejściowe i z nich — lista nut arpeggia (z oktawami, w zadanej kolejności).
class NoteList
{
public:
    static constexpr std::size_t kMaxHeld = 128;
    static constexpr int kMaxOctaves = 5;
    using Expanded = FixedVector<ListNote, kMaxHeld * kMaxOctaves>;

    void noteOn (int channel, int pitch, int velocity) noexcept;
    void noteOff (int channel, int pitch) noexcept;
    void clear() noexcept { held.clear(); }

    bool empty() const noexcept { return held.empty(); }
    std::size_t size() const noexcept { return held.size(); }

    // Buduje listę: nuty w kolejności `order`, powtórzone w `octaves` oktawach w górę.
    // Hi-Lo i Reversed to odwrócone Lo-Hi i As Played (razem z oktawami).
    void build (PlayOrder order, int octaves, Expanded& out) const noexcept;

private:
    FixedVector<ListNote, kMaxHeld> held;
    std::uint32_t counter = 0;
};

} // namespace harpagan
