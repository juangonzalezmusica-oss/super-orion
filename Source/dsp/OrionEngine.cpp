#include "OrionEngine.h"
#include <cmath>
#include <algorithm>

namespace orion
{
    namespace
    {
        constexpr double twoPi = 6.283185307179586;

        // Generador pequeno y determinista: misma tecla + misma semilla = mismo timbre
        struct Rng
        {
            uint32_t s;
            explicit Rng (uint32_t seed) : s (seed * 2654435761u + 0x9E3779B9u) { for (int i = 0; i < 4; ++i) next(); }
            uint32_t next()
            {
                s ^= s << 13; s ^= s >> 17; s ^= s << 5;
                return s;
            }
            float bi() { return (float) (next() >> 8) * (2.0f / 16777216.0f) - 1.0f; }   // -1..1
        };

        uint32_t hashKey (int seed, int note, int layer)
        {
            uint32_t h = (uint32_t) seed * 7919u + (uint32_t) note * 104729u + (uint32_t) layer * 1299709u + 17u;
            h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
            return h;
        }

        inline float sq (float x) { return x * x; }
    }

    float layerCutoff (const LayerParams& lp, int note, float vel)
    {
        Rng r (hashKey (lp.seed, note, lp.layer));
        const float r0 = r.bi();
        const bool isB = lp.layer == 1;
        const float f0 = 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f);
        if (lp.layer == 2)
        {
            float fc = 900.0f * std::pow (2.0f, lp.tone * 4.6f);
            fc *= std::exp (r0 * lp.var * 0.9f);
            fc *= 0.5f + 0.8f * vel;
            fc *= std::pow (f0 / 262.0f, 0.25f);
            return juce::jmin (fc, 19000.0f);
        }
        float fc = (isB ? 650.0f : 420.0f) * std::pow (2.0f, lp.tone * 4.2f);
        fc *= std::exp (r0 * lp.var * 0.8f);
        fc *= 0.55f + 0.9f * vel;
        fc *= std::pow (f0 / 262.0f, 0.35f);
        return fc;
    }

    //==========================================================================
    void Engine::prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& v : voices) v = Voice();
        counter = 0;
        pedal = false;
        releaseCoef = std::exp (-1.0 / (sr * 0.32));
        gA.reset (sr, 0.03); gB.reset (sr, 0.03); gC.reset (sr, 0.03); vol.reset (sr, 0.03);
        setParams (params);
        gA.setCurrentAndTargetValue (gA.getTargetValue());
        gB.setCurrentAndTargetValue (gB.getTargetValue());
        gC.setCurrentAndTargetValue (gC.getTargetValue());
        vol.setCurrentAndTargetValue (vol.getTargetValue());
        reverb.setSampleRate (sr);
        reverb.reset();
        gAbuf.assign (8192, 0.0f); gBbuf.assign (8192, 0.0f); gCbuf.assign (8192, 0.0f); volBuf.assign (8192, 0.0f);
    }

    void Engine::setParams (const Params& p)
    {
        params = p;
        // BLEND reparte entre A y B; si una esta apagada, la otra suena entera
        const float a = p.blend * juce::MathConstants<float>::halfPi;
        float ga = std::cos (a), gb = std::sin (a);
        if (! p.aOn) { ga = 0.0f; gb = p.bOn ? 1.0f : 0.0f; }
        if (! p.bOn) { gb = 0.0f; ga = p.aOn ? 1.0f : 0.0f; }
        gA.setTargetValue (ga);
        gB.setTargetValue (gb);
        gC.setTargetValue (p.cOn ? p.cLevel * 1.4f : 0.0f);
        vol.setTargetValue (juce::Decibels::decibelsToGain (p.volumeDb));

        juce::Reverb::Parameters rp;
        rp.roomSize = 0.78f; rp.damping = 0.55f; rp.width = 1.0f; rp.freezeMode = 0.0f;
        rp.wetLevel = p.space * 0.45f;
        rp.dryLevel = 1.0f - p.space * 0.2f;
        reverb.setParameters (rp);
    }

    //==========================================================================
    void Engine::buildLayer (Layer& L, const LayerParams& lp, int note, float vel)
    {
        Rng r (hashKey (lp.seed, note, lp.layer));
        const bool isB = lp.layer == 1;
        const float v = lp.var;

        r.bi();   // r0 se usa en layerCutoff (mismo flujo)
        const float r1 = r.bi(), r2 = r.bi(), r3 = r.bi(), r4 = r.bi(), r5 = r.bi(), r6 = r.bi(), r7 = r.bi(), r8 = r.bi();
        const float cents = r8 * v * 3.0f;                                   // afinacion "a mano"
        const double f0 = 440.0 * std::pow (2.0, ((double) note - 69.0) / 12.0 + cents / 1200.0);

        const float fc = layerCutoff (lp, note, vel);
        const float slope = isB ? 0.8f : 1.1f;
        const float strike = juce::jlimit (0.09f, 0.3f, (isB ? 1.0f / 5.5f : 1.0f / 8.0f) + r1 * v * 0.035f);
        const float combMix = isB ? 0.7f : 0.55f;
        float inh = (isB ? 0.0012f : 0.00025f) * std::exp (0.045f * ((float) note - 60.0f)) * std::exp (r2 * v * 0.9f);
        inh = juce::jmin (inh, 0.02f);
        const float resC = 2.0f + (r5 * 0.5f + 0.5f) * (isB ? 6.0f : 4.0f);
        const float resG = v * (isB ? 2.4f : 1.2f) * (0.6f + 0.4f * (r6 * 0.5f + 0.5f));

        // Parciales
        constexpr int maxPartials = 36;
        double fk[maxPartials]; float ak[maxPartials];
        int np = 0;
        float maxA = 0.0f;
        for (int k = 1; k <= maxPartials; ++k)
        {
            const double f = (double) k * f0 * std::sqrt (1.0 + (double) inh * k * k);
            if (f > 0.45 * sr) break;
            float a = std::pow ((float) k, -slope) / (1.0f + sq ((float) f / fc));
            a *= (1.0f - combMix) + combMix * std::abs (std::sin (juce::MathConstants<float>::pi * (float) k * strike));
            a *= 1.0f + resG * std::exp (-sq (((float) k - resC) / 1.3f));
            if (isB && (k % 2 == 0)) a *= 1.0f + 0.5f * v;
            a *= 1.0f + r.bi() * v * 0.3f;
            a = std::max (a, 0.0f);
            fk[np] = f; ak[np] = a; maxA = std::max (maxA, a);
            ++np;
        }

        // Duracion
        const float decayK = isB ? 1.5f : 1.0f;
        float T0 = decayK * (1.5f + 11.0f * lp.decay) * std::exp (-0.035f * ((float) note - 48.0f)) * std::exp (r3 * v * 0.5f);
        T0 = juce::jlimit (0.4f, 40.0f, T0);
        const double detuneC = (isB ? 1.4 : 0.7) + std::abs (r4) * v * 2.2;

        // Normalizacion: el nivel no depende del numero de parciales
        float sum = 0.0f;
        for (int i = 0; i < np; ++i)
        {
            if (ak[i] < 0.003f * maxA) ak[i] = 0.0f;
            sum += ak[i] * (i < 6 ? 1.1f : 1.0f);
        }
        const float norm = sum > 0.0f ? 0.5f / sum : 0.0f;
        const float noteGain = 1.0f + ((float) (60 - note)) * 0.004f;
        const float velAmp = std::pow (vel, 1.1f) * noteGain;

        int n = 0;
        for (int i = 0; i < np && n < maxOsc; ++i)
        {
            if (ak[i] <= 0.0f) continue;
            const int k = i + 1;
            const float t60 = std::max (0.12f, T0 / (1.0f + 0.45f * std::pow ((float) (k - 1), 0.8f)));
            const double dk = std::exp (-6.907755 / ((double) t60 * sr));
            const double amp = (double) (ak[i] * norm * velAmp);

            auto add = [&] (double f, double a)
            {
                if (n >= maxOsc) return;
                const double w = twoPi * f / sr;
                L.re[n] = 0.0; L.im[n] = a;
                L.cr[n] = dk * std::cos (w); L.ci[n] = dk * std::sin (w);
                ++n;
            };

            if (k <= 6)
            {
                add (fk[i], amp * 0.62);
                add (fk[i] * std::pow (2.0, detuneC * (1.0 + 0.2 * k) / 1200.0), amp * 0.5);
            }
            else
                add (fk[i], amp);
        }
        L.n = n;

        // Ataque suave y golpecito de fieltro
        const double atkMs = isB ? 12.0 : 3.5;
        L.atk = 0.0;
        L.atkCoef = 1.0 - std::exp (-1.0 / (sr * atkMs * 0.001));
        L.noiseEnv = 1.0;
        L.noiseDecay = std::exp (-1.0 / (sr * (isB ? 0.025 : 0.012)));
        L.noiseAmp = (double) vel * (isB ? 0.03 : 0.05) * (0.5 + 0.5 * (double) velAmp);
        L.noiseCoef = 1.0 - std::exp (-twoPi * (double) juce::jmin (fc * 0.6f, 8000.0f) / sr);
        L.noiseLp = 0.0;

        // Panorama: las notas graves a la izquierda, con algo de azar; B va al reves
        float pan = juce::jlimit (-1.0f, 1.0f, ((float) note - 60.0f) / 48.0f * 0.35f + r7 * v * 0.3f);
        if (isB) pan = juce::jlimit (-1.0f, 1.0f, -pan * 0.6f + r7 * v * 0.2f);
        const float pa = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        L.panL = std::cos (pa); L.panR = std::sin (pa);
    }

    //==========================================================================
    void Engine::buildSample (SampleLayer& S, const LayerParams& lp, int note, float vel)
    {
        S.s = nullptr;
        if (bank == nullptr || bank->empty()) return;

        Rng r (hashKey (lp.seed, note, 2));
        const float v = lp.var;
        r.bi();   // r0 (corte), igual que en layerCutoff
        auto u = [&r] { return r.bi() * 0.5f + 0.5f; };   // 0..1

        // 1. Que grabacion usa la tecla: a veces una vecina estirada (otro color, otro "cuerpo")
        const float pick = u();
        const int rank = pick < v * 0.15f ? 2 : (pick < v * 0.55f ? 1 : 0);
        S.s = bank->nearest (note, rank);
        if (S.s == nullptr) return;

        // 2. Afinacion "a mano" y vaiven lento como de cinta
        const double cents = (double) (r.bi() * v * 6.0f);
        S.inc = std::pow (2.0, ((double) (note - S.s->root) + cents / 100.0) / 12.0) * S.s->sampleRate / sr;
        S.wobDepth = (double) (v * u() * 5.0f) / 1200.0 * 0.6931471805599453;   // en "ln" de ratio
        S.wobInc = twoPi * (0.2 + 1.0 * (double) u()) / sr;
        S.wobPhase = twoPi * (double) u();

        // 3. Arranque: se salta un poquito del golpe y entra mas suave
        S.pos = (double) (u() * v * 0.012f) * S.s->sampleRate;
        S.fade = 0.0;
        S.fadeCoef = 1.0 - std::exp (-1.0 / (sr * 0.001 * (1.5 + (double) (u() * v * 25.0f))));

        // 4. Filtro de fieltro (SVF paso bajo)
        const double fc = juce::jmin ((double) layerCutoff (lp, note, vel), 0.45 * sr);
        const double g = std::tan (juce::MathConstants<double>::pi * fc / sr);
        const double k = 1.2;
        S.a1 = 1.0 / (1.0 + g * (g + k)); S.a2 = g * S.a1; S.a3 = g * S.a2;

        // 5. Campana de "cuerpo": cada tecla resuena en un sitio distinto
        const double pf = 250.0 * std::pow (2.0, 3.3 * (double) u());
        const double pdB = (double) (r.bi() * v * 7.0f);
        const double A = std::pow (10.0, pdB / 40.0), w0 = twoPi * pf / sr, alpha = std::sin (w0) / (2.0 * 1.2);
        const double a0 = 1.0 + alpha / A;
        S.b0 = (1.0 + alpha * A) / a0; S.b1 = (-2.0 * std::cos (w0)) / a0; S.b2 = (1.0 - alpha * A) / a0;
        S.c1 = (-2.0 * std::cos (w0)) / a0; S.c2 = (1.0 - alpha / A) / a0;

        // 6. Duracion (DECAY) y panorama
        const double T = (0.8 + 14.0 * std::pow ((double) lp.decay, 1.5)) * std::exp ((double) (r.bi() * v * 0.5f));
        S.decay = 1.0;
        S.decayCoef = std::exp (-6.907755 / (T * sr));
        const float pan = juce::jlimit (-1.0f, 1.0f, r.bi() * v * 0.45f);
        S.panL = juce::jmin (1.0f, 1.0f - pan); S.panR = juce::jmin (1.0f, 1.0f + pan);
        S.gain = std::pow (vel, 1.3f) * S.s->gain;
    }

    void Engine::noteOn (int note, float velocity)
    {
        // Misma tecla ya sonando: se reutiliza su voz
        Voice* target = nullptr;
        for (auto& v : voices) if (v.active && v.note == note) { target = &v; break; }
        if (target == nullptr) for (auto& v : voices) if (! v.active) { target = &v; break; }
        if (target == nullptr)
        {
            // Robar: primero una que ya se esta apagando, si no la mas antigua
            for (auto& v : voices)
                if (v.releasing && (target == nullptr || v.env < target->env)) target = &v;
            if (target == nullptr)
                for (auto& v : voices) if (target == nullptr || v.order < target->order) target = &v;
        }

        auto& v = *target;
        v.active = true; v.held = true; v.sustained = false; v.releasing = false;
        v.note = note; v.env = 1.0; v.order = ++counter;
        // Las capas apagadas no se calculan (no gastan CPU)
        if (params.aOn) buildLayer (v.layer[0], { params.aTone, params.aDecay, params.aVar, 0, params.seed }, note, velocity);
        else            v.layer[0] = Layer();
        if (params.bOn) buildLayer (v.layer[1], { params.bTone, params.bDecay, params.bVar, 1, params.seed }, note, velocity);
        else            v.layer[1] = Layer();
        v.smp = SampleLayer();
        if (params.cOn) buildSample (v.smp, { params.cTone, params.cDecay, params.cVar, 2, params.seed }, note, velocity);
    }

    void Engine::releaseVoice (Voice& v) { v.releasing = true; v.held = false; v.sustained = false; }

    void Engine::noteOff (int note)
    {
        for (auto& v : voices)
            if (v.active && v.held && v.note == note)
            {
                v.held = false;
                if (pedal) v.sustained = true; else releaseVoice (v);
            }
    }

    void Engine::setPedal (bool down)
    {
        pedal = down;
        if (! down)
            for (auto& v : voices)
                if (v.active && v.sustained) releaseVoice (v);
    }

    void Engine::allNotesOff()
    {
        for (auto& v : voices) if (v.active) releaseVoice (v);
        pedal = false;
    }

    int Engine::activeVoices() const
    {
        int c = 0;
        for (auto& v : voices) c += v.active ? 1 : 0;
        return c;
    }

    double Engine::energyOf (const Layer& l)
    {
        double e = 0.0;
        for (int k = 0; k < l.n; ++k) e += l.re[k] * l.re[k] + l.im[k] * l.im[k];
        return e;
    }

    //==========================================================================
    void Engine::renderVoice (Voice& v, float* outL, float* outR, int n)
    {
        auto& A = v.layer[0];
        auto& B = v.layer[1];
        const float* ga = gAbuf.data();
        const float* gb = gBbuf.data();
        const float* gc = gCbuf.data();
        uint32_t ns = noiseState;
        auto& S = v.smp;
        const int sLen = S.s != nullptr ? S.s->data.getNumSamples() - 3 : 0;
        const float* sd0 = S.s != nullptr ? S.s->data.getReadPointer (0) : nullptr;
        const float* sd1 = S.s != nullptr ? S.s->data.getReadPointer (1) : nullptr;

        for (int i = 0; i < n; ++i)
        {
            double sa = 0.0, sb = 0.0;
            for (int k = 0; k < A.n; ++k)
            {
                const double re = A.re[k], im = A.im[k];
                sa += re;
                A.re[k] = re * A.cr[k] - im * A.ci[k];
                A.im[k] = re * A.ci[k] + im * A.cr[k];
            }
            for (int k = 0; k < B.n; ++k)
            {
                const double re = B.re[k], im = B.im[k];
                sb += re;
                B.re[k] = re * B.cr[k] - im * B.ci[k];
                B.im[k] = re * B.ci[k] + im * B.cr[k];
            }

            ns ^= ns << 13; ns ^= ns >> 17; ns ^= ns << 5;
            const double white = (double) (int32_t) ns * (1.0 / 2147483648.0);
            A.noiseLp += A.noiseCoef * (white * A.noiseAmp * A.noiseEnv - A.noiseLp);
            B.noiseLp += B.noiseCoef * (white * B.noiseAmp * B.noiseEnv - B.noiseLp);
            A.noiseEnv *= A.noiseDecay; B.noiseEnv *= B.noiseDecay;

            A.atk += (1.0 - A.atk) * A.atkCoef;
            B.atk += (1.0 - B.atk) * B.atkCoef;

            const double a = (sa * A.atk + A.noiseLp) * (double) ga[i];
            const double b = (sb * B.atk + B.noiseLp) * (double) gb[i];
            double cl = 0.0, cr = 0.0;
            if (S.s != nullptr)
            {
                const int ip = (int) S.pos;
                if (ip >= sLen) S.s = nullptr;
                else
                {
                    // Hermite de 4 puntos
                    const double t = S.pos - (double) ip;
                    auto herm = [t] (const float* d, int k)
                    {
                        const double xm = d[k > 0 ? k - 1 : 0], x0 = d[k], x1 = d[k + 1], x2 = d[k + 2];
                        const double c1 = 0.5 * (x1 - xm), c2 = xm - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm) + 1.5 * (x0 - x1);
                        return ((c3 * t + c2) * t + c1) * t + x0;
                    };
                    double in[2] = { herm (sd0, ip), herm (sd1, ip) };
                    S.wobPhase += S.wobInc;
                    S.pos += S.inc * (1.0 + S.wobDepth * std::sin (S.wobPhase));

                    for (int ch = 0; ch < 2; ++ch)
                    {
                        // campana (TDF2)
                        const double x = in[ch];
                        const double y = S.b0 * x + S.z1[ch];
                        S.z1[ch] = S.b1 * x - S.c1 * y + S.z2[ch];
                        S.z2[ch] = S.b2 * x - S.c2 * y;
                        // paso bajo (SVF)
                        const double v3 = y - S.ic2[ch];
                        const double v1 = S.a1 * S.ic1[ch] + S.a2 * v3;
                        const double v2 = S.ic2[ch] + S.a2 * S.ic1[ch] + S.a3 * v3;
                        S.ic1[ch] = 2.0 * v1 - S.ic1[ch];
                        S.ic2[ch] = 2.0 * v2 - S.ic2[ch];
                        in[ch] = v2;
                    }
                    S.fade += (1.0 - S.fade) * S.fadeCoef;
                    S.decay *= S.decayCoef;
                    const double gsm = (double) S.gain * S.fade * S.decay * (double) gc[i];
                    cl = in[0] * gsm * S.panL;
                    cr = in[1] * gsm * S.panR;
                }
            }

            const double e = v.env;
            outL[i] += (float) (e * (a * A.panL + b * B.panL + cl));
            outR[i] += (float) (e * (a * A.panR + b * B.panR + cr));

            if (v.releasing) v.env *= releaseCoef;
        }
        noiseState = ns;

        // Voz agotada: se libera
        const bool sampleDone = S.s == nullptr || S.decay < 1.0e-4;
        if (v.env < 1.0e-4 || ((energyOf (A) + energyOf (B)) < 1.0e-12 && sampleDone))
            v.active = false;
    }

    void Engine::render (float* L, float* R, int n)
    {
        // Ganancias suavizadas (por muestra) compartidas por todas las voces
        int done = 0;
        while (done < n)
        {
            const int c = std::min (n - done, (int) gAbuf.size());
            for (int i = 0; i < c; ++i)
            {
                gAbuf[(size_t) i] = gA.getNextValue();
                gBbuf[(size_t) i] = gB.getNextValue();
                gCbuf[(size_t) i] = gC.getNextValue();
                volBuf[(size_t) i] = vol.getNextValue();
            }
            std::fill (L + done, L + done + c, 0.0f);
            std::fill (R + done, R + done + c, 0.0f);
            for (auto& v : voices)
                if (v.active) renderVoice (v, L + done, R + done, c);

            if (params.space > 0.001f)
                reverb.processStereo (L + done, R + done, c);

            for (int i = 0; i < c; ++i)
            {
                const float g = volBuf[(size_t) i];
                L[done + i] = std::tanh (L[done + i] * g * 1.4f) * 0.7f;
                R[done + i] = std::tanh (R[done + i] * g * 1.4f) * 0.7f;
            }
            done += c;
        }
    }
}
