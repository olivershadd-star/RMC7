// Sons de batterie de synthese du MCR7 (aucun sample).
// Les 808 / 909 / 606 / CR-78 suivent le principe de leurs circuits :
//  - kick 808 : resonateur qui sonne puis s'eteint, legere chute de hauteur, petit clic
//  - kick 909 : oscillateur sature avec forte chute de hauteur et clic de bruit
//  - hats et cymbales 808 : 6 oscillateurs carres inharmoniques, filtres passe-bande puis passe-haut
//  - clap : plusieurs salves de bruit filtre puis une queue
// Tous les sons passent par un passe-haut (pas de grave qui fait tout trembler) et sont
// normalises a -1 dB ; le niveau de chaque role est regle dans les kits.

#include "Project.h"
#include "DSP/Dsp.h"

namespace mcr7
{
    namespace
    {
        enum Id : int
        {
            BASS808, BASSFM, BASSDIST, BASSSUB, BASSREESE,
            K808, K808S, K909, K909H, K606, KCR78, KTECHNO, KBERLIN, KDUB, KMIN, KEBM, KINDUS, KDIST, KNOISE, KLOFI, KHARD,
            S808, S909, S606, SCR78, STECHNO, SEBM, SINDUS, SNOISE, SLOFI, SRUST,
            C808, C909, CTECHNO, CINDUS, CLOFI,
            RIM808, RIM909, CLAVES,
            CH808, OH808, CH909, OH909, CH606, OH606, CHMETAL, OHMETAL, CHNOISE, OHNOISE, CHLOFI, OHLOFI,
            CY808, CRASH909, RIDE909, CYMETAL, RIDEDARK,
            TOM808, TOM909, TOMMETAL, TOMINDUS, TOMSYN,
            CONGA808, BONGO, PERCMETAL, PIPE,
            MARACAS, SHAKER, TAMB, COWBELL808, BELLMETAL, ANVIL,
            ZAP, GLITCH1, GLITCH2, NOISEHIT, IMPACT, SCRAPE, STATIC,
            COUNT
        };

        const char* const names[COUNT] = {
            "808 BASS", "FM BASS", "DIST BASS", "SUB BASS", "REESE BASS",
            "808 KICK", "808 KICK SHORT", "909 KICK", "909 KICK HARD", "606 KICK", "CR78 KICK", "TECHNO KICK", "BERLIN KICK",
            "DUB KICK", "MINIMAL KICK", "EBM KICK", "INDUS KICK", "DIST KICK", "NOISE KICK", "LOFI KICK", "HARD KICK",
            "808 SNARE", "909 SNARE", "606 SNARE", "CR78 SNARE", "TECHNO SNARE", "EBM SNARE", "INDUS SNARE", "NOISE SNARE",
            "LOFI SNARE", "RUST SNARE",
            "808 CLAP", "909 CLAP", "TECHNO CLAP", "INDUS CLAP", "LOFI CLAP",
            "808 RIM", "909 RIM", "CLAVES",
            "808 CL HAT", "808 OP HAT", "909 CL HAT", "909 OP HAT", "606 CL HAT", "606 OP HAT", "METAL CL HAT", "METAL OP HAT",
            "NOISE CL HAT", "NOISE OP HAT", "LOFI CL HAT", "LOFI OP HAT",
            "808 CYMBAL", "909 CRASH", "909 RIDE", "METAL CYMBAL", "DARK RIDE",
            "808 TOM", "909 TOM", "METAL TOM", "INDUS TOM", "SYNTH TOM",
            "808 CONGA", "BONGO", "METAL PERC", "PIPE",
            "MARACAS", "SHAKER", "TAMBOURINE", "808 COWBELL", "METAL BELL", "ANVIL",
            "ZAP", "GLITCH 1", "GLITCH 2", "NOISE HIT", "IMPACT", "SCRAPE", "STATIC"
        };

        constexpr double twoPi = juce::MathConstants<double>::twoPi;
        constexpr double noteC2 = 65.406;   // basses du pad 1 accordees en C

        // duree de chaque son (secondes)
        double lengthOf (int id)
        {
            switch (id)
            {
                case BASS808: return 1.6;   case BASSFM: return 1.0;  case BASSDIST: return 0.9; case BASSSUB: return 1.8; case BASSREESE: return 1.2;
                case K808: return 1.6;      case K808S: return 0.6;   case K909: return 0.8;     case K909H: return 0.7;   case K606: return 0.45;
                case KCR78: return 0.5;     case KTECHNO: return 0.9; case KBERLIN: return 1.2;  case KDUB: return 1.6;    case KMIN: return 0.4;
                case KEBM: return 0.6;      case KINDUS: return 1.0;  case KDIST: return 0.9;    case KNOISE: return 0.8;  case KLOFI: return 0.8;
                case KHARD: return 0.9;
                case CY808: case CRASH909: case CYMETAL: return 2.6;
                case RIDE909: case RIDEDARK: return 2.2;
                case OH808: case OH909: case OH606: case OHMETAL: case OHNOISE: case OHLOFI: return 1.0;
                case CH808: case CH909: case CH606: case CHMETAL: case CHNOISE: case CHLOFI: return 0.25;
                case RIM808: case RIM909: case CLAVES: case MARACAS: return 0.2;
                case BELLMETAL: case ANVIL: case PIPE: return 1.4;
                case IMPACT: return 1.8;
                case SCRAPE: return 0.9;
                default: return 0.8;
            }
        }

        struct OnePole
        {
            float z = 0.0f, a = 0.0f;
            void set (float hz, float sr) { a = std::exp (-juce::MathConstants<float>::twoPi * hz / sr); }
            float lp (float x) { z = x + a * (z - x); return z; }
            float hp (float x) { return x - lp (x); }
        };

        // 6 oscillateurs carres inharmoniques (le "metal" des 808 / 606)
        struct Metal
        {
            double ph[6] {};
            double f[6] { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
            float next (double sr, double mul = 1.0)
            {
                float s = 0.0f;
                for (int k = 0; k < 6; ++k)
                {
                    ph[k] += f[k] * mul / sr;
                    ph[k] -= std::floor (ph[k]);
                    s += ph[k] < 0.5 ? 1.0f : -1.0f;
                }
                return s / 6.0f;
            }
        };

        // resonateurs (partiels qui s'eteignent)
        double modal (double t, double f0, std::initializer_list<double> ratios, double decay, double bright)
        {
            double v = 0.0;
            int k = 0;
            for (double r : ratios)
            {
                v += std::pow (bright, (double) k) * std::sin (twoPi * f0 * r * t) * std::exp (-t / (decay / (1.0 + k * 0.6)));
                ++k;
            }
            return v;
        }

        inline float sat (float x, float g) { return std::tanh (x * g) / std::tanh (g); }
        inline float crush (float x, int bits) { const float q = (float) (1 << (bits - 1)); return std::round (x * q) / q; }
    }

    const int kNumSynthDrums = COUNT;

    const char* synthDrumName (int i) { return juce::isPositiveAndBelow (i, (int) COUNT) ? names[i] : ""; }

    std::unique_ptr<SampleData> makeSynthDrum (int id, double sr)
    {
        if (! juce::isPositiveAndBelow (id, (int) COUNT))
            return nullptr;

        const int n = (int) (lengthOf (id) * sr);
        auto s = std::make_unique<SampleData>();
        s->buffer.setSize (1, n);
        s->sampleRate = sr;
        s->name = names[id];
        s->path = "synth:" + juce::String (id);
        auto* d = s->buffer.getWritePointer (0);

        const float fsr = (float) sr;
        juce::Random rng (4242 + id);
        auto noise = [&] { return rng.nextFloat() * 2.0f - 1.0f; };
        double ph = 0.0, ph2 = 0.0;
        dsp::Svf f1, f2, f3;
        OnePole o1, o2, o3;
        Metal metal;
        float held = 0.0f, hold = 0.0f;
        int holdCount = 0;

        // bloc commun des kicks : sinus qui chute + clic
        auto kick = [&] (double t, double fBase, double fJump, double rate, double tau, double click, float drive)
        {
            const double f = fBase + fJump * std::exp (-t * rate);
            ph += f / sr;
            float v = (float) (std::sin (twoPi * ph) * std::exp (-t / tau));
            v += (float) (click * std::exp (-t * 900.0)) * (0.6f + 0.4f * noise());
            return drive > 0.0f ? sat (v, drive) : v;
        };

        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / sr;
            float v = 0.0f;

            switch (id)
            {
                // ------------------------------------------------------------ basses (pad 1)
                case BASS808:
                {
                    const double f = noteC2 * (1.0 + 0.18 * std::exp (-t * 30.0));
                    ph += f / sr;
                    v = sat ((float) (std::sin (twoPi * ph) * std::exp (-t / 0.55)), 1.6f);
                    break;
                }
                case BASSFM:
                {
                    ph += noteC2 / sr;
                    const double idx = 3.0 * std::exp (-t * 7.0) + 0.6;
                    v = (float) (std::sin (twoPi * ph + idx * std::sin (twoPi * ph)) * std::exp (-t / 0.35));
                    break;
                }
                case BASSDIST:
                {
                    ph += noteC2 / sr;
                    const float saw = (float) (2.0 * (ph - std::floor (ph)) - 1.0);
                    f1.set (300.0f + 2200.0f * (float) std::exp (-t * 10.0), 1.4f, fsr);
                    float lp, bp, hp;
                    f1.process (saw, lp, bp, hp);
                    v = sat (lp * (float) std::exp (-t / 0.32), 3.0f);
                    break;
                }
                case BASSSUB:
                {
                    ph += noteC2 / sr;
                    v = (float) (std::sin (twoPi * ph) * std::min (1.0, t / 0.003) * std::exp (-t / 0.7));
                    break;
                }
                case BASSREESE:
                {
                    ph += (noteC2 - 0.6) / sr; ph2 += (noteC2 + 0.6) / sr;
                    const float saw = (float) ((ph - std::floor (ph)) + (ph2 - std::floor (ph2)) - 1.0);
                    f1.set (650.0f, 0.9f, fsr);
                    float lp, bp, hp;
                    f1.process (saw, lp, bp, hp);
                    v = sat (lp * (float) std::exp (-t / 0.45), 1.6f);
                    break;
                }

                // ------------------------------------------------------------ kicks (pad 9)
                case K808:   v = kick (t, 50.0, 14.0, 40.0, 0.42, 0.25, 1.3f); break;
                case K808S:  v = kick (t, 54.0, 16.0, 45.0, 0.16, 0.30, 1.3f); break;
                case K909:
                {
                    const double f = 50.0 + 180.0 * std::exp (-t * 35.0) + 25.0 * std::exp (-t * 8.0);
                    ph += f / sr;
                    float x = sat ((float) std::sin (twoPi * ph), 1.8f) * (float) std::exp (-t / 0.2);
                    o1.set (3500.0f, fsr);
                    x += o1.lp (noise()) * (float) std::exp (-t * 250.0) * 0.9f;
                    v = sat (x, 1.5f);
                    break;
                }
                case K909H:
                {
                    const double f = 52.0 + 230.0 * std::exp (-t * 40.0) + 30.0 * std::exp (-t * 9.0);
                    ph += f / sr;
                    float x = sat ((float) std::sin (twoPi * ph), 2.5f) * (float) std::exp (-t / 0.18);
                    o1.set (5000.0f, fsr);
                    x += o1.lp (noise()) * (float) std::exp (-t * 200.0) * 1.2f;
                    v = sat (x, 2.4f);
                    break;
                }
                case K606:   v = kick (t, 64.0, 60.0, 50.0, 0.10, 0.25, 1.2f); break;
                case KCR78:
                {
                    v = kick (t, 58.0, 25.0, 40.0, 0.13, 0.05, 0.0f);
                    o2.set (1800.0f, fsr);
                    v = o2.lp (v);
                    break;
                }
                case KTECHNO:
                {
                    v = kick (t, 48.0, 150.0, 28.0, 0.28, 0.0, 2.5f);
                    o1.set (3000.0f, fsr);
                    v += o1.hp (noise()) * (float) std::exp (-t * 700.0) * 0.5f;
                    break;
                }
                case KBERLIN:
                {
                    v = kick (t, 46.0, 120.0, 22.0, 0.4, 0.0, 1.8f);
                    o2.set (1500.0f, fsr);
                    v = o2.lp (v) * 1.1f;
                    break;
                }
                case KDUB:
                {
                    v = kick (t, 46.0, 60.0, 18.0, 0.55, 0.0, 0.0f);
                    o2.set (900.0f, fsr);
                    v = o2.lp (v);
                    break;
                }
                case KMIN:   v = kick (t, 56.0, 200.0, 60.0, 0.10, 0.6, 1.4f); break;
                case KEBM:   v = kick (t, 55.0, 250.0, 45.0, 0.18, 0.3, 3.0f); break;
                case KINDUS:
                {
                    float x = kick (t, 46.0, 200.0, 30.0, 0.32, 0.0, 0.0f);
                    o1.set (1000.0f, fsr);
                    x += o1.lp (noise()) * (float) std::exp (-t * 35.0) * 0.8f;
                    x += (float) modal (t, 180.0, { 1.0, 1.59, 2.14, 2.92 }, 0.25, 0.7) * 0.15f;
                    v = sat (x, 6.0f);
                    break;
                }
                case KDIST:
                {
                    const float x = kick (t, 50.0, 150.0, 30.0, 0.28, 0.2, 0.0f);
                    v = juce::jlimit (-1.0f, 1.0f, x * 4.0f);
                    break;
                }
                case KNOISE:
                {
                    float x = kick (t, 50.0, 160.0, 30.0, 0.26, 0.0, 2.0f);
                    x += noise() * (float) std::exp (-t * 12.0) * 0.25f;
                    v = crush (x, 5);
                    break;
                }
                case KLOFI:
                {
                    if (holdCount-- <= 0)
                    {
                        const double f = 50.0 + 160.0 * std::exp (-t * 33.0);
                        ph += 3.0 * f / sr;
                        hold = crush (sat ((float) std::sin (twoPi * ph), 1.6f) * (float) std::exp (-t / 0.22), 8);
                        holdCount = 2;
                    }
                    o2.set (2500.0f, fsr);
                    v = o2.lp (hold);
                    break;
                }
                case KHARD:
                {
                    const float x = kick (t, 50.0, 300.0, 40.0, 0.32, 0.4, 0.0f);
                    v = (float) std::sin (juce::jlimit (-3.0f, 3.0f, x * 2.2f)) ;   // repli
                    break;
                }

                // ------------------------------------------------------------ snares (pad 10)
                case S808:
                {
                    ph += 185.0 / sr; ph2 += 330.0 / sr;
                    const float tone = (float) (0.55 * std::sin (twoPi * ph) * std::exp (-t / 0.07) + 0.35 * std::sin (twoPi * ph2) * std::exp (-t / 0.05));
                    f1.set (1800.0f, 0.7f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = tone + hp * (float) std::exp (-t / 0.11) * 0.7f;
                    break;
                }
                case S909:
                {
                    const double bend = 1.0 + 0.3 * std::exp (-t * 40.0);
                    ph += 190.0 * bend / sr; ph2 += 340.0 * bend / sr;
                    const float tone = (float) ((0.5 * std::sin (twoPi * ph) + 0.3 * std::sin (twoPi * ph2)) * std::exp (-t / 0.06));
                    f1.set (4500.0f, 0.6f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = sat (tone + (bp * 1.4f + hp * 0.5f) * (float) std::exp (-t / 0.17), 1.3f);
                    break;
                }
                case S606:
                {
                    ph += 220.0 / sr;
                    o1.set (2000.0f, fsr);
                    v = (float) (0.5 * std::sin (twoPi * ph) * std::exp (-t / 0.04)) + o1.hp (noise()) * (float) std::exp (-t / 0.09) * 0.8f;
                    break;
                }
                case SCR78:
                {
                    ph += 230.0 / sr;
                    f1.set (4000.0f, 1.2f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = (float) (0.45 * std::sin (twoPi * ph) * std::exp (-t / 0.05)) + bp * (float) std::exp (-t / 0.08) * 1.2f;
                    break;
                }
                case STECHNO:
                {
                    ph += 200.0 * (1.0 + 0.2 * std::exp (-t * 50.0)) / sr;
                    f1.set (2500.0f, 1.0f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = sat ((float) (0.5 * std::sin (twoPi * ph) * std::exp (-t / 0.05)) + bp * (float) std::exp (-t / 0.15) * 1.6f, 1.8f);
                    break;
                }
                case SEBM:
                {
                    ph += 180.0 / sr;
                    f1.set (1800.0f, 0.9f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    const float gate = t < 0.12 ? 1.0f : (float) std::exp (-(t - 0.12) * 80.0);   // queue coupee net
                    v = sat ((float) (0.4 * std::sin (twoPi * ph) * std::exp (-t / 0.04)) + bp * 1.4f * gate, 2.0f);
                    break;
                }
                case SINDUS:
                {
                    ph += 170.0 / sr;
                    o1.set (900.0f, fsr);
                    const float metalRing = (float) modal (t, 520.0, { 1.0, 1.59, 2.14, 2.3, 2.92 }, 0.12, 0.8);
                    v = sat ((float) (0.4 * std::sin (twoPi * ph) * std::exp (-t / 0.05)) + o1.hp (noise()) * (float) std::exp (-t / 0.14)
                             + metalRing * 0.25f, 4.0f);
                    break;
                }
                case SNOISE:
                    v = crush (noise() * (float) std::exp (-t / 0.12), 4);
                    break;
                case SLOFI:
                {
                    if (holdCount-- <= 0)
                    {
                        ph += 3.0 * 190.0 / sr;
                        hold = crush ((float) (0.5 * std::sin (twoPi * ph) * std::exp (-t / 0.06)) + noise() * (float) std::exp (-t / 0.15) * 0.7f, 7);
                        holdCount = 2;
                    }
                    o2.set (3000.0f, fsr);
                    v = o2.lp (hold);
                    break;
                }
                case SRUST:
                {
                    ph += 160.0 / sr;
                    o1.set (1200.0f, fsr);
                    const float crack = rng.nextFloat() < 0.012f ? noise() * 2.5f : 0.0f;
                    v = sat ((float) (0.45 * std::sin (twoPi * ph) * std::exp (-t / 0.06))
                             + (o1.hp (noise()) * 0.8f + crack) * (float) std::exp (-t / 0.13)
                             + (float) modal (t, 610.0, { 1.0, 1.41, 1.73, 2.23 }, 0.08, 0.7) * 0.2f, 1.6f);
                    break;
                }

                // ------------------------------------------------------------ claps (pad 2)
                case C808: case C909: case CTECHNO: case CINDUS: case CLOFI:
                {
                    const float fc = id == C808 ? 1100.0f : id == C909 ? 1300.0f : id == CTECHNO ? 1500.0f : id == CINDUS ? 900.0f : 1200.0f;
                    const double tail = id == C808 ? 0.12 : id == C909 ? 0.2 : id == CTECHNO ? 0.32 : 0.18;
                    f1.set (fc, id == CINDUS ? 3.0f : 1.6f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    // 4 salves rapprochees puis la queue
                    const double starts[4] = { 0.0, 0.010, 0.020, 0.031 };
                    double env = 0.0;
                    for (double st : starts) if (t >= st) env = std::max (env, std::exp (-(t - st) / 0.006));
                    if (t >= 0.035) env = std::max (env, 0.6 * std::exp (-(t - 0.035) / tail));
                    v = bp * (float) env * 2.2f;
                    if (id == CTECHNO) v = sat (v, 1.6f);
                    if (id == CINDUS)  v = sat (v + (float) modal (t, 700.0, { 1.0, 2.76, 5.4 }, 0.1, 0.6) * 0.2f, 3.0f);
                    if (id == CLOFI)   { o2.set (3500.0f, fsr); v = crush (o2.lp (v), 6); }
                    break;
                }

                // ------------------------------------------------------------ rims, claves
                case RIM808:
                {
                    o1.set (300.0f, fsr);
                    v = o1.hp ((float) (0.6 * std::sin (twoPi * 1700.0 * t) * std::exp (-t / 0.008) + 0.5 * std::sin (twoPi * 500.0 * t) * std::exp (-t / 0.01)));
                    break;
                }
                case RIM909:
                {
                    f1.set (2000.0f, 2.0f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = bp * (float) std::exp (-t / 0.006) * 1.5f + (float) (0.5 * std::sin (twoPi * 1100.0 * t) * std::exp (-t / 0.012));
                    break;
                }
                case CLAVES:
                    v = (float) (std::sin (twoPi * 2500.0 * t) * std::exp (-t / 0.03));
                    break;

                // ------------------------------------------------------------ hats (pads 3 et 4)
                case CH808: case OH808: case CH606: case OH606: case CH909: case OH909: case CHMETAL: case OHMETAL: case CHLOFI: case OHLOFI:
                {
                    const bool open = id == OH808 || id == OH606 || id == OH909 || id == OHMETAL || id == OHLOFI;
                    if (id == CHMETAL || id == OHMETAL)
                    {
                        const double mf[6] = { 317.0, 452.0, 691.0, 873.0, 1047.0, 1391.0 };
                        for (int k = 0; k < 6; ++k) metal.f[k] = mf[k];
                    }
                    const double mul = (id == CH606 || id == OH606) ? 1.2 : (id == CH909 || id == OH909) ? 1.4 : 1.0;
                    float x = metal.next (sr, mul);
                    if (id == CH909 || id == OH909) x = x * 0.6f + noise() * 0.5f;
                    f1.set ((id == CH606 || id == OH606) ? 9000.0f : 7500.0f, 1.0f, fsr);
                    float lp, bp, hp;
                    f1.process (x, lp, bp, hp);
                    f2.set (7000.0f, 0.7f, fsr);
                    f2.process (bp, lp, bp, hp);
                    double tau = open ? 0.22 : 0.025;
                    if (id == OH606) tau = 0.18;
                    if (id == OHMETAL) tau = 0.3;
                    v = hp * (float) std::exp (-t / tau) * 3.0f;
                    if (id == CH909 || id == OH909) v = crush (v, 7);
                    if (id == CHMETAL || id == OHMETAL) v = sat (v, 1.8f);
                    if (id == CHLOFI || id == OHLOFI) { o2.set (6000.0f, fsr); v = crush (o2.lp (v), 6); }
                    break;
                }
                case CHNOISE: case OHNOISE:
                {
                    o1.set (9000.0f, fsr);
                    v = o1.hp (noise()) * (float) std::exp (-t / (id == OHNOISE ? 0.2 : 0.02)) * 1.5f;
                    break;
                }

                // ------------------------------------------------------------ cymbales (pads 5 et 6)
                case CY808:
                {
                    float x = metal.next (sr);
                    f1.set (5000.0f, 0.8f, fsr);
                    float lp, bp, hp;
                    f1.process (x, lp, bp, hp);
                    o1.set (4000.0f, fsr);
                    v = o1.hp (bp) * (float) (0.5 * std::exp (-t / 0.05) + 0.5 * std::exp (-t / 0.9)) * 3.0f;
                    break;
                }
                case CRASH909:
                {
                    const float x = metal.next (sr, 1.7) * 0.5f + noise() * 0.6f;
                    o1.set (5000.0f, fsr);
                    v = crush (o1.hp (x) * (float) std::exp (-t / 0.9) * 1.8f, 7);
                    break;
                }
                case RIDE909:
                {
                    const float x = metal.next (sr, 2.1);
                    o1.set (6000.0f, fsr);
                    v = o1.hp (x) * (float) std::exp (-t / 0.8) * 2.0f + (float) (0.15 * std::sin (twoPi * 450.0 * t) * std::exp (-t / 0.4));
                    break;
                }
                case CYMETAL:
                {
                    o1.set (2000.0f, fsr);
                    v = (float) modal (t, 330.0, { 1.0, 1.52, 2.0, 2.61, 3.15, 3.97, 4.7 }, 1.2, 0.9) * 0.3f
                      + o1.hp (noise()) * (float) std::exp (-t / 0.6) * 0.4f;
                    break;
                }
                case RIDEDARK:
                {
                    const float x = metal.next (sr, 1.3);
                    o1.set (4000.0f, fsr); o2.set (9000.0f, fsr);
                    v = o2.lp (o1.hp (x)) * (float) std::exp (-t / 1.0) * 2.2f;
                    break;
                }

                // ------------------------------------------------------------ toms (pads 11-13 ; le kit les accorde)
                case TOM808:
                {
                    ph += 130.0 * (1.0 + 0.1 * std::exp (-t * 20.0)) / sr;
                    o1.set (800.0f, fsr);
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.25)) + o1.lp (noise()) * (float) std::exp (-t / 0.02) * 0.3f;
                    break;
                }
                case TOM909: case TOMINDUS:
                {
                    ph += 130.0 * (1.0 + 0.5 * std::exp (-t * 25.0)) / sr;
                    o1.set (2000.0f, fsr);
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.22)) + o1.lp (noise()) * (float) std::exp (-t * 150.0) * 0.6f;
                    if (id == TOMINDUS) v = sat (v, 4.0f);
                    break;
                }
                case TOMMETAL:
                    v = (float) modal (t, 160.0, { 1.0, 2.76, 5.4 }, 0.25, 0.6) * 0.7f;
                    break;
                case TOMSYN:
                {
                    ph += (100.0 + 200.0 * std::exp (-t * 15.0)) / sr;
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.25));
                    break;
                }

                // ------------------------------------------------------------ congas et percussions (pads 14-16)
                case CONGA808:
                    ph += 330.0 * (1.0 + 0.05 * std::exp (-t * 80.0)) / sr;
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.12));
                    break;
                case BONGO:
                    ph += 420.0 / sr;
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.07)) + noise() * (float) std::exp (-t * 600.0) * 0.4f;
                    break;
                case PERCMETAL:
                    v = (float) modal (t, 600.0, { 1.0, 1.41, 1.73, 2.23, 2.65 }, 0.15, 0.7) * 0.6f;
                    break;
                case PIPE:
                    v = (float) modal (t, 300.0, { 1.0, 2.76, 5.4, 8.93 }, 0.3, 0.6) * 0.7f;
                    break;

                // ------------------------------------------------------------ petites percussions (pads 7 et 8)
                case MARACAS:
                {
                    o1.set (6000.0f, fsr);
                    v = o1.hp (noise()) * (float) (std::min (1.0, t / 0.005) * std::exp (-t / 0.03)) * 1.5f;
                    break;
                }
                case SHAKER:
                {
                    f1.set (7000.0f, 1.0f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = bp * (float) (std::min (1.0, t / 0.015) * std::exp (-std::max (0.0, t - 0.015) / 0.06)) * 2.0f;
                    break;
                }
                case TAMB:
                {
                    const float x = metal.next (sr, 4.0) * 0.6f + noise() * 0.5f;
                    o1.set (7000.0f, fsr);
                    double env = 0.0;
                    for (double st : { 0.0, 0.025, 0.05 }) if (t >= st) env = std::max (env, std::exp (-(t - st) / 0.05) * (st == 0.0 ? 1.0 : 0.6));
                    v = o1.hp (x) * (float) env * 1.8f;
                    break;
                }
                case COWBELL808:
                {
                    ph += 540.0 / sr; ph2 += 800.0 / sr;
                    const float x = ((ph - std::floor (ph)) < 0.5 ? 0.5f : -0.5f) + ((ph2 - std::floor (ph2)) < 0.5 ? 0.5f : -0.5f);
                    f1.set (900.0f, 2.0f, fsr);
                    float lp, bp, hp;
                    f1.process (x, lp, bp, hp);
                    v = bp * (float) (0.6 * std::exp (-t / 0.015) + 0.4 * std::exp (-t / 0.12)) * 2.0f;
                    break;
                }
                case BELLMETAL:
                    v = (float) modal (t, 700.0, { 1.0, 2.0, 2.4, 3.0, 4.5, 5.33 }, 0.5, 0.75) * 0.5f;
                    break;
                case ANVIL:
                    v = (float) modal (t, 420.0, { 1.0, 2.83, 3.71, 5.17, 6.62, 7.95 }, 0.5, 0.75) * 0.5f + noise() * (float) std::exp (-t * 600.0) * 0.5f;
                    break;

                // ------------------------------------------------------------ effets (dans les kits sombres)
                case ZAP:
                    ph += (100.0 + 2000.0 * std::exp (-t * 30.0)) / sr;
                    v = (float) (std::sin (twoPi * ph) * std::exp (-t / 0.1));
                    break;
                case GLITCH1:
                {
                    const int seg = (int) (t * 60.0);
                    const bool on = ((seg * 7919) % 3) != 0;
                    v = on ? crush (noise(), 3) * (float) std::exp (-t / 0.15) * 0.8f : 0.0f;
                    break;
                }
                case GLITCH2:
                {
                    if (holdCount-- <= 0) { held = 200.0f + 1800.0f * rng.nextFloat(); holdCount = (int) (0.02 * sr); }
                    ph += held / sr;
                    v = ((ph - std::floor (ph)) < 0.5 ? 0.6f : -0.6f) * (float) std::exp (-t / 0.2);
                    break;
                }
                case NOISEHIT:
                {
                    f1.set (300.0f + 6000.0f * (float) std::exp (-t * 12.0), 1.2f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = lp * (float) std::exp (-t / 0.2) * 1.5f;
                    break;
                }
                case IMPACT:
                {
                    ph += (40.0 + 50.0 * std::exp (-t * 8.0)) / sr;
                    o1.set (600.0f, fsr);
                    v = sat ((float) (std::sin (twoPi * ph) * std::exp (-t / 0.45)) * 0.8f + o1.lp (noise()) * (float) std::exp (-t / 0.25) * 1.2f, 1.6f);
                    break;
                }
                case SCRAPE:
                {
                    f1.set (500.0f + 3000.0f * (float) std::abs (std::sin (t * 23.0)), 2.0f, fsr);
                    float lp, bp, hp;
                    f1.process (noise(), lp, bp, hp);
                    v = bp * (float) (std::min (1.0, t / 0.05) * std::exp (-t / 0.3)) * 2.0f;
                    break;
                }
                case STATIC:
                default:
                {
                    if (rng.nextFloat() < 0.02f) held = noise();
                    held *= 0.97f;
                    v = held * (float) std::exp (-t / 0.15) * 1.2f;
                    break;
                }
            }
            d[i] = v;
        }

        // passe-haut (pas de grave inutile), fondu de fin, crete a -1 dB
        const bool bass = id <= BASSREESE;
        OnePole hp;
        hp.set (bass ? 26.0f : 32.0f, fsr);
        for (int i = 0; i < n; ++i) d[i] = hp.hp (d[i]);
        const int fadeIn = juce::jmin (n, (int) (0.0005 * sr));
        for (int i = 0; i < fadeIn; ++i) d[i] *= (float) i / (float) fadeIn;
        const int fadeOut = juce::jmin (n, (int) (0.01 * sr));
        for (int i = 0; i < fadeOut; ++i) d[n - 1 - i] *= (float) i / (float) fadeOut;
        const float pk = s->buffer.getMagnitude (0, n);
        if (pk > 1.0e-6f) s->buffer.applyGain (0.89f / pk);
        return s;
    }
}
