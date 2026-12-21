#pragma once

#include "engine/Pattern.h"

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>

// Bank (12 patternów + sekwencer) współdzielony między GUI a wątkiem audio.
// GUI czyta i zmienia pod krótką blokadą; wątek audio tylko próbuje ją wziąć
// (tryLock) i kopiuje bank, gdy zmieniła się wersja — nigdy nie czeka.
class BankStore
{
public:
    harpagan::Pattern getPattern (int index) const
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return bank.patterns[std::size_t (juce::jlimit (0, harpagan::kNumPatterns - 1, index))];
    }

    harpagan::PatternSequencer getSequencer() const
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return bank.sequencer;
    }

    harpagan::Bank getBank() const
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return bank;
    }

    template <typename Fn>
    void modify (Fn&& fn)
    {
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            fn (bank);
        }
        version.fetch_add (1, std::memory_order_release);
    }

    // Wątek audio: kopiuje bank do `dst`, jeśli zmienił się od `seenVersion`.
    bool tryCopyIfChanged (harpagan::Bank& dst, std::uint32_t& seenVersion) const noexcept
    {
        const auto v = version.load (std::memory_order_acquire);
        if (v == seenVersion)
            return false;
        const juce::SpinLock::ScopedTryLockType lock (mutex);
        if (! lock.isLocked())
            return false;
        dst = bank;
        seenVersion = v;
        return true;
    }

    std::uint32_t getVersion() const noexcept { return version.load (std::memory_order_acquire); }

    // ── zapis / odczyt ──
    static inline const juce::Identifier kTreeType { "Bank" };
    static inline const juce::Identifier kLegacyPatternType { "Pattern" }; // stan sprzed banku (jeden pattern)

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

    // Pojedynczy pattern ↔ ValueTree (kopiuj/wklej, zgodność wstecz).
    static juce::ValueTree patternToTree (const harpagan::Pattern&, int index);
    static harpagan::Pattern patternFromTree (const juce::ValueTree&);

private:
    mutable juce::SpinLock mutex;
    harpagan::Bank bank;
    std::atomic<std::uint32_t> version { 1 };
};
