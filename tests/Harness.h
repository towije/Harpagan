#pragma once

#include "engine/Arpeggiator.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace harpagan::test
{

// Zdarzenie z pozycją bezwzględną (w próbkach od początku symulacji).
struct AbsEvent
{
    long long sample;
    MidiEvent event;
};

struct Note
{
    long long on, off;
    int pitch, velocity, channel;
};

// Symulowany host: transport stały (tempo, odtwarzanie od ppqStart), dzielenie na bloki.
struct Host
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
    bool playing = true;
    double ppqStart = 0.0;
    int blockSize = 512;

    double samplesPerQuarter() const { return sampleRate * 60.0 / bpm; }
    long long q (double quarters) const { return (long long) std::llround (quarters * samplesPerQuarter()); }

    std::vector<AbsEvent> run (Arpeggiator& arp, std::vector<AbsEvent> input, long long totalSamples) const
    {
        std::stable_sort (input.begin(), input.end(), [] (auto& a, auto& b) { return a.sample < b.sample; });

        std::vector<AbsEvent> result;
        std::vector<MidiEvent> blockIn, blockOut;
        std::size_t next = 0;

        for (long long pos = 0; pos < totalSamples; pos += blockSize)
        {
            const int n = (int) std::min<long long> (blockSize, totalSamples - pos);
            blockIn.clear();
            while (next < input.size() && input[next].sample < pos + n)
            {
                const auto& a = input[next++];
                auto e = a.event;
                e.sample = int (a.sample - pos);
                blockIn.push_back (e);
            }

            BlockInfo info;
            info.sampleRate = sampleRate;
            info.numSamples = n;
            info.bpm = bpm;
            info.playing = playing;
            info.ppq = ppqStart + double (pos) / samplesPerQuarter();

            blockOut.clear();
            arp.process (info, blockIn.data(), blockIn.size(), blockOut);
            for (auto& e : blockOut)
                result.push_back ({ pos + e.sample, e });
        }
        return result;
    }
};

inline AbsEvent on (long long s, int pitch, int vel = 100, int ch = 0) { return { s, MidiEvent::noteOn (0, ch, pitch, vel) }; }
inline AbsEvent off (long long s, int pitch, int ch = 0) { return { s, MidiEvent::noteOff (0, ch, pitch) }; }

// Zamienia strumień zdarzeń na listę nut (parowanie on/off). Nuta bez off ma off = -1.
inline std::vector<Note> toNotes (const std::vector<AbsEvent>& events)
{
    std::vector<Note> notes;
    for (auto& e : events)
    {
        if (e.event.isNoteOn())
        {
            notes.push_back ({ e.sample, -1, e.event.data1, e.event.data2, e.event.channel() });
        }
        else if (e.event.isNoteOff())
        {
            for (auto& n : notes)
                if (n.off < 0 && n.pitch == e.event.data1 && n.channel == e.event.channel())
                {
                    n.off = e.sample;
                    break;
                }
        }
    }
    return notes;
}

inline std::vector<int> pitches (const std::vector<Note>& notes)
{
    std::vector<int> p;
    for (auto& n : notes)
        p.push_back (n.pitch);
    return p;
}

inline std::vector<long long> onsets (const std::vector<Note>& notes)
{
    std::vector<long long> s;
    for (auto& n : notes)
        s.push_back (n.on);
    return s;
}

} // namespace harpagan::test
