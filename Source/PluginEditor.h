#pragma once

#include "PluginProcessor.h"

namespace UI
{
    const juce::Colour navyTop    { 0xff070b24 };
    const juce::Colour navyBottom { 0xff1d1550 };
    const juce::Colour gold       { 0xfff4c872 };
    const juce::Colour ice        { 0xff7fcaff };
    const juce::Colour rose       { 0xffff9cc4 };
    const juce::Colour ink        { 0xffe9ecff };

    class OrionLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        OrionLookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
        void drawLabel (juce::Graphics&, juce::Label&) override;
    };

    // Un mando con su nombre encima
    class KnobUnit : public juce::Component
    {
    public:
        KnobUnit (juce::AudioProcessorValueTreeState&, const char* paramID, const juce::String& name, juce::Colour accent);
        void resized() override;
        juce::Slider slider;
    private:
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
}

class OrionEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OrionEditor (OrionProcessor&);
    ~OrionEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void renderBackground();
    void drawProfile (juce::Graphics&, juce::Rectangle<float> area, int layer, juce::Colour c) const;

    OrionProcessor& proc;
    UI::OrionLookAndFeel lnf;

    UI::KnobUnit aTone, aDecay, aVar, bTone, bDecay, bVar, blend, seed, space, volume;
    juce::MidiKeyboardComponent keyboard;
    juce::ComboBox presetBox;

    juce::Image background;
    juce::Rectangle<int> cardA, cardMid, cardB;
    juce::Rectangle<float> profileA, profileB;
    orion::Params lastParams;
    float lastScale = 0.0f;
};
