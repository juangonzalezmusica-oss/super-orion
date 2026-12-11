#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
    struct Preset { const char* name; float aT, aD, aV, bT, bD, bV, blend; int seed; float space, vol;
                    bool aOn, bOn, cOn; float cT, cD, cV, cL; };

    const Preset presets[] =
    {
        { "Orion Suave",       0.35f, 0.50f, 0.35f, 0.45f, 0.60f, 0.50f, 0.35f,  7, 0.25f, -2.0f, true, true, true, 0.40f, 0.55f, 0.40f, 0.60f },
        { "Fieltro Intimo",    0.18f, 0.42f, 0.20f, 0.30f, 0.45f, 0.35f, 0.25f, 21, 0.18f, -1.0f, true, true, true, 0.20f, 0.45f, 0.25f, 0.50f },
        { "Cristal y Sala",    0.55f, 0.70f, 0.60f, 0.70f, 0.85f, 0.75f, 0.60f, 42, 0.45f, -3.0f, true, true, false, 0.50f, 0.60f, 0.50f, 0.60f },
        { "Caja de Musica",    0.80f, 0.35f, 0.80f, 0.90f, 0.40f, 0.90f, 0.70f, 13, 0.35f, -5.0f, true, true, false, 0.60f, 0.40f, 0.70f, 0.50f },
        { "Piano de Verdad",   0.35f, 0.50f, 0.20f, 0.45f, 0.60f, 0.30f, 0.30f, 11, 0.22f, -2.0f, false, false, true, 0.45f, 0.65f, 0.45f, 0.80f },
        { "Todas Distintas",   0.40f, 0.55f, 1.00f, 0.50f, 0.65f, 1.00f, 0.50f, 88, 0.30f, -3.0f, true, true, true, 0.45f, 0.60f, 1.00f, 0.70f },
    };

    auto pct (const String& unit = "%")
    {
        return AudioParameterFloatAttributes().withStringFromValueFunction ([unit] (float v, int) { return String (roundToInt (v * 100.0f)) + " " + unit; });
    }
}

AudioProcessorValueTreeState::ParameterLayout OrionProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def, pct()));
    };
    f (PID::aTone, "A Tone", 0.35f);   f (PID::aDecay, "A Decay", 0.5f);   f (PID::aVar, "A Variation", 0.35f);
    f (PID::bTone, "B Tone", 0.45f);   f (PID::bDecay, "B Decay", 0.6f);   f (PID::bVar, "B Variation", 0.5f);
    f (PID::cTone, "C Tone", 0.4f);   f (PID::cDecay, "C Decay", 0.55f);  f (PID::cVar, "C Variation", 0.4f);
    f (PID::cLevel, "C Level", 0.6f);
    // Interruptores: parametro continuo con umbral 0.5 (asi el host guarda y recupera
    // exactamente el mismo valor que ve; con booleanos algunos hosts se desincronizan)
    auto onOff = [&] (const char* id, const char* name)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), 1.0f,
                                                      AudioParameterFloatAttributes()
                                                          .withStringFromValueFunction ([] (float v, int) { return v >= 0.5f ? String ("ON") : String ("OFF"); })
                                                          .withValueFromStringFunction ([] (const String& t) { return t.trim().equalsIgnoreCase ("OFF") ? 0.0f : 1.0f; })));
    };
    onOff (PID::aOn, "A On"); onOff (PID::bOn, "B On"); onOff (PID::cOn, "C On");
    f (PID::blend, "Blend A-B", 0.35f);
    l.add (std::make_unique<AudioParameterInt> (ParameterID { PID::seed, 1 }, "Orion Seed", 1, 99, 7));
    f (PID::space, "Space", 0.25f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { PID::volume, 1 }, "Volume", NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -2.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    return l;
}

OrionProcessor::OrionProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ORION", createLayout())
{
    engine.setBank (orion::SampleBank::get());
}

bool OrionProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

orion::Params OrionProcessor::readParams() const
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    orion::Params p;
    p.aTone = g (PID::aTone); p.aDecay = g (PID::aDecay); p.aVar = g (PID::aVar);
    p.bTone = g (PID::bTone); p.bDecay = g (PID::bDecay); p.bVar = g (PID::bVar);
    p.cTone = g (PID::cTone); p.cDecay = g (PID::cDecay); p.cVar = g (PID::cVar); p.cLevel = g (PID::cLevel);
    p.aOn = g (PID::aOn) > 0.5f; p.bOn = g (PID::bOn) > 0.5f; p.cOn = g (PID::cOn) > 0.5f;
    p.blend = g (PID::blend); p.seed = roundToInt (g (PID::seed));
    p.space = g (PID::space); p.volumeDb = g (PID::volume);
    return p;
}

void OrionProcessor::prepareToPlay (double sr, int block)
{
    lastSr = sr;
    engine.prepare (sr);
    engine.setParams (readParams());
    scratch.setSize (2, jmax (block, 512));
}

void OrionProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();
    keyState.processNextMidiBuffer (midi, 0, total, true);
    engine.setParams (readParams());

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (scratch.getNumSamples() < total) scratch.setSize (2, total, false, false, true);
    float* sL = scratch.getWritePointer (0);
    float* sR = scratch.getWritePointer (1);

    int pos = 0;
    auto renderTo = [&] (int end)
    {
        const int n = end - pos;
        if (n <= 0) return;
        engine.render (sL + pos, sR + pos, n);
        pos = end;
    };

    for (const auto meta : midi)
    {
        renderTo (jlimit (pos, total, meta.samplePosition));
        const auto m = meta.getMessage();
        if (m.isNoteOn())                     engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())               engine.noteOff (m.getNoteNumber());
        else if (m.isSustainPedalOn())        engine.setPedal (true);
        else if (m.isSustainPedalOff())       engine.setPedal (false);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo (total);

    FloatVectorOperations::copy (L, sL, total);
    if (R != nullptr) FloatVectorOperations::copy (R, sR, total);
}

AudioProcessorEditor* OrionProcessor::createEditor() { return new OrionEditor (*this); }

int OrionProcessor::getNumPrograms() { return (int) std::size (presets); }
const String OrionProcessor::getProgramName (int i) { return presets[jlimit (0, getNumPrograms() - 1, i)].name; }

void OrionProcessor::setCurrentProgram (int i)
{
    i = jlimit (0, getNumPrograms() - 1, i);
    currentProgram = i;
    const auto& p = presets[i];
    auto set = [this] (const char* id, float real)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (real));
    };
    set (PID::aTone, p.aT); set (PID::aDecay, p.aD); set (PID::aVar, p.aV);
    set (PID::bTone, p.bT); set (PID::bDecay, p.bD); set (PID::bVar, p.bV);
    set (PID::blend, p.blend); set (PID::seed, (float) p.seed);
    set (PID::space, p.space); set (PID::volume, p.vol);
    set (PID::aOn, p.aOn ? 1.0f : 0.0f); set (PID::bOn, p.bOn ? 1.0f : 0.0f); set (PID::cOn, p.cOn ? 1.0f : 0.0f);
    set (PID::cTone, p.cT); set (PID::cDecay, p.cD); set (PID::cVar, p.cV); set (PID::cLevel, p.cL);
}

void OrionProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void OrionProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OrionProcessor(); }
