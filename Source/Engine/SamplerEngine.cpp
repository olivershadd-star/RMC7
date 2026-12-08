#include "SamplerEngine.h"

namespace mcr7
{
    using namespace dsp;

    namespace
    {
        inline float tsec (int v) { return v <= 0 ? 0.0f : timeFrom1023 (v); }
        constexpr int kSliceCounts[3] = { 4, 8, 16 };
    }

    void SamplerEngine::prepare (double sampleRate)
    {
        sr = sampleRate;
        kill();
    }

    void SamplerEngine::update (const Track& t) { track = &t; }

    void SamplerEngine::kill()
    {
        for (auto& v : voices) { v.active = false; v.aenv.kill(); }
    }

    void SamplerEngine::allNotesOff()
    {
        for (auto& v : voices)
            if (v.active) v.aenv.noteOff();
    }

    void SamplerEngine::noteOff (int note)
    {
        for (auto& v : voices)
            if (v.active && v.note == note && ! v.oneShot)
                v.aenv.noteOff();
    }

    void SamplerEngine::noteOn (int note, int velocity)
    {
        if (track == nullptr) return;
        const SampleData* s = track->smpSample.load (std::memory_order_acquire);
        if (s == nullptr || s->buffer.getNumSamples() < 8) return;

        const auto& p = track->smp;
        const bool slice = p.get (SamplerP::Mode) == Choices::SmpSlice;
        const int len = s->buffer.getNumSamples();
        double a = juce::jlimit (0.0, 1.0, p.get (SamplerP::Start) / 1000.0) * (len - 2);
        double b = juce::jlimit (0.0, 1.0, p.get (SamplerP::End) / 1000.0) * (len - 2);
        if (b <= a + 4.0) return;

        double semis = p.get (SamplerP::Coarse) + p.get (SamplerP::Fine) / 100.0;
        if (slice)
        {
            const int ns = kSliceCounts[juce::jlimit (0, 2, p.get (SamplerP::Slices))];
            const int idx = note - kSliceBaseNote;
            if (! juce::isPositiveAndBelow (idx, ns)) return;
            const double w = (b - a) / ns;
            b = a + w * (idx + 1);
            a = a + w * idx;
        }
        else
            semis += note - p.get (SamplerP::Root);

        // une voix libre, sinon la plus ancienne (et la meme note en SLICE : on la coupe)
        Voice* voice = nullptr;
        for (auto& v : voices)
        {
            if (v.active && slice && v.note == note) v.stealing = true;
            if (! v.active && voice == nullptr) voice = &v;
        }
        if (voice == nullptr)
        {
            voice = &voices[0];
            for (auto& v : voices) if (v.age < voice->age) voice = &v;
        }
        auto& v = *voice;
        const float fsr = (float) sr;

        v.active = true;
        v.stealing = false;
        v.fade = 1.0f;
        v.note = note;
        v.age = ++ageCounter;
        v.samples = 0;
        v.ctrl = 0;
        v.sample = s;
        v.a = a; v.b = b;
        v.reverse = p.get (SamplerP::Reverse) == 1;
        v.loop = ! slice && p.get (SamplerP::Loop) == 1;
        v.pos = v.reverse ? b : a;
        v.inc = std::pow (2.0, semis / 12.0) * s->sampleRate / sr;

        const float sens = (float) p.get (SamplerP::VelSens) / 127.0f;
        const float velGain = 1.0f - sens * (1.0f - (float) juce::jlimit (1, 127, velocity) / 127.0f);
        const float g0 = (float) p.get (SamplerP::Gain) / 127.0f;
        const float g = g0 * g0 * velGain * 0.6f;
        const float pan = juce::jlimit (-1.0f, 1.0f, (float) p.get (SamplerP::Pan) / 64.0f);
        const float ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        v.gainL = g * std::cos (ang) * 1.4142f;
        v.gainR = g * std::sin (ang) * 1.4142f;

        // ADSR : KEY = tenue tant que la note est tenue ; SLICE = coup unique (DECAY max = toute la tranche)
        v.oneShot = slice;
        const int decay = p.get (SamplerP::AenvD);
        v.endless = slice && decay >= 1023;
        const float atk = tsec (p.get (SamplerP::AenvA));
        const float dec = tsec (decay) * 0.5f;
        v.aenv.set (atk, v.endless ? 100000.0f : dec, v.endless ? 1.0f : (float) p.get (SamplerP::AenvS) / 1023.0f,
                    juce::jmax (0.002f, tsec (p.get (SamplerP::AenvR))), fsr);
        v.aenv.noteOn (true);
        v.holdSamples = (uint32_t) ((atk + dec) * fsr);

        v.fltType = p.get (SamplerP::FltType);
        v.cutoff = (float) p.get (SamplerP::Cutoff);
        const float r = (float) p.get (SamplerP::Reso) / 1023.0f;
        v.q = 0.6f + 12.0f * r * r;
        v.fenvDepth = (float) p.get (SamplerP::FenvDepth) / 63.0f * 6.0f;
        v.fenvDecay = 1.0f / juce::jmax (1.0f, tsec (p.get (SamplerP::FenvD)) * fsr);
        if (v.fltType == Choices::FLpf && p.get (SamplerP::Cutoff) >= 1023 && p.get (SamplerP::Reso) == 0 && v.fenvDepth == 0.0f)
            v.fltType = Choices::FOff;
        v.filterL.reset(); v.filterR.reset();

        const float drv = (float) p.get (SamplerP::Drive) / 127.0f;
        v.drive = 1.0f + drv * drv * 14.0f;
        v.driveNorm = 1.0f / std::pow (v.drive, 0.6f);   // le DRIVE epaissit sans faire exploser le volume
        const float tn = (float) p.get (SamplerP::Tone) / 64.0f;
        v.toneLo = tn > 0.0f ? 1.0f - 0.75f * tn : 1.0f;
        v.toneHi = tn < 0.0f ? 1.0f + 0.95f * tn : 1.0f + 1.2f * tn;
        v.tiltL = v.tiltR = 0.0f;
    }

    void SamplerEngine::render (float* L, float* R, int start, int n)
    {
        const float stealCoef = std::exp (-1.0f / (0.004f * (float) sr));
        const float ta = 0.11f * 48000.0f / (float) sr;

        for (auto& v : voices)
        {
            if (! v.active) continue;
            const auto& buf = v.sample->buffer;
            const float* d0 = buf.getReadPointer (0);
            const float* d1 = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : d0;
            const int nb = buf.getNumSamples();

            for (int i = start; i < start + n; ++i)
            {
                if (v.ctrl-- <= 0)
                {
                    v.ctrl = 16;
                    if (v.fltType != Choices::FOff)
                    {
                        const float env = juce::jmax (0.0f, 1.0f - (float) v.samples * v.fenvDecay);
                        float rest = cutoffHzFrom1023 (v.cutoff);
                        if (v.fenvDepth > 0.0f) rest = juce::jmin (rest, 18000.0f / std::pow (2.0f, v.fenvDepth));
                        const float hz = rest * std::pow (2.0f, v.fenvDepth * env);
                        v.filterL.set (hz, v.q, (float) sr);
                        v.filterR.set (hz, v.q, (float) sr);
                    }
                }

                // fin de la zone : boucle ou arret
                if (! v.reverse && v.pos >= v.b)
                {
                    if (v.loop) v.pos = v.a + (v.pos - v.b);
                    else { v.active = false; break; }
                }
                else if (v.reverse && v.pos <= v.a)
                {
                    if (v.loop) v.pos = v.b - (v.a - v.pos);
                    else { v.active = false; break; }
                }

                const int idx = juce::jlimit (0, nb - 2, (int) v.pos);
                const float fr = (float) (v.pos - idx);
                float sl = d0[idx] + fr * (d0[idx + 1] - d0[idx]);
                float sr2 = d1[idx] + fr * (d1[idx + 1] - d1[idx]);
                v.pos += v.reverse ? -v.inc : v.inc;

                if (v.fltType != Choices::FOff)
                {
                    sl = v.filterL.process (v.fltType, false, sl);
                    sr2 = v.filterR.process (v.fltType, false, sr2);
                }
                if (v.drive > 1.001f)
                {
                    sl = std::tanh (sl * v.drive) * v.driveNorm;
                    sr2 = std::tanh (sr2 * v.drive) * v.driveNorm;
                }
                if (v.toneLo != 1.0f || v.toneHi != 1.0f)
                {
                    v.tiltL += ta * (sl - v.tiltL);
                    v.tiltR += ta * (sr2 - v.tiltR);
                    sl = v.tiltL * v.toneLo + (sl - v.tiltL) * v.toneHi;
                    sr2 = v.tiltR * v.toneLo + (sr2 - v.tiltR) * v.toneHi;
                }

                if (v.oneShot && ! v.endless && v.samples >= v.holdSamples && v.aenv.stage != Adsr::Release)
                    v.aenv.noteOff();
                const float e = v.aenv.process();
                if (v.stealing) v.fade *= stealCoef;
                const float amp = e * v.fade;
                L[i] += sl * amp * v.gainL;
                R[i] += sr2 * amp * v.gainR;
                ++v.samples;

                if (! v.aenv.isActive() || v.fade < 1.0e-4f
                    || (v.aenv.stage >= Adsr::Decay && v.aenv.sustain <= 0.0f && e < 1.0e-4f))
                {
                    v.active = false;
                    break;
                }
            }
        }
    }
}
