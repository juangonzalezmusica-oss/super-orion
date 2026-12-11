#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <memory>
#include <vector>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdint>

namespace orion
{
    // Muestras de piano real (Salamander Grand Piano, Alexander Holm, CC-BY 3.0),
    // una cada 3 semitonos. Se decodifican una sola vez y se comparten entre instancias.
    struct Sample
    {
        int root = 60;
        double sampleRate = 44100.0;
        float gain = 1.0f;                       // normalizacion de volumen
        int length = 0;                           // muestras por canal
        std::vector<int16_t> ch[2];               // estereo en 16 bits (la mitad de memoria)
    };

    // Se carga en segundo plano: el plugin se abre al instante y la capa C empieza a sonar
    // en cuanto termina (menos de medio segundo).
    class SampleBank
    {
    public:
        SampleBank();
        ~SampleBank();
        static std::shared_ptr<const SampleBank> get();

        bool isReady() const { return ready.load (std::memory_order_acquire); }
        void waitUntilReady() const { while (! isReady()) std::this_thread::sleep_for (std::chrono::milliseconds (2)); }

        // rank 0 = muestra mas cercana, 1 = la segunda mas cercana... (nullptr si aun no esta lista)
        const Sample* nearest (int note, int rank) const;
        bool empty() const { return ! isReady() || samples.empty(); }
        size_t size() const { return isReady() ? samples.size() : 0; }

    private:
        std::vector<Sample> samples;
        std::atomic<bool> ready { false }, cancel { false };
        std::thread loader;
        void load();
    };
}
