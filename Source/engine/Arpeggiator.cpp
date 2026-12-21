#include "Arpeggiator.h"

#include <algorithm>
#include <cmath>

namespace harpagan
{

namespace
{
    constexpr double kEps = 1.0e-9;
    constexpr double kSampleEps = 1.0e-6;     // w próbkach
    constexpr double kJumpTolerancePpq = 0.01;  // większa rozbieżność pozycji = skok transportu
    constexpr double kLateStartSeconds = 0.030; // akord spóźniony o tyle startuje od razu
}

Arpeggiator::Arpeggiator() = default;

double Arpeggiator::rate() const noexcept
{
    const auto i = std::clamp (params.rateIndex, 0, int (kRates.size()) - 1);
    return kRates[std::size_t (i)].quarters;
}

double Arpeggiator::stepTime (long long k) const noexcept
{
    const double r = rate();
    const double swingOffset = (k & 1) ? std::clamp (params.swing, 0.0f, 100.0f) / 100.0 * 0.5 * r : 0.0;
    return gridOrigin + double (k) * r + swingOffset;
}

long long Arpeggiator::gridIndexAtOrBefore (double t) const noexcept
{
    auto k = (long long) std::floor ((t - gridOrigin) / rate() + kEps);
    while (stepTime (k) > t + kEps) // swing mógł przesunąć krok za t
        --k;
    return k;
}

double Arpeggiator::nextStepTime (double from) const noexcept
{
    const auto k0 = gridIndexAtOrBefore (from);
    for (auto k = k0; k < k0 + 4; ++k)
    {
        const double s = stepTime (k);
        if (s >= from - kEps && s > lastStepPpq + kEps)
            return s;
    }
    return stepTime (k0 + 4);
}

long long Arpeggiator::sampleIndex (double t) const noexcept
{
    // pierwsza próbka nie wcześniejsza niż t (z tolerancją na błąd zmiennoprzecinkowy)
    return (long long) std::ceil ((t - blockStart) / ppqPerSample - kSampleEps);
}

int Arpeggiator::toSample (double t) const noexcept
{
    if (ppqPerSample <= 0.0 || blockLength <= 0)
        return 0;
    return (int) std::clamp<long long> (sampleIndex (t), 0, blockLength - 1);
}

void Arpeggiator::process (const BlockInfo& info, const MidiEvent* in, std::size_t numIn, std::vector<MidiEvent>& out)
{
    blockLength = info.numSamples;
    if (blockLength <= 0)
        return;

    const double bpm = info.bpm > 0.0 ? info.bpm : 120.0;
    ppqPerSecond = bpm / 60.0;
    ppqPerSample = ppqPerSecond / info.sampleRate;
    playingNow = info.playing;

    if (info.playing)
    {
        const bool jumped = ! wasPlaying || std::abs (info.ppq - expectedPpq) > kJumpTolerancePpq;
        if (jumped)
        {
            flushSounding (out, 0);
            gridOrigin = 0.0;
            lastStepPpq = kNone;
            forcedStep = kNever;
        }
        blockStart = info.ppq;
    }
    else
    {
        if (wasPlaying)
        {
            // transport zatrzymany: wyciszamy, a trzymane klawisze grają dalej na zegarze wewnętrznym
            flushSounding (out, 0);
            freePpq = expectedPpq;
            gridOrigin = freePpq;
            lastStepPpq = kNone;
            forcedStep = kNever;
        }
        blockStart = freePpq;
    }

    const double blockEnd = blockStart + blockLength * ppqPerSample;
    constexpr long long kNoSample = std::numeric_limits<long long>::max();
    auto sampleOf = [this] (double t) { return std::isfinite (t) ? sampleIndex (t) : kNoSample; };

    long long curSample = 0;
    std::size_t i = 0;

    // Kolejność ustalamy po numerze próbki (liczby całkowite → brak zależności od rozmiaru bloku).
    // Przy tej samej próbce: najpierw note-off, potem wejście, na końcu krok arpeggia.
    for (;;)
    {
        double tOff = kNever;
        std::size_t offIndex = 0;
        for (std::size_t s = 0; s < sounding.size(); ++s)
        {
            if (sounding[s].offPpq < tOff)
            {
                tOff = sounding[s].offPpq;
                offIndex = s;
            }
        }

        // najwcześniejszy czas, który wciąż trafia w bieżącą próbkę
        const double from = blockStart + (double (curSample) - 1.0 + 2.0 * kSampleEps) * ppqPerSample;
        const double tStep = held.empty() ? kNever : std::min (forcedStep, nextStepTime (from));

        const long long sOff = std::max (sampleOf (tOff), curSample);
        const long long sIn = i < numIn ? std::clamp<long long> (in[i].sample, curSample, blockLength - 1) : kNoSample;
        const long long sStep = std::max (sampleOf (tStep), curSample);

        const long long s = std::min ({ sOff, sIn, sStep });
        if (s >= blockLength)
            break;
        curSample = s;

        if (sOff == s)
        {
            const auto& snd = sounding[offIndex];
            out.push_back (MidiEvent::noteOff (int (s), snd.channel, snd.pitch));
            sounding.erase (offIndex);
        }
        else if (sIn == s)
        {
            auto e = in[i++];
            e.sample = int (s);
            handleInput (e, blockStart + double (s) * ppqPerSample, out);
        }
        else
        {
            if (tStep == forcedStep)
                forcedStep = kNever;
            else
                lastStepPpq = tStep;
            fireStep (tStep, out);
        }
    }

    expectedPpq = blockEnd;
    if (! info.playing)
        freePpq = blockEnd;
    wasPlaying = info.playing;
}

void Arpeggiator::handleInput (const MidiEvent& e, double t, std::vector<MidiEvent>& out)
{
    if (e.isNoteOn())
    {
        const bool wasEmpty = held.empty();
        held.noteOn (e.channel(), e.data1, e.data2);

        if (wasEmpty)
        {
            resetPattern();
            noteIndex = 0;
            forcedStep = kNever;

            if (! playingNow)
            {
                // zegar wewnętrzny: siatka startuje od tego klawisza
                gridOrigin = t;
                lastStepPpq = kNone;
            }
            else
            {
                // akord trafił tuż po kroku siatki (np. lekko spóźniona gra) — gramy ten krok od razu,
                // ale dopiero po zebraniu wszystkich nut z tej samej próbki (patrz kolejność w process)
                const double g = stepTime (gridIndexAtOrBefore (t));
                const double tolerance = std::min (0.5 * rate(), kLateStartSeconds * ppqPerSecond);
                if (t - g <= tolerance + kEps && g > lastStepPpq + kEps)
                {
                    lastStepPpq = g;
                    forcedStep = t;
                }
            }
        }
        else if (params.resetOnNewNote)
        {
            resetPattern();
            noteIndex = 0;
        }
    }
    else if (e.isNoteOff())
    {
        held.noteOff (e.channel(), e.data1);
    }
    else if (e.isAllNotesOff())
    {
        held.clear();
        flushSounding (out, e.sample);
        out.push_back (e);
    }
    else
    {
        out.push_back (e);
    }
}

void Arpeggiator::fireStep (double t, std::vector<MidiEvent>& out)
{
    held.build (params.playOrder, params.octaves, expanded);
    if (expanded.empty())
        return;

    noteIndex %= expanded.size();
    const auto& n = expanded[noteIndex];
    ++noteIndex;

    const int pitch = n.pitch + std::clamp (params.transpose, -12, 12);
    if (pitch >= 0 && pitch <= 127)
    {
        const double gate = std::clamp (params.gate, -100.0f, 100.0f);
        const double length = rate() * (1.0 + gate / 200.0);
        startNote (n.channel, pitch, n.velocity, t, t + length, out);
    }

    if (++patternStep >= std::clamp (params.steps, 2, 32))
    {
        patternStep = 0;
        if (params.resetNotesOnPatternEnd)
            noteIndex = 0;
    }
}

void Arpeggiator::startNote (int ch, int pitch, int vel, double t, double off, std::vector<MidiEvent>& out)
{
    const int sample = toSample (t);

    for (std::size_t s = 0; s < sounding.size(); ++s)
    {
        if (sounding[s].channel == ch && sounding[s].pitch == pitch)
        {
            out.push_back (MidiEvent::noteOff (sample, ch, pitch)); // ponowne uderzenie tej samej nuty
            sounding.erase (s);
            break;
        }
    }

    if (sounding.push_back ({ std::uint8_t (ch), std::uint8_t (pitch), off }))
        out.push_back (MidiEvent::noteOn (sample, ch, pitch, vel));
}

void Arpeggiator::flushSounding (std::vector<MidiEvent>& out, int sample)
{
    for (const auto& s : sounding)
        out.push_back (MidiEvent::noteOff (sample, s.channel, s.pitch));
    sounding.clear();
}

void Arpeggiator::resetPattern() noexcept
{
    patternStep = 0;
}

void Arpeggiator::reset (std::vector<MidiEvent>& out, int sample)
{
    flushSounding (out, sample);
    held.clear();
    resetPattern();
    noteIndex = 0;
    lastStepPpq = kNone;
    forcedStep = kNever;
}

} // namespace harpagan
