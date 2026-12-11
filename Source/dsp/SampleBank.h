#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>
#include <vector>

namespace orion
{
    // Muestras de piano real (Salamander Grand Piano, Alexander Holm, CC-BY 3.0),
    // una cada 3 semitonos. Se decodifican una sola vez y se comparten entre instancias.
    struct Sample
    {
        int root = 60;
        double sampleRate = 44100.0;
        float gain = 1.0f;                       // normalizacion de volumen
        juce::AudioBuffer<float> data;            // estereo
    };

    class SampleBank
    {
    public:
        static std::shared_ptr<const SampleBank> get();

        // rank 0 = muestra mas cercana, 1 = la segunda mas cercana...
        const Sample* nearest (int note, int rank) const;
        bool empty() const { return samples.empty(); }
        size_t size() const { return samples.size(); }

    private:
        std::vector<Sample> samples;
        void load();
    };
}
