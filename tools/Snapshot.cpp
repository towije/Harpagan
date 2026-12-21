// Narzędzie deweloperskie: renderuje edytor wtyczki do plików PNG (bez hosta).
// Użycie: harpagan_snapshot <katalog> [--state=plik] [ŚCIEŻKA ...]   np. harpagan_snapshot /tmp ORDER SEQ
//   --state=plik  wczytuje zapisany stan wtyczki (surowe bajty z getStateInformation) zamiast danych przykładowych
#include "../Source/PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
    void fillDemoData (harpagan::Bank& bank)
    {
        using namespace harpagan;
        auto& pat = bank.patterns[0];
        pat.steps = 12;
        bank.sequencer.on = true;
        bank.sequencer.slots[0] = { 0, 16, 2 };
        bank.sequencer.slots[1] = { 2, 8, 1 };
        bank.sequencer.slots[3] = { 1, 32, 4 };
        auto& o = pat.lane (Lane::Order);
        o.values[3] = 0; o.values[6] = 5; o.values[9] = 2; o.enabled[12] = false;
        o.loopStart = 2; o.loopEnd = 13;
        for (int i = 0; i < 16; ++i)
        {
            pat.lane (Lane::Shift).values[std::size_t (i)] = std::int16_t ((i % 5 - 2) * 20);
            pat.lane (Lane::Length).values[std::size_t (i)] = std::int16_t (1 + i % 4);
            pat.lane (Lane::Accent).values[std::size_t (i)] = std::int16_t (i % 4 == 0 ? 100 : 40);
            pat.lane (Lane::Seq).values[std::size_t (i)] = std::int16_t ((i * 37) & 0x3F);
        }
        pat.lane (Lane::Shift).enabled[5] = false;
    }

    juce::Button* findButton (juce::Component& root, const juce::String& text)
    {
        for (auto* c : root.getChildren())
        {
            if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getButtonText() == text)
                return b;
            if (auto* found = findButton (*c, text))
                return found;
        }
        return nullptr;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    juce::StringArray lanes;
    juce::File stateFile;
    for (int i = 2; i < argc; ++i)
    {
        const juce::String arg (argv[i]);
        if (arg.startsWith ("--state="))
            stateFile = juce::File (arg.fromFirstOccurrenceOf ("=", false, false));
        else
            lanes.add (arg);
    }
    if (lanes.isEmpty()) lanes.add ("ORDER");

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto& p = dynamic_cast<HarpaganProcessor&> (*proc);
    if (stateFile.existsAsFile())
    {
        juce::MemoryBlock data;
        stateFile.loadFileAsData (data);
        p.setStateInformation (data.getData(), int (data.getSize()));
        const auto pat = p.getBankStore().getPattern (0);
        std::printf ("pattern 1: steps=%d playOrder=%d resetOnNewNote=%d order[0..7]=", pat.steps, int (pat.playOrder),
                     int (pat.resetOnNewNote));
        for (int i = 0; i < 8; ++i)
            std::printf ("%d ", int (pat.lane (harpagan::Lane::Order).values[std::size_t (i)]));
        std::printf ("\n");
    }
    else
    {
        p.getBankStore().modify (fillDemoData);
    }

    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc->createEditorAndMakeActive());
        editor->setVisible (true);

        for (const auto& lane : lanes)
        {
            if (auto* tab = findButton (*editor, lane))
                tab->setToggleState (true, juce::sendNotificationSync);

            const auto file = dir.getChildFile ("harpagan-" + lane.toLowerCase() + ".png");
            const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
            file.deleteFile();
            juce::FileOutputStream stream (file);
            juce::PNGImageFormat().writeImageToStream (image, stream);
            std::printf ("%s\n", file.getFullPathName().toRawUTF8());
        }
        proc->editorBeingDeleted (editor.get()); // to, co robi wrapper wtyczki w hoście
    }
    return 0;
}
