#include "DrumEngine.h"

namespace mcr7
{
    using namespace dsp;

    void DrumEngine::prepare (double sampleRate)
    {
        sr = sampleRate;
        kill();
    }

    void DrumEngine::update (const Track& t)
    {
        track = &t;
    }

    void DrumEngine::kill()
    {
        for (auto& v : voices)
            v.active = false;
    }

    void DrumEngine::trigger (int inst, int velocity)
    {
        if (track == nullptr || ! juce::isPositiveAndBelow (inst, kDrumInsts))
            return;

        const auto& in = track->insts[(size_t) inst];
        const SampleData* s = in.sample.load (std::memory_order_acquire);
        if (s == nullptr || s->buffer.getNumSamples() == 0)
            return;

        const auto& pp = in.p;

        // Mute group : coupe les autres instruments du meme groupe
        const int grp = pp.get (DrumP::MuteGrp);
        if (grp > 0)
            for (auto& v : voices)
                if (v.active && v.inst != inst && track->insts[(size_t) v.inst].p.get (DrumP::MuteGrp) == grp)
                    v.choking = true;

        // Choix d'une voix
        Voice* voice = nullptr;
        for (auto& v : voices)
            if (! v.active) { voice = &v; break; }
        if (voice == nullptr)
        {
            voice = &voices[0];
            for (auto& v : voices)
                if (v.age < voice->age) voice = &v;
        }

        auto& v = *voice;
        v.active = true;
        v.inst = inst;
        v.sample = s;
        v.pos = 0.0;
        v.age = ++ageCounter;
        v.env = 1.0f;
        v.fade = 1.0f;
        v.choking = false;

        const double semis = pp.get (DrumP::Coarse) + pp.get (DrumP::Fine) / 100.0;
        v.inc = std::pow (2.0, semis / 12.0) * s->sampleRate / sr;

        // Decay : 1023 = sample entier, sinon decroissance exponentielle
        const int decay = pp.get (DrumP::Decay);
        v.decayCoef = decay >= 1023 ? 1.0f
                                    : std::exp (-4.6f / juce::jmax (1.0f, timeFrom1023 (decay) * 0.5f * (float) sr));

        // Velocite
        const float sens = (float) pp.get (DrumP::VelSens) / 127.0f;
        const float velGain = 1.0f - sens * (1.0f - (float) juce::jlimit (1, 127, velocity) / 127.0f);
        const float lvl = (float) pp.get (DrumP::Level) / 127.0f;
        const float g = lvl * lvl * velGain * 0.5f;

        const float pan = juce::jlimit (-1.0f, 1.0f, (float) pp.get (DrumP::Pan) / 64.0f);
        const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        v.gainL = g * std::cos (angle) * 1.4142f;
        v.gainR = g * std::sin (angle) * 1.4142f;

        // Filtre passe-bas par instrument
        const int cutoff = pp.get (DrumP::Cutoff);
        const int reso = pp.get (DrumP::Reso);
        v.useFilter = cutoff < 1023 || reso > 0;
        if (v.useFilter)
        {
            const float r = (float) reso / 1023.0f;
            const float q = 0.6f + 12.0f * r * r;
            v.filterL.reset(); v.filterR.reset();
            v.filterL.set (cutoffHzFrom1023 ((float) cutoff), q, (float) sr);
            v.filterR.set (cutoffHzFrom1023 ((float) cutoff), q, (float) sr);
        }
    }

    void DrumEngine::release (int) {}

    void DrumEngine::render (float* L, float* R, int start, int n)
    {
        const float chokeCoef = std::exp (-1.0f / (0.004f * (float) sr)); // ~4 ms

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            const auto& buf = v.sample->buffer;
            const int len = buf.getNumSamples();
            const float* d0 = buf.getReadPointer (0);
            const float* d1 = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : d0;

            for (int i = start; i < start + n; ++i)
            {
                const int idx = (int) v.pos;
                if (idx >= len - 1)
                {
                    v.active = false;
                    break;
                }

                const float frac = (float) (v.pos - idx);
                float sl = d0[idx] + frac * (d0[idx + 1] - d0[idx]);
                float sr2 = d1[idx] + frac * (d1[idx + 1] - d1[idx]);

                if (v.useFilter)
                {
                    float lp, bp, hp;
                    v.filterL.process (sl, lp, bp, hp);  sl = lp;
                    v.filterR.process (sr2, lp, bp, hp); sr2 = lp;
                }

                v.env *= v.decayCoef;
                if (v.choking) v.fade *= chokeCoef;
                const float a = v.env * v.fade;

                L[i] += sl * a * v.gainL;
                R[i] += sr2 * a * v.gainR;

                v.pos += v.inc;
                if (a < 1.0e-4f)
                {
                    v.active = false;
                    break;
                }
            }
        }
    }
}
