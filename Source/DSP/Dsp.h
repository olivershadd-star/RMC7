#pragma once

#include <cmath>
#include <cstdint>
#include <juce_core/juce_core.h>

// Briques DSP du MCR7 : oscillateurs analogiques virtuels, filtre,
// enveloppes, LFO. Ecrit pour rester leger (aucune allocation dans l'audio).

namespace mcr7::dsp
{
    constexpr double kTwoPi = juce::MathConstants<double>::twoPi;

    // Conversions de plages Roland (0-1023) vers des unites physiques
    inline float timeFrom1023 (int v)         // 1 ms .. 10 s (exponentiel)
    {
        return 0.001f * std::pow (10000.0f, (float) v / 1023.0f);
    }

    inline float cutoffHzFrom1023 (float v)   // 20 Hz .. 20 kHz
    {
        return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1023.0f, v) / 1023.0f);
    }

    inline float lfoHzFrom1023 (int v)        // 0.05 Hz .. 40 Hz
    {
        return 0.05f * std::pow (800.0f, (float) v / 1023.0f);
    }

    inline float midiToHz (float note)
    {
        return 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f);
    }

    // ------------------------------------------------------------ PolyBLEP
    inline float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt;          return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    // ------------------------------------------------------------ Oscillateur VA
    // Formes : SAW, SQR, TRI, SIN, RAMP, JUNO, TRI2, TRI3, SIN2
    struct VaOsc
    {
        float phase = 0.0f;
        float triState = 0.0f;

        void reset (float p = 0.0f) { phase = p; triState = 0.0f; }

        float process (int wave, float inc, float pw)
        {
            const float t = phase;
            float out = 0.0f;

            auto saw = [&]
            {
                return 2.0f * t - 1.0f - polyBlep (t, inc);
            };
            auto pulse = [&] (float width)
            {
                float v = t < width ? 1.0f : -1.0f;
                v += polyBlep (t, inc);
                float t2 = t - width; if (t2 < 0.0f) t2 += 1.0f;
                v -= polyBlep (t2, inc);
                return v;
            };
            auto tri = [&]
            {
                return 1.0f - 4.0f * std::abs (t - 0.5f);
            };

            switch (wave)
            {
                case 0: out = saw(); break;                                    // SAW
                case 1: out = pulse (pw); break;                               // SQR
                case 2: out = -tri(); break;                                   // TRI
                case 3: out = (float) std::sin (kTwoPi * t); break;            // SIN
                case 4: out = -saw(); break;                                   // RAMP
                case 5: out = 0.6f * saw() + 0.45f * pulse (pw); break;        // JUNO : scie + impulsion
                case 6: out = juce::jlimit (-1.0f, 1.0f, -1.5f * tri()); break; // TRI2 : triangle ecrete
                case 7: { const float x = -tri(); out = x * x * x; break; }    // TRI3 : triangle creuse
                case 8: out = (float) (0.8 * std::sin (kTwoPi * t) + 0.35 * std::sin (2.0 * kTwoPi * t)); break; // SIN2
                default: break;
            }

            phase += inc;
            if (phase >= 1.0f) phase -= 1.0f;
            return out;
        }
    };

    // ------------------------------------------------------------ SuperSAW (7 scies desaccordees)
    struct SuperSaw
    {
        float phases[7] {};

        void reset (juce::Random& rng)
        {
            for (auto& p : phases) p = rng.nextFloat();
        }

        float process (float inc, float detune)
        {
            static const float spread[7] = { 0.0f, -0.11f, 0.11f, -0.063f, 0.063f, -0.019f, 0.019f };
            const float amount = detune * detune * 0.9f;
            float sum = 0.0f;
            for (int i = 0; i < 7; ++i)
            {
                const float dt = inc * (1.0f + spread[i] * amount);
                float& p = phases[i];
                sum += (2.0f * p - 1.0f - polyBlep (p, dt)) * (i == 0 ? 1.0f : 0.75f);
                p += dt;
                if (p >= 1.0f) p -= 1.0f;
            }
            return sum * 0.28f;
        }
    };

    // ------------------------------------------------------------ Filtre SVF (Cytomic / TPT)
    struct Svf
    {
        float ic1 = 0.0f, ic2 = 0.0f;
        float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;

        void reset() { ic1 = ic2 = 0.0f; }

        void set (float hz, float q, float sampleRate)
        {
            hz = juce::jlimit (16.0f, sampleRate * 0.46f, hz);
            g = std::tan (juce::MathConstants<float>::pi * hz / sampleRate);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        // renvoie lp, bp, hp
        inline void process (float x, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    };

    // Filtre de type TVF : OFF, LPF, BPF, HPF, PKG ; -12 ou -24 dB
    struct Tvf
    {
        Svf a, b;

        void reset() { a.reset(); b.reset(); }

        void set (float hz, float q, float sr)
        {
            a.set (hz, q, sr);
            b.set (hz, 0.7071f, sr);
        }

        inline float process (int type, bool steep, float x)
        {
            if (type == 0)
                return x;

            float lp, bp, hp;
            a.process (x, lp, bp, hp);
            float y = 0.0f;
            switch (type)
            {
                case 1: y = lp; break;
                case 2: y = bp; break;
                case 3: y = hp; break;
                case 4: y = x + 2.0f * bp; break;   // PKG : bosse a la frequence de coupure
                default: y = x; break;
            }

            if (steep && type != 4)
            {
                float lp2, bp2, hp2;
                b.process (y, lp2, bp2, hp2);
                y = type == 1 ? lp2 : (type == 2 ? bp2 : hp2);
            }
            return y;
        }
    };

    // ------------------------------------------------------------ Enveloppe ADSR
    struct Adsr
    {
        enum Stage { Idle, Attack, Decay, Sustain, Release };
        Stage stage = Idle;
        float value = 0.0f;
        float attackInc = 0.0f, decayCoef = 0.0f, releaseCoef = 0.0f, sustain = 1.0f;

        void set (float a, float d, float s, float r, float sr)
        {
            attackInc   = 1.0f / juce::jmax (1.0f, a * sr);
            decayCoef   = std::exp (-4.6f / juce::jmax (1.0f, d * sr));   // -40 dB sur la duree
            releaseCoef = std::exp (-4.6f / juce::jmax (1.0f, r * sr));
            sustain     = s;
        }

        void noteOn (bool retrigger)
        {
            if (retrigger) value = 0.0f;
            stage = Attack;
        }

        void noteOff() { if (stage != Idle) stage = Release; }
        void kill()    { stage = Idle; value = 0.0f; }
        bool isActive() const { return stage != Idle; }

        inline float process()
        {
            switch (stage)
            {
                case Attack:
                    value += attackInc;
                    if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                    break;
                case Decay:
                    value = sustain + (value - sustain) * decayCoef;
                    if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; stage = Sustain; }
                    break;
                case Sustain:
                    value = sustain;
                    break;
                case Release:
                    value *= releaseCoef;
                    if (value < 1.0e-4f) { value = 0.0f; stage = Idle; }
                    break;
                case Idle:
                default:
                    break;
            }
            return value;
        }
    };

    // ------------------------------------------------------------ LFO
    // Formes : SIN, TRI, SAW-UP, SAW-DW, SQR, RND (lisse), S&H
    struct Lfo
    {
        float phase = 0.0f;
        float held = 0.0f, from = 0.0f, to = 0.0f;
        juce::Random rng;

        void reset (float p = 0.0f) { phase = p; held = from = to = 0.0f; }

        // avance de "inc" cycles et renvoie une valeur -1..1
        inline float process (int wave, float inc)
        {
            float out = 0.0f;
            const float t = phase;
            switch (wave)
            {
                case 0: out = (float) std::sin (kTwoPi * t); break;
                case 1: out = 1.0f - 4.0f * std::abs (t - 0.5f); out = -out; break;
                case 2: out = 2.0f * t - 1.0f; break;
                case 3: out = 1.0f - 2.0f * t; break;
                case 4: out = t < 0.5f ? 1.0f : -1.0f; break;
                case 5: out = from + (to - from) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t)); break;
                case 6: out = held; break;
                default: break;
            }

            phase += inc;
            if (phase >= 1.0f)
            {
                phase -= std::floor (phase);
                held = rng.nextFloat() * 2.0f - 1.0f;
                from = to;
                to = rng.nextFloat() * 2.0f - 1.0f;
            }
            return out;
        }
    };

    // Lissage simple d'un parametre (evite les craquements)
    struct Smooth
    {
        float current = 0.0f, coef = 0.999f;
        void setTime (float seconds, float sr) { coef = std::exp (-1.0f / juce::jmax (1.0f, seconds * sr)); }
        inline float process (float target) { current = target + (current - target) * coef; return current; }
    };
}
