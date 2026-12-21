#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>

namespace harpagan
{

// Zdarzenie MIDI (1–3 bajty) z pozycją w próbkach względem początku bloku.
struct MidiEvent
{
    int sample = 0;
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;

    int type() const noexcept { return status & 0xF0; }
    int channel() const noexcept { return status & 0x0F; }
    bool isNoteOn() const noexcept { return type() == 0x90 && data2 > 0; }
    bool isNoteOff() const noexcept { return type() == 0x80 || (type() == 0x90 && data2 == 0); }
    bool isAllNotesOff() const noexcept { return type() == 0xB0 && (data1 == 123 || data1 == 120); }

    static MidiEvent noteOn (int sample, int ch, int pitch, int vel) noexcept
    {
        return { sample, std::uint8_t (0x90 | (ch & 0x0F)), std::uint8_t (pitch), std::uint8_t (vel) };
    }
    static MidiEvent noteOff (int sample, int ch, int pitch) noexcept
    {
        return { sample, std::uint8_t (0x80 | (ch & 0x0F)), std::uint8_t (pitch), 0 };
    }
};

enum class PlayOrder { LoHi, HiLo, AsPlayed, Reversed };

// Wartości RATE: długość kroku w ćwierćnutach (PPQ).
struct RateValue
{
    const char* name;
    double quarters;
};

inline constexpr std::array<RateValue, 17> kRates {{
    { "1/1",   4.0 },
    { "1/2D",  3.0 },
    { "1/2",   2.0 },
    { "1/2T",  4.0 / 3.0 },
    { "1/4D",  1.5 },
    { "1/4",   1.0 },
    { "1/4T",  2.0 / 3.0 },
    { "1/8D",  0.75 },
    { "1/8",   0.5 },
    { "1/8T",  1.0 / 3.0 },
    { "1/16D", 0.375 },
    { "1/16",  0.25 },
    { "1/16T", 1.0 / 6.0 },
    { "1/32D", 0.1875 },
    { "1/32",  0.125 },
    { "1/32T", 1.0 / 12.0 },
    { "1/64",  0.0625 },
}};

inline constexpr int kDefaultRateIndex = 11; // 1/16

// Prosty wektor o stałej pojemności — bez alokacji w wątku audio.
template <typename T, std::size_t N>
class FixedVector
{
public:
    bool push_back (const T& v) noexcept
    {
        if (count == N) return false;
        items[count++] = v;
        return true;
    }
    void erase (std::size_t i) noexcept
    {
        assert (i < count);
        for (std::size_t j = i + 1; j < count; ++j)
            items[j - 1] = items[j];
        --count;
    }
    void clear() noexcept { count = 0; }
    std::size_t size() const noexcept { return count; }
    bool empty() const noexcept { return count == 0; }
    T& operator[] (std::size_t i) noexcept { return items[i]; }
    const T& operator[] (std::size_t i) const noexcept { return items[i]; }
    T* begin() noexcept { return items.data(); }
    T* end() noexcept { return items.data() + count; }
    const T* begin() const noexcept { return items.data(); }
    const T* end() const noexcept { return items.data() + count; }

private:
    std::array<T, N> items {};
    std::size_t count = 0;
};

} // namespace harpagan
