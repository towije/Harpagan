#pragma once

#include "engine/Pattern.h"

#include <juce_data_structures/juce_data_structures.h>

#include <atomic>
#include <vector>

// Bank (12 patternów + sekwencer) współdzielony między GUI a wątkiem audio.
// GUI czyta i zmienia pod krótką blokadą; wątek audio tylko próbuje ją wziąć
// (tryLock) i kopiuje bank, gdy zmieniła się wersja — nigdy nie czeka.
//
// Historia Undo/Redo (tylko wątek GUI): zmiany następujące po sobie szybciej niż
// kCoalesceMs (np. całe przeciągnięcie myszą) tworzą jeden krok cofania.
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
        const auto now = juce::Time::getMillisecondCounter();
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            if (undoStack.empty() || now - lastEditMs > kCoalesceMs)
                pushLimited (undoStack, bank);
            redoStack.clear();
            fn (bank);
        }
        lastEditMs = now;
        version.fetch_add (1, std::memory_order_release);
    }

    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }
    bool undo() { return step (undoStack, redoStack); }
    bool redo() { return step (redoStack, undoStack); }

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
    static constexpr juce::uint32 kCoalesceMs = 500;
    static constexpr std::size_t kMaxHistory = 64;

    static void pushLimited (std::vector<harpagan::Bank>& stack, const harpagan::Bank& b)
    {
        if (stack.size() >= kMaxHistory)
            stack.erase (stack.begin());
        stack.push_back (b);
    }

    bool step (std::vector<harpagan::Bank>& from, std::vector<harpagan::Bank>& to)
    {
        if (from.empty())
            return false;
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            pushLimited (to, bank);
            bank = from.back();
            from.pop_back();
        }
        lastEditMs = 0; // następna edycja to nowy krok cofania
        version.fetch_add (1, std::memory_order_release);
        return true;
    }

    // Zastępuje bank bez historii (wczytanie stanu) i czyści Undo/Redo.
    void replaceWithoutHistory (const harpagan::Bank& b)
    {
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            bank = b;
            undoStack.clear();
            redoStack.clear();
        }
        version.fetch_add (1, std::memory_order_release);
    }

    mutable juce::SpinLock mutex;
    harpagan::Bank bank;
    std::atomic<std::uint32_t> version { 1 };

    std::vector<harpagan::Bank> undoStack, redoStack;
    juce::uint32 lastEditMs = 0;
};
