#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cstdint>

/*  Motor de sonido de Super Orion.

    Cada tecla suena con DOS capas (A y B). Cada capa es un piano suave construido por sintesis
    aditiva: parciales ligeramente inarmonicos, cuerdas dobles que baten entre si, una
    golpecito de fieltro y resonancias de cuerpo. Lo importante: el timbre de CADA tecla se
    saca de una "semilla" distinta (nota + capa + semilla Orion), asi que do, re, mi... suenan
    como instrumentos parecidos pero no iguales. VARIA decide cuanto se alejan unos de otros. */
namespace orion
{
    struct Params
    {
        // Todo normalizado 0..1 salvo seed y volumen (dB)
        float aTone = 0.35f, aDecay = 0.5f,  aVar = 0.35f;
        float bTone = 0.45f, bDecay = 0.6f,  bVar = 0.5f;
        float blend = 0.35f;            // 0 = solo A, 1 = solo B
        int   seed = 7;                 // "numero Orion": reparte los timbres entre teclas
        float space = 0.25f;            // reverb
        float volumeDb = -2.0f;
    };

    struct LayerParams { float tone, decay, var; int layer; int seed; };

    // Frecuencia de corte (Hz) del filtro de martillo para una tecla: sirve para dibujar
    // el "perfil" de timbres y es la misma cuenta que usa el sonido.
    float layerCutoff (const LayerParams&, int note, float velocity);

    class Engine
    {
    public:
        static constexpr int maxVoices = 16;
        static constexpr int maxOsc = 48;

        void prepare (double sampleRate);
        void setParams (const Params&);
        void noteOn (int note, float velocity);
        void noteOff (int note);
        void setPedal (bool down);
        void allNotesOff();

        // Escribe (sobrescribe) n muestras en L y R
        void render (float* L, float* R, int n);

        int activeVoices() const;

    private:
        struct Layer
        {
            int n = 0;                                  // osciladores activos
            alignas (32) double re[maxOsc], im[maxOsc], cr[maxOsc], ci[maxOsc];
            double atk = 0.0, atkCoef = 0.01;           // subida suave
            double noiseEnv = 0.0, noiseDecay = 0.999, noiseAmp = 0.0, noiseLp = 0.0, noiseCoef = 0.3;
            float panL = 0.7f, panR = 0.7f;
        };

        struct Voice
        {
            bool active = false, held = false, sustained = false, releasing = false;
            int note = 0;
            uint64_t order = 0;
            double env = 1.0;
            Layer layer[2];
        };

        void buildLayer (Layer&, const LayerParams&, int note, float velocity);
        void renderVoice (Voice&, float* L, float* R, int n);
        static double energyOf (const Layer&);
        void releaseVoice (Voice&);

        Params params;
        double sr = 48000.0;
        std::array<Voice, maxVoices> voices;
        uint64_t counter = 0;
        bool pedal = false;
        uint32_t noiseState = 22222u;

        juce::SmoothedValue<float> gA, gB, vol;
        juce::Reverb reverb;
        std::vector<float> gAbuf, gBbuf, volBuf;
        double releaseCoef = 0.9999;
    };
}
