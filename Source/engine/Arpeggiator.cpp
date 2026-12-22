#include "Arpeggiator.h"

#include <algorithm>
#include <cmath>

namespace harpagan
{

namespace
{
    constexpr double kEps = 1.0e-9;
    constexpr double kSampleEps = 1.0e-6;       // w próbkach
    constexpr double kJumpTolerancePpq = 0.01;  // większa rozbieżność pozycji = skok transportu
    constexpr double kLateStartSeconds = 0.030; // akord spóźniony o tyle startuje od razu
    constexpr double kMinGateFactor = 0.05;
}

Arpeggiator::Arpeggiator() = default;

void Arpeggiator::setParams (const ArpParams& p) noexcept
{
    if (p.rateIndex != params.rateIndex)
        haveNextK = false; // inna siatka — następny krok wyznaczymy od nowa
    params = p;
}

// ─── Czas ────────────────────────────────────────────────────────────────────

double Arpeggiator::rate() const noexcept
{
    const auto i = std::clamp (params.rateIndex, 0, int (kRates.size()) - 1);
    return kRates[std::size_t (i)].quarters;
}

double Arpeggiator::gridTime (long long k) const noexcept
{
    const double r = rate();
    const double swingOffset = (k & 1) ? std::clamp (params.swing, 0.0f, 100.0f) / 100.0 * 0.5 * r : 0.0;
    return gridOrigin + double (k) * r + swingOffset;
}

long long Arpeggiator::gridIndexAtOrBefore (double t) const noexcept
{
    auto k = (long long) std::floor ((t - gridOrigin) / rate() + kEps);
    while (gridTime (k) > t + kEps) // swing mógł przesunąć krok za t
        --k;
    return k;
}

double Arpeggiator::shiftOffset() noexcept
{
    const int v = pat().lane (Lane::Shift).effective (Lane::Shift, laneCurrent (Lane::Shift));
    return double (v) / 100.0 * rate();
}

double Arpeggiator::nextStepTime (double from) noexcept
{
    if (! haveNextK)
    {
        nextK = gridIndexAtOrBefore (from);
        if (gridTime (nextK) < from - kEps)
            ++nextK;
        haveNextK = true;
    }
    return std::max (gridTime (nextK) + shiftOffset(), lastFire);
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

std::uint32_t Arpeggiator::nextRandom() noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

// ─── Blok ────────────────────────────────────────────────────────────────────

void Arpeggiator::process (const BlockInfo& info, const MidiEvent* in, std::size_t numIn, std::vector<MidiEvent>& out)
{
    blockLength = info.numSamples;
    if (blockLength <= 0)
        return;

    if (! isRunning())
        active = bank.sequencer.on && bank.sequencer.nextUsed (0) >= 0
                   ? bank.sequencer.slots[std::size_t (bank.sequencer.nextUsed (0))].pattern
                   : selectedPattern();
    else if (awaitingFirstStep && ! bank.sequencer.on && selectedPattern() != active)
        switchPattern (selectedPattern()); // zmiana między ostatnim krokiem a linią: gra już nowy pattern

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
            haveNextK = false;
            lastFire = kNone;
            forcedStep = kNever;
            releaseGrace = false;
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
            haveNextK = false;
            lastFire = kNone;
            forcedStep = kNever;
            releaseGrace = false;
        }
        blockStart = freePpq;
    }

    constexpr long long kNoSample = std::numeric_limits<long long>::max();
    auto sampleOf = [this] (double t) { return std::isfinite (t) ? sampleIndex (t) : kNoSample; };

    long long curSample = 0;
    std::size_t i = 0;

    // Kolejność ustalamy po numerze próbki (liczby całkowite → brak zależności od rozmiaru bloku).
    // Przy tej samej próbce: note-off, wejście, podkrok DIV, krok arpeggia.
    for (;;)
    {
        double tOff = kNever;
        std::size_t offIndex = 0;
        for (std::size_t s = 0; s < sounding.size(); ++s)
            if (sounding[s].offPpq < tOff)
            {
                tOff = sounding[s].offPpq;
                offIndex = s;
            }

        double tPend = kNever;
        std::size_t pendIndex = 0;
        for (std::size_t s = 0; s < pendingOns.size(); ++s)
            if (pendingOns[s].onPpq < tPend)
            {
                tPend = pendingOns[s].onPpq;
                pendIndex = s;
            }

        // najwcześniejszy czas, który wciąż trafia w bieżącą próbkę
        const double from = blockStart + (double (curSample) - 1.0 + 2.0 * kSampleEps) * ppqPerSample;
        const double tStep = (held.empty() && ! releaseGrace) ? kNever : std::min (forcedStep, nextStepTime (from));

        const long long sOff = std::max (sampleOf (tOff), curSample);
        const long long sIn = i < numIn ? std::clamp<long long> (in[i].sample, curSample, blockLength - 1) : kNoSample;
        const long long sPend = std::max (sampleOf (tPend), curSample);
        const long long sStep = std::max (sampleOf (tStep), curSample);

        const long long s = std::min ({ sOff, sIn, sPend, sStep });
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
        else if (sPend == s)
        {
            const auto p = pendingOns[pendIndex];
            pendingOns.erase (pendIndex);
            startNote (p.channel, p.pitch, p.velocity, p.onPpq, p.offPpq, out);
        }
        else
        {
            if (tStep == forcedStep)
                forcedStep = kNever;
            else
                ++nextK;
            lastFire = tStep;
            if (held.empty())
                releaseGrace = false; // nikt nie zagrał do następnego kroku — arp się zatrzymuje
            else
                fireStep (tStep, out);
        }
    }

    expectedPpq = blockStart + blockLength * ppqPerSample;
    if (! info.playing)
        freePpq = expectedPpq;
    wasPlaying = info.playing;
}

// ─── Wejście ─────────────────────────────────────────────────────────────────

void Arpeggiator::handleInput (const MidiEvent& e, double t, std::vector<MidiEvent>& out)
{
    if (e.isNoteOn())
    {
        const bool wasEmpty = held.empty();
        held.noteOn (e.channel(), e.data1, e.data2);

        if (wasEmpty && ! releaseGrace)
            startArp (t);
        else if (pat().resetOnNewNote)
            resetLanes (false);
        releaseGrace = false;
    }
    else if (e.isNoteOff())
    {
        held.noteOff (e.channel(), e.data1);
        if (held.empty() && params.noteRelease)
            releaseGrace = true;
    }
    else if (e.isAllNotesOff())
    {
        held.clear();
        releaseGrace = false;
        flushSounding (out, e.sample);
        out.push_back (e);
    }
    else
    {
        out.push_back (e);
    }
}

void Arpeggiator::startArp (double t)
{
    startPatternChain();
    resetLanes (false);
    playedLanePos.fill (-1);
    playedPatternStep = -1;
    forcedStep = kNever;
    lastFire = t;

    if (! playingNow)
    {
        // zegar wewnętrzny: siatka startuje od tego klawisza
        gridOrigin = t;
        nextK = 0;
        haveNextK = true;
        return;
    }

    // akord tuż po kroku siatki (lekko spóźniona gra) — gramy ten krok od razu, ale dopiero
    // po zebraniu wszystkich nut z tej samej próbki (kroki mają najniższy priorytet w process)
    const auto k = gridIndexAtOrBefore (t);
    const double tolerance = std::min (0.5 * rate(), kLateStartSeconds * ppqPerSecond);
    nextK = k + 1;
    haveNextK = true;

    if (t - gridTime (k) <= tolerance + kEps)
        forcedStep = t;
}

// ─── Krok ────────────────────────────────────────────────────────────────────

int Arpeggiator::laneCurrent (Lane l) noexcept
{
    const auto i = std::size_t (l);
    lanePos[i] = laneCursor[i].current (laneStart (l), laneEnd (l), pat().lane (l).dir);
    return lanePos[i];
}

void Arpeggiator::fireStep (double t, std::vector<MidiEvent>& out)
{
    held.build (pat().playOrder, params.octaves, expanded);

    std::array<int, kNumLanes> pos {};
    for (int l = 0; l < kNumLanes; ++l)
        pos[std::size_t (l)] = laneCurrent (Lane (l));

    awaitingFirstStep = false;
    playedLanePos = pos;
    playedPatternStep = patternStep;
    playedPattern = active;
    playedSeqSlot = sequencerActive() ? seqSlot : -1;

    auto at = [&] (Lane l) { return pos[std::size_t (l)]; };
    auto value = [&] (Lane l) { return pat().lane (l).effective (l, at (l)); };
    auto active = [&] (Lane l) { return pat().lane (l).active (at (l)); };

    // ── wybór nut ──
    FixedVector<ListNote, 8> chosen;
    const auto& orderLane = pat().lane (Lane::Order);
    const bool muted = orderLane.on && ! orderLane.enabled[std::size_t (at (Lane::Order))];
    const int m = int (expanded.size());

    if (m > 0)
    {
        const int seqMask = value (Lane::Seq);

        if (active (Lane::Seq) && seqMask != 0)
        {
            // SEQ: nuty wskazane maską, licząc od najniższej
            NoteList::Expanded sorted = expanded;
            std::stable_sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.pitch < b.pitch; });
            for (int b = 0; b < 8 && b < m; ++b)
                if (seqMask & (1 << b))
                    chosen.push_back (sorted[std::size_t (b)]);
        }
        else
        {
            const auto mode = orderLane.on ? OrderMode (value (Lane::Order)) : OrderMode::Next;

            auto byPitch = [&] (bool highest)
            {
                std::size_t best = 0;
                for (std::size_t j = 1; j < expanded.size(); ++j)
                    if (highest ? expanded[j].pitch > expanded[best].pitch : expanded[j].pitch < expanded[best].pitch)
                        best = j;
                return expanded[best];
            };
            auto next = [&]
            {
                chosen.push_back (expanded[std::size_t (noteCursor.current (0, m - 1, orderLane.dir))]);
                noteCursor.advance (0, m - 1, orderLane.dir);
            };

            switch (mode)
            {
                case OrderMode::Off:   break; // nic nie gra, lista stoi
                case OrderMode::Next:  next(); break;
                case OrderMode::Prev:
                    if (lastPlayed.empty()) next();
                    else chosen = lastPlayed;
                    break;
                case OrderMode::First: chosen.push_back (expanded[0]); break;
                case OrderMode::Last:  chosen.push_back (expanded[std::size_t (m - 1)]); break;
                case OrderMode::Hi:    chosen.push_back (byPitch (true)); break;
                case OrderMode::Low:   chosen.push_back (byPitch (false)); break;
                case OrderMode::Rnd:   chosen.push_back (expanded[nextRandom() % std::uint32_t (m)]); break;
            }
        }
    }

    if (muted)
        chosen.clear(); // wyłączony krok ORDER: cisza (lista nut przesunęła się normalnie)
    else if (! chosen.empty())
        lastPlayed = chosen;

    // ── długość, podział, wysokość, głośność ──
    const double stepLength = rate() * value (Lane::Length);
    const double gateFactor = active (Lane::Gate)
                                ? std::max (kMinGateFactor, 1.0 + value (Lane::Gate) / 100.0)
                                : 1.0 + std::clamp (params.gate, -100.0f, 100.0f) / 200.0;
    const int div = std::max (1, value (Lane::Div));
    const double sub = stepLength / div;
    const double noteLength = sub * gateFactor;
    const int transpose = std::clamp (params.transpose, -12, 12) + value (Lane::Transp);

    // ACCENT: mnożnik 0..2; gdy najmocniejszy akcent przekroczyłby 127, wszystkie nuty są ściszane
    const auto& accentLane = pat().lane (Lane::Accent);
    const double accent = value (Lane::Accent) / 50.0;
    double maxAccent = 1.0;
    if (accentLane.on)
        for (int s = laneStart (Lane::Accent); s <= laneEnd (Lane::Accent); ++s)
            maxAccent = std::max (maxAccent, accentLane.effective (Lane::Accent, s) / 50.0);

    for (const auto& n : chosen)
    {
        const int pitch = n.pitch + transpose;
        if (pitch < 0 || pitch > 127)
            continue;
        const double base = std::min (double (n.velocity), 127.0 / maxAccent);
        const int vel = std::clamp ((int) std::lround (base * accent), 1, 127);

        startNote (n.channel, pitch, vel, t, t + noteLength, out);
        for (int d = 1; d < div; ++d)
        {
            const double on = t + d * sub;
            pendingOns.push_back ({ on, on + noteLength, n.channel, std::uint8_t (pitch), std::uint8_t (vel) });
        }
    }

    advanceLanes();
    onStepDone();
}

void Arpeggiator::advanceLanes() noexcept
{
    for (int l = 0; l < kNumLanes; ++l)
    {
        const auto lane = Lane (l);
        auto& c = laneCursor[std::size_t (l)];
        c.advance (laneStart (lane), laneEnd (lane), pat().lane (lane).dir);
        lanePos[std::size_t (l)] = c.pos;
    }

}

// ─── Patterny i sekwencer patternów ──────────────────────────────────────────

bool Arpeggiator::sequencerActive() const noexcept
{
    return bank.sequencer.on && seqSlot >= 0 && bank.sequencer.slots[std::size_t (seqSlot)].used();
}

// Start arpeggia: pattern z pierwszego slotu sekwencera albo wybrany parametrem.
void Arpeggiator::startPatternChain() noexcept
{
    seqStepCount = 0;
    seqRepeat = 0;
    seqSlot = bank.sequencer.on ? bank.sequencer.nextUsed (0) : -1;
    active = seqSlot >= 0 ? bank.sequencer.slots[std::size_t (seqSlot)].pattern : selectedPattern();
    awaitingFirstStep = seqSlot < 0;
}

void Arpeggiator::switchPattern (int index) noexcept
{
    active = std::clamp (index, 0, kNumPatterns - 1);
    patternStep = 0;
    for (auto& c : laneCursor)
        c.reset();
    if (pat().lane (Lane::Order).resetOnPatternReset)
    {
        noteCursor.reset();
        lastPlayed.clear();
    }
}

// Po każdym zagranym kroku: koniec patternu, zmiana slotu sekwencera, zmiana wybranego patternu.
void Arpeggiator::onStepDone() noexcept
{
    const bool patternEnded = ++patternStep >= patSteps();
    const auto& seq = bank.sequencer;

    if (seq.on)
    {
        if (! sequencerActive())
        {
            // sekwencer włączony w trakcie albo bieżący slot wyczyszczony — wchodzimy z końcem patternu
            if (patternEnded)
            {
                seqSlot = seq.nextUsed (seqSlot < 0 ? 0 : seqSlot);
                seqStepCount = 0;
                seqRepeat = 0;
                if (seqSlot >= 0)
                    switchPattern (seq.slots[std::size_t (seqSlot)].pattern);
                else
                    resetLanes (true);
            }
            return;
        }

        const auto& slot = seq.slots[std::size_t (seqSlot)];
        if (++seqStepCount >= std::clamp (slot.length, 1, kMaxSlotLength))
        {
            seqStepCount = 0;
            if (++seqRepeat >= std::clamp (slot.repeat, 1, kMaxSlotRepeat))
            {
                seqRepeat = 0;
                seqSlot = seq.nextUsed ((seqSlot + 1) % kNumSeqSlots);
            }
            switchPattern (seq.slots[std::size_t (seqSlot)].pattern); // nowy slot lub powtórzenie: od kroku 1
        }
        else if (patternEnded)
        {
            resetLanes (true);
        }
        return;
    }

    seqSlot = -1;
    if (patternEnded)
    {
        if (selectedPattern() != active)
            switchPattern (selectedPattern()); // zmiana patternu wchodzi z końcem bieżącego
        else
            resetLanes (true);
        awaitingFirstStep = true; // do kroku 1 wybór można jeszcze zmienić (patrz process)
    }
}

void Arpeggiator::resetLanes (bool patternResetOnly) noexcept
{
    patternStep = 0;
    for (int l = 0; l < kNumLanes; ++l)
        if (! patternResetOnly || pat().lanes[std::size_t (l)].resetOnPatternReset)
            laneCursor[std::size_t (l)].reset();

    if (! patternResetOnly || pat().lane (Lane::Order).resetOnPatternReset)
    {
        noteCursor.reset();
        lastPlayed.clear();
    }
}

// ─── Nuty wyjściowe ──────────────────────────────────────────────────────────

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
    pendingOns.clear();
}

void Arpeggiator::reset (std::vector<MidiEvent>& out, int sample)
{
    flushSounding (out, sample);
    held.clear();
    releaseGrace = false;
    awaitingFirstStep = false;
    resetLanes (false);
    haveNextK = false;
    lastFire = kNone;
    forcedStep = kNever;
}

} // namespace harpagan
