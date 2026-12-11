#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/OrionEngine.h"

namespace PID
{
    inline constexpr auto aTone = "aTone";   inline constexpr auto aDecay = "aDecay";   inline constexpr auto aVar = "aVar";
    inline constexpr auto bTone = "bTone";   inline constexpr auto bDecay = "bDecay";   inline constexpr auto bVar = "bVar";
    inline constexpr auto cTone = "cTone";   inline constexpr auto cDecay = "cDecay";   inline constexpr auto cVar = "cVar";
    inline constexpr auto cLevel = "cLevel";
    inline constexpr auto aOn = "aOn";       inline constexpr auto bOn = "bOn";         inline constexpr auto cOn = "cOn";
    inline constexpr auto blend = "blend";   inline constexpr auto seed = "seed";
    inline constexpr auto space = "space";   inline constexpr auto volume = "volume";
}

class OrionProcessor : public juce::AudioProcessor
{
public:
    OrionProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Super Orion"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    orion::Params readParams() const;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyState;     // teclado de la interfaz + notas que llegan de la DAW

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    orion::Engine engine;
    int currentProgram = 0;
    double lastSr = 0.0;
    juce::AudioBuffer<float> scratch;
};
