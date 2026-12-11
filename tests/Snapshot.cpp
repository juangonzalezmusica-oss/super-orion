#include "PluginProcessor.h"
#include "PluginEditor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    OrionProcessor proc;
    proc.prepareToPlay (48000, 512);
    if (argc > 2)
        for (auto t : juce::StringArray::fromTokens (argv[2], ",", ""))
            if (auto* p = proc.apvts.getParameter (t.upToFirstOccurrenceOf ("=", false, false)))
                p->setValueNotifyingHost (p->convertTo0to1 (t.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditorIfNeeded());
    proc.keyState.noteOn (1, 60, 0.8f); proc.keyState.noteOn (1, 64, 0.8f); proc.keyState.noteOn (1, 67, 0.8f);
    juce::Timer::callAfterDelay (400, [] { juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    ed.reset();
    proc.editorBeingDeleted (nullptr);
    return 0;
}
