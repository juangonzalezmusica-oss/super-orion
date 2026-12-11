#include "SampleBank.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include "BinaryData.h"
#include <algorithm>
#include <mutex>
#include <array>

namespace orion
{
    namespace
    {
        int rootFromName (juce::String name)   // "sal_Ds4.ogg" -> 63
        {
            name = name.fromFirstOccurrenceOf ("_", false, false).upToFirstOccurrenceOf (".", false, false);
            const auto letters = name.retainCharacters ("ABCDEFGs");
            const int octave = name.getTrailingIntValue();
            int pc = -1;
            if (letters == "C") pc = 0; else if (letters == "Ds") pc = 3; else if (letters == "Fs") pc = 6; else if (letters == "A") pc = 9;
            if (pc < 0) return -1;
            return (octave + 1) * 12 + pc;
        }
    }

    SampleBank::SampleBank()
    {
        loader = std::thread ([this]
        {
            load();
            ready.store (true, std::memory_order_release);
        });
    }

    SampleBank::~SampleBank()
    {
        cancel = true;
        if (loader.joinable()) loader.join();
    }

    std::shared_ptr<const SampleBank> SampleBank::get()
    {
        static std::mutex m;
        static std::weak_ptr<const SampleBank> cache;
        std::lock_guard<std::mutex> lock (m);
        if (auto s = cache.lock()) return s;
        auto bank = std::make_shared<SampleBank>();
        cache = bank;
        return bank;
    }

    void SampleBank::load()
    {
        juce::OggVorbisAudioFormat ogg;
        juce::AudioBuffer<float> tmp;
        for (int i = 0; i < BinaryData::namedResourceListSize && ! cancel; ++i)
        {
            const juce::String file (BinaryData::originalFilenames[i]);
            if (! file.startsWith ("sal_")) continue;
            const int root = rootFromName (file);
            if (root < 0) continue;

            int size = 0;
            const char* bytes = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
            if (bytes == nullptr || size <= 0) continue;

            std::unique_ptr<juce::AudioFormatReader> reader (
                ogg.createReaderFor (new juce::MemoryInputStream (bytes, (size_t) size, false), true));
            if (reader == nullptr) continue;

            Sample s;
            s.root = root;
            s.sampleRate = reader->sampleRate;
            const int len = (int) reader->lengthInSamples;
            tmp.setSize (2, len + 4, false, false, true);
            tmp.clear();
            reader->read (&tmp, 0, len, 0, true, true);

            // Volumen parecido entre muestras (RMS del primer segundo)
            const int n = std::min (len, (int) s.sampleRate);
            double e = 0.0;
            for (int c = 0; c < 2; ++c)
            {
                const float* d = tmp.getReadPointer (c);
                for (int k = 0; k < n; ++k) e += (double) d[k] * d[k];
            }
            const double rms = std::sqrt (e / std::max (1, 2 * n));
            s.gain = (rms > 1.0e-6 ? (float) (0.12 / rms) : 1.0f) / 32767.0f;

            s.length = len + 4;
            for (int c = 0; c < 2; ++c)
            {
                const float* d = tmp.getReadPointer (c);
                s.ch[c].resize ((size_t) s.length);
                for (int k = 0; k < s.length; ++k)
                    s.ch[c][(size_t) k] = (int16_t) juce::jlimit (-32767, 32767, (int) std::lround (d[k] * 32767.0f));
            }
            samples.push_back (std::move (s));
        }
        std::sort (samples.begin(), samples.end(), [] (const Sample& a, const Sample& b) { return a.root < b.root; });
    }

    const Sample* SampleBank::nearest (int note, int rank) const
    {
        if (! isReady() || samples.empty()) return nullptr;
        // Sin reservar memoria: se llama desde el hilo de audio
        std::array<std::pair<int, int>, 64> d {};
        const int count = std::min ((int) samples.size(), 64);
        for (int i = 0; i < count; ++i)
        {
            // A igualdad, mejor la muestra de debajo (se estira hacia arriba, suena mas natural)
            const int diff = std::abs (samples[(size_t) i].root - note) * 2 + (samples[(size_t) i].root > note ? 1 : 0);
            d[(size_t) i] = { diff, i };
        }
        rank = juce::jlimit (0, count - 1, rank);
        std::nth_element (d.begin(), d.begin() + rank, d.begin() + count);
        return &samples[(size_t) d[(size_t) rank].second];
    }
}
