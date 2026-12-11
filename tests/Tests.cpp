#include "dsp/OrionEngine.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <vector>

using namespace orion;

static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("  FALLA: %s\n", msg); ++failures; } } while (0)

static std::shared_ptr<const SampleBank> theBank() { static auto b = SampleBank::get(); b->waitUntilReady(); return b; }

static std::vector<float> renderNote (Params p, int note, double seconds, double sr = 48000.0)
{
    Engine e; e.setBank (theBank()); e.prepare (sr); e.setParams (p);
    e.noteOn (note, 0.8f);
    const int n = (int) (seconds * sr);
    std::vector<float> L ((size_t) n), R ((size_t) n);
    for (int i = 0; i < n; i += 256)
        e.render (L.data() + i, R.data() + i, std::min (256, n - i));
    return L;
}

// brillo = energia de la derivada / energia (sube con los agudos)
static double brightness (const std::vector<float>& x)
{
    double e = 0, d = 0;
    for (size_t i = 1; i < x.size(); ++i) { e += (double) x[i] * x[i]; const double q = x[i] - x[i - 1]; d += q * q; }
    return e > 0 ? std::sqrt (d / e) : 0.0;
}

static double spreadAround (const Params& p)
{
    // Desviacion del brillo respecto a una recta (el brillo natural crece con la nota)
    std::vector<double> xs, ys;
    for (int n = 48; n <= 84; n += 2) { xs.push_back (n); ys.push_back (std::log (brightness (renderNote (p, n, 0.4)))); }
    double mx = 0, my = 0; const double N = (double) xs.size();
    for (size_t i = 0; i < xs.size(); ++i) { mx += xs[i]; my += ys[i]; }
    mx /= N; my /= N;
    double sxy = 0, sxx = 0;
    for (size_t i = 0; i < xs.size(); ++i) { sxy += (xs[i] - mx) * (ys[i] - my); sxx += (xs[i] - mx) * (xs[i] - mx); }
    const double k = sxy / sxx;
    double s = 0;
    for (size_t i = 0; i < xs.size(); ++i) { const double r = ys[i] - (my + k * (xs[i] - mx)); s += r * r; }
    return std::sqrt (s / N);
}

static int renderDemo (const char* path, const char* mode)
{
    Params p; p.space = 0.35f; p.aVar = 0.45f; p.bVar = 0.6f; p.blend = 0.4f;
    if (juce::String (mode) == "c") { p.aOn = false; p.bOn = false; p.cOn = true; p.cLevel = 0.9f; p.cVar = 0.5f; }
    Engine e; e.setBank (theBank()); e.prepare (44100.0); e.setParams (p);
    const int total = 44100 * 26;
    juce::AudioBuffer<float> out (2, total);
    // Frase lenta: Am - F - C - G, arpegiada y con melodia arriba
    const int chords[4][4] = { { 45, 57, 60, 64 }, { 41, 53, 57, 60 }, { 48, 55, 60, 64 }, { 43, 55, 59, 62 } };
    const int melody[4][4] = { { 76, 72, 71, 72 }, { 77, 76, 72, 69 }, { 79, 76, 72, 76 }, { 74, 71, 67, 71 } };
    for (int bar = 0; bar < 8; ++bar)
    {
        const int c = bar % 4;
        const int start = (int) (bar * 3.0 * 44100.0);
        struct Ev { int at; int note; bool on; float vel; };
        std::vector<Ev> evs;
        for (int k = 0; k < 4; ++k) { evs.push_back ({ start + k * 5500, chords[c][k], true, 0.55f + 0.05f * k }); evs.push_back ({ start + 3 * 44100 - 4000, chords[c][k], false, 0 }); }
        for (int k = 0; k < 4; ++k) { evs.push_back ({ start + 44100 + k * 28000, melody[c][k], true, 0.7f }); evs.push_back ({ start + 44100 + k * 28000 + 24000, melody[c][k], false, 0 }); }
        for (auto& ev : evs) { (void) ev; }
        static std::vector<Ev> all; all.insert (all.end(), evs.begin(), evs.end());
        if (bar == 7)
        {
            std::sort (all.begin(), all.end(), [] (const Ev& a, const Ev& b) { return a.at < b.at; });
            size_t idx = 0;
            for (int pos = 0; pos < total; pos += 128)
            {
                while (idx < all.size() && all[idx].at <= pos) { if (all[idx].on) e.noteOn (all[idx].note, all[idx].vel); else e.noteOff (all[idx].note); ++idx; }
                e.render (out.getWritePointer (0) + pos, out.getWritePointer (1) + pos, std::min (128, total - pos));
            }
        }
    }
    juce::File f (path); f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return 1;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), 44100.0, 2, 16, {}, 0));
    if (w == nullptr) return 1;
    os.release();
    w->writeFromAudioSampleBuffer (out, 0, total);
    return 0;
}

int main (int argc, char** argv)
{
    if (argc > 2 && juce::String (argv[1]) == "--wav") return renderDemo (argv[2], argc > 3 ? argv[3] : "");

    {
        const auto tb = juce::Time::getMillisecondCounterHiRes();
        theBank();
        std::printf ("[0] Carga de samples: %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - tb);
    }
    std::printf ("[1] Nivel y estabilidad\n");
    {
        Params p; Engine e; e.setBank (theBank()); e.prepare (48000); e.setParams (p);
        double peak = 0; bool finite = true;
        std::vector<float> L (256), R (256);
        for (int blk = 0; blk < 48000 * 20 / 256; ++blk)
        {
            if (blk % 40 == 0) for (int k = 0; k < 4; ++k) e.noteOn (36 + (blk / 40 * 7 + k * 5) % 60, 1.0f);
            if (blk % 40 == 20) for (int k = 0; k < 4; ++k) e.noteOff (36 + ((blk - 20) / 40 * 7 + k * 5) % 60);
            e.render (L.data(), R.data(), 256);
            for (int i = 0; i < 256; ++i) { finite = finite && std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); peak = std::max (peak, (double) std::max (std::abs (L[(size_t) i]), std::abs (R[(size_t) i]))); }
        }
        std::printf ("  pico %.3f\n", peak);
        CHECK (finite, "valores no finitos");
        CHECK (peak < 1.0, "satura");
        CHECK (peak > 0.05, "demasiado bajo");
    }

    std::printf ("[2] Determinismo y semilla\n");
    {
        Params p;
        auto a = renderNote (p, 64, 0.5), b = renderNote (p, 64, 0.5);
        CHECK (a == b, "no es determinista");
        p.seed = 8;
        auto c = renderNote (p, 64, 0.5);
        double diff = 0; for (size_t i = 0; i < a.size(); ++i) diff += std::abs (a[i] - c[i]);
        std::printf ("  diferencia entre semillas %.2f\n", diff);
        CHECK (diff > 1.0, "la semilla no cambia el sonido");
    }

    std::printf ("[3] VARIA: cuanto se diferencian las teclas\n");
    {
        Params p; p.blend = 0.0f; p.cOn = false;
        p.aVar = 0.0f; const double s0 = spreadAround (p);
        p.aVar = 0.5f; const double s5 = spreadAround (p);
        p.aVar = 1.0f; const double s10 = spreadAround (p);
        std::printf ("  dispersion  varia 0: %.4f   0.5: %.4f   1.0: %.4f\n", s0, s5, s10);
        CHECK (s0 < s5 && s5 < s10, "la dispersion no crece con VARIA");
        CHECK (s10 > 2.0 * s0, "VARIA apenas se nota");
        CHECK (s0 < 0.12, "con VARIA 0 las teclas ya son muy distintas");
    }

    std::printf ("[4] Capas A y B suenan distinto y el BLEND las mezcla\n");
    {
        Params p; p.cOn = false; p.blend = 0.0f; auto a = renderNote (p, 60, 0.5);
        p.blend = 1.0f; auto b = renderNote (p, 60, 0.5);
        p.blend = 0.5f; auto m = renderNote (p, 60, 0.5);
        double dab = 0; for (size_t i = 0; i < a.size(); ++i) dab += std::abs (a[i] - b[i]);
        std::printf ("  A vs B: %.1f   brillo A %.4f  B %.4f  mix %.4f\n", dab, brightness (a), brightness (b), brightness (m));
        CHECK (dab > 5.0, "A y B son iguales");
        CHECK (std::abs (brightness (m) - brightness (a)) > 1e-6 && std::abs (brightness (m) - brightness (b)) > 1e-6, "el blend no mezcla");
    }

    std::printf ("[4b] Capa C: piano real con una tecla distinta cada vez\n");
    {
        std::printf ("  muestras cargadas: %d\n", (int) theBank()->size());
        CHECK (theBank()->size() >= 28, "faltan muestras");
        Params p; p.aOn = false; p.bOn = false; p.cOn = true;
        auto c = renderNote (p, 60, 1.0);
        double e = 0; float pk = 0; bool fin = true;
        for (auto x : c) { e += (double) x * x; pk = std::max (pk, std::abs (x)); fin = fin && std::isfinite (x); }
        std::printf ("  capa C sola: pico %.3f  rms %.4f\n", pk, std::sqrt (e / (double) c.size()));
        CHECK (fin, "capa C no finita");
        CHECK (pk > 0.05f && pk < 1.0f, "capa C sin nivel o saturando");
        // Las grabaciones ya varian solas de tecla a tecla; VARIA debe alejar cada tecla de su sonido "neutro"
        double rel = 0.0; int cnt = 0;
        for (int n = 48; n <= 72; n += 3)
        {
            Params q0 = p, q1 = p; q0.cVar = 0.0f; q1.cVar = 1.0f;
            auto x0 = renderNote (q0, n, 0.5), x1 = renderNote (q1, n, 0.5);
            double d = 0, ref = 0;
            for (size_t i = 0; i < x0.size(); ++i) { d += std::abs (x0[i] - x1[i]); ref += std::abs (x0[i]); }
            rel += d / std::max (1e-9, ref); ++cnt;
        }
        rel /= cnt;
        std::printf ("  cambio medio por tecla con VARIA 0 -> 100: %.2f\n", rel);
        CHECK (rel > 0.5, "VARIA de C apenas se nota");

        Params off; off.aOn = off.bOn = off.cOn = false; off.space = 0.0f;
        auto z = renderNote (off, 60, 0.3);
        float zp = 0; for (auto x : z) zp = std::max (zp, std::abs (x));
        CHECK (zp < 1.0e-6f, "con todo apagado suena algo");
        Params onlyA; onlyA.bOn = false; onlyA.cOn = false; onlyA.blend = 1.0f;   // B apagada: A suena entera
        auto a = renderNote (onlyA, 60, 0.3);
        float ap = 0; for (auto x : a) ap = std::max (ap, std::abs (x));
        CHECK (ap > 0.05f, "con B apagada la A no suena");
    }

    std::printf ("[5] Liberacion de voces\n");
    {
        Params p; Engine e; e.setBank (theBank()); e.prepare (48000); e.setParams (p);
        std::vector<float> L (256), R (256);
        for (int n = 40; n < 52; ++n) e.noteOn (n, 0.7f);
        for (int i = 0; i < 20; ++i) e.render (L.data(), R.data(), 256);
        CHECK (e.activeVoices() == 12, "no hay 12 voces");
        for (int n = 40; n < 52; ++n) e.noteOff (n);
        for (int i = 0; i < 48000 * 3 / 256; ++i) e.render (L.data(), R.data(), 256);
        std::printf ("  voces activas 3 s despues: %d\n", e.activeVoices());
        CHECK (e.activeVoices() == 0, "las voces no se liberan");
        // 20 notas con 16 voces: sin cuelgues
        for (int n = 30; n < 50; ++n) e.noteOn (n, 0.9f);
        CHECK (e.activeVoices() <= Engine::maxVoices, "demasiadas voces");
    }

    std::printf ("[6] CPU\n");
    {
        Params p; p.aVar = 1; p.bVar = 1; p.space = 0.5f;
        Engine e; e.setBank (theBank()); e.prepare (48000); e.setParams (p);
        for (int n = 0; n < 16; ++n) e.noteOn (36 + n * 3, 0.9f);
        std::vector<float> L (512), R (512);
        const int blocks = 48000 * 10 / 512;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < blocks; ++i) e.render (L.data(), R.data(), 512);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("  10 s de audio con 16 voces en %.0f ms  (=> %.1f%% de un nucleo)\n", ms, ms / 100.0);
        CHECK (ms < 2500.0, "demasiada CPU");
    }

    std::printf ("\n%s\n", failures == 0 ? "TODO OK" : "HAY FALLOS");
    return failures == 0 ? 0 : 1;
}
