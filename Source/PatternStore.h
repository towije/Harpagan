#pragma once

#include "engine/Pattern.h"

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>

// Pattern współdzielony między GUI a wątkiem audio.
// GUI czyta i zmienia pod krótką blokadą; wątek audio tylko próbuje ją wziąć
// (tryLock) i kopiuje pattern, gdy zmieniła się wersja — nigdy nie czeka.
class PatternStore
{
public:
    harpagan::Pattern get() const
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return pattern;
    }

    template <typename Fn>
    void modify (Fn&& fn)
    {
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            fn (pattern);
        }
        version.fetch_add (1, std::memory_order_release);
    }

    void set (const harpagan::Pattern& p)
    {
        modify ([&] (harpagan::Pattern& dst) { dst = p; });
    }

    // Wątek audio: kopiuje pattern do `dst`, jeśli zmienił się od `seenVersion`.
    bool tryCopyIfChanged (harpagan::Pattern& dst, std::uint32_t& seenVersion) const noexcept
    {
        const auto v = version.load (std::memory_order_acquire);
        if (v == seenVersion)
            return false;
        const juce::SpinLock::ScopedTryLockType lock (mutex);
        if (! lock.isLocked())
            return false;
        dst = pattern;
        seenVersion = v;
        return true;
    }

    std::uint32_t getVersion() const noexcept { return version.load (std::memory_order_acquire); }

    // ── zapis / odczyt ──
    static inline const juce::Identifier kTreeType { "Pattern" };

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

private:
    mutable juce::SpinLock mutex;
    harpagan::Pattern pattern;
    std::atomic<std::uint32_t> version { 1 };
};
