#include "ToneEngine.h"

namespace mcr7
{
    using namespace dsp;

    static constexpr int kCtrlRate = 16; // mise a jour du pitch et du filtre toutes les 16 samples

    void ToneEngine::prepare (double sampleRate)
    {
        sr = sampleRate;
        kill();
    }

    void ToneEngine::update (const Track& track, double bpm)
    {
        for (int i = 0; i < ToneP::Count; ++i)
            p.v[i] = track.tone.get (i);
        tempo = bpm;

        mono = p.get (ToneP::MonoPoly) == 0;

        const float lvl = (float) p.get (ToneP::Level) / 127.0f;
        levelGain = lvl * lvl * 0.2f;
        oscGain   = juce::Decibels::decibelsToGain ((float) p.get (ToneP::OscGain));

        // Portamento
        const bool porta = p.get (ToneP::PortaSw) == 1;
        const float pt = porta ? timeFrom1023 (p.get (ToneP::PortaTime)) * 0.5f : 0.0f;
        glideCoef = porta ? std::exp (-1.0f / juce::jmax (1.0f, pt * (float) sr)) : 0.0f;

        // LFO
        double hz;
        if (p.get (ToneP::LfoSync) == 1)
            hz = (bpm / 60.0) / noteValueToQuarters (p.get (ToneP::LfoNote));
        else
            hz = lfoHzFrom1023 (p.get (ToneP::LfoRate));
        lfoInc = (float) (hz / sr);

        // Enveloppe de pitch
        penvAttackInc = 1.0f / juce::jmax (1.0f, timeFrom1023 (p.get (ToneP::PenvA)) * (float) sr);
        penvDecayInc  = 1.0f / juce::jmax (1.0f, timeFrom1023 (p.get (ToneP::PenvD)) * (float) sr);

        const float fsr = (float) sr;
        for (auto& v : voices)
        {
            v.aenv.set (timeFrom1023 (p.get (ToneP::AenvA)), timeFrom1023 (p.get (ToneP::AenvD)),
                        (float) p.get (ToneP::AenvS) / 1023.0f, timeFrom1023 (p.get (ToneP::AenvR)), fsr);
            v.fenv.set (timeFrom1023 (p.get (ToneP::FenvA)), timeFrom1023 (p.get (ToneP::FenvD)),
                        (float) p.get (ToneP::FenvS) / 1023.0f, timeFrom1023 (p.get (ToneP::FenvR)), fsr);
        }
    }

    ToneEngine::Voice* ToneEngine::findVoice()
    {
        for (auto& v : voices)
            if (! v.active)
                return &v;

        // vol de voix : d'abord une voix relachee, sinon la plus ancienne
        Voice* best = nullptr;
        for (auto& v : voices)
            if (v.aenv.stage == Adsr::Release && (best == nullptr || v.age < best->age))
                best = &v;
        if (best != nullptr) return best;

        best = &voices[0];
        for (auto& v : voices)
            if (v.age < best->age)
                best = &v;
        return best;
    }

    void ToneEngine::startVoice (Voice& v, int note, int velocity, bool retrigger)
    {
        const bool wasActive = v.active;
        v.active = true;
        v.note = note;
        v.vel = velocity;
        v.age = ++ageCounter;
        v.targetPitch = (float) note;

        if (! wasActive || glideCoef <= 0.0f)
            v.pitch = (float) note;

        if (retrigger || ! wasActive)
        {
            if (! wasActive)
            {
                v.osc.reset (0.0f);
                v.ssaw.reset (rng);
                v.filter.reset();
                v.lfo.reset (0.0f);
            }
            v.aenv.noteOn (! wasActive);
            v.fenv.noteOn (! wasActive);
            v.penv = 0.0f;
            v.penvStage = 0;
        }
        v.ctrl = 0;
    }

    void ToneEngine::noteOn (int note, int velocity)
    {
        velocity = juce::jlimit (1, 127, velocity);

        if (mono)
        {
            // pile des notes tenues
            for (int i = 0; i < numHeld; ++i)
                if (held[(size_t) i] == note)
                {
                    for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                    --numHeld;
                    break;
                }
            if (numHeld < (int) held.size())
                held[(size_t) numHeld++] = note;

            auto& v = voices[0];
            for (size_t i = 1; i < voices.size(); ++i)
                if (voices[i].active) voices[i].aenv.noteOff();

            const bool legato = v.active && v.aenv.stage != Adsr::Release && glideCoef > 0.0f;
            startVoice (v, note, velocity, ! legato);
            return;
        }

        startVoice (*findVoice(), note, velocity, true);
    }

    void ToneEngine::noteOff (int note)
    {
        if (mono)
        {
            for (int i = 0; i < numHeld; ++i)
                if (held[(size_t) i] == note)
                {
                    for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                    --numHeld;
                    break;
                }

            auto& v = voices[0];
            if (v.active && v.note == note)
            {
                if (numHeld > 0)
                {
                    v.note = held[(size_t) numHeld - 1];   // retour a la note precedente
                    v.targetPitch = (float) v.note;
                    if (glideCoef <= 0.0f) v.pitch = v.targetPitch;
                }
                else
                {
                    v.aenv.noteOff();
                    v.fenv.noteOff();
                }
            }
            return;
        }

        for (auto& v : voices)
            if (v.active && v.note == note && v.aenv.stage != Adsr::Release)
            {
                v.aenv.noteOff();
                v.fenv.noteOff();
            }
    }

    void ToneEngine::allNotesOff()
    {
        numHeld = 0;
        for (auto& v : voices)
            if (v.active)
            {
                v.aenv.noteOff();
                v.fenv.noteOff();
            }
    }

    void ToneEngine::kill()
    {
        numHeld = 0;
        for (auto& v : voices)
        {
            v.active = false;
            v.aenv.kill();
            v.fenv.kill();
        }
    }

    bool ToneEngine::isSilent() const
    {
        for (auto& v : voices)
            if (v.active) return false;
        return true;
    }

    void ToneEngine::controlUpdate (Voice& v)
    {
        // ---- pitch
        float semis = v.pitch
                    + 12.0f * (float) p.get (ToneP::Octave)
                    + (float) p.get (ToneP::Coarse)
                    + (float) p.get (ToneP::Fine) / 100.0f
                    + bend * (float) p.get (ToneP::BendRange)
                    + (float) p.get (ToneP::LfoPitch) / 100.0f * 12.0f * v.lfoValue
                    + (float) p.get (ToneP::PenvDepth) / 100.0f * 24.0f * v.penv;

        v.inc = juce::jlimit (0.0f, 0.45f, midiToHz (semis) / (float) sr);

        // ---- largeur d'impulsion (PW + PWM par le LFO)
        const float pwNorm = juce::jlimit (0.0f, 1.0f, (float) p.get (ToneP::PulseWidth) / 127.0f
                                                      + (float) p.get (ToneP::PwmDepth) / 127.0f * 0.5f * (v.lfoValue + 1.0f) * 0.9f);
        v.pw = 0.5f + 0.45f * pwNorm;

        // ---- filtre
        const float velNorm = (float) v.vel / 127.0f;
        const float fenvVel = 1.0f + (float) p.get (ToneP::FenvVelSens) / 63.0f * (velNorm - 0.5f) * 2.0f;
        const float fenvOct = (float) p.get (ToneP::FenvDepth) / 63.0f * 7.0f * v.fenv.value * juce::jmax (0.0f, fenvVel);
        const float keyOct  = (float) p.get (ToneP::Keyfollow) / 100.0f * ((float) v.note - 60.0f) / 12.0f;
        const float lfoOct  = (float) p.get (ToneP::LfoFilter) / 100.0f * 3.0f * v.lfoValue;

        const float hz = cutoffHzFrom1023 ((float) p.get (ToneP::Cutoff)) * std::pow (2.0f, fenvOct + keyOct + lfoOct);
        const float r = (float) p.get (ToneP::Reso) / 1023.0f;
        v.filter.set (hz, 0.5f + 18.0f * r * r, (float) sr);

        // ---- gains (velocite, pan, LFO pan)
        const float sens = (float) p.get (ToneP::AmpVelSens) / 63.0f;
        float velGain = sens >= 0.0f ? 1.0f - sens * (1.0f - velNorm) : 1.0f + sens * velNorm;
        velGain = juce::jlimit (0.0f, 1.0f, velGain);

        float pan = ((float) p.get (ToneP::Pan) + (float) p.get (ToneP::LfoPan) * v.lfoValue) / 64.0f;
        pan = juce::jlimit (-1.0f, 1.0f, pan);
        const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float g = levelGain * oscGain * velGain;
        v.gainL = g * std::cos (angle) * 1.4142f;
        v.gainR = g * std::sin (angle) * 1.4142f;
    }

    void ToneEngine::render (float* L, float* R, int start, int n)
    {
        const int oscType  = p.get (ToneP::OscType);
        const int wave     = p.get (ToneP::VaWave);
        const int fltType  = p.get (ToneP::FltType);
        const bool steep   = p.get (ToneP::FltSlope) == 1;
        const int lfoWave  = p.get (ToneP::LfoWave);
        const float detune = (float) p.get (ToneP::SsawDetune) / 127.0f;
        const float ampLfo = (float) p.get (ToneP::LfoAmp) / 100.0f;

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            for (int i = start; i < start + n; ++i)
            {
                // LFO et enveloppe de pitch (a chaque sample)
                v.lfoValue = v.lfo.process (lfoWave, lfoInc);

                if (v.penvStage == 0)      { v.penv += penvAttackInc; if (v.penv >= 1.0f) { v.penv = 1.0f; v.penvStage = 1; } }
                else if (v.penvStage == 1) { v.penv -= penvDecayInc;  if (v.penv <= 0.0f) { v.penv = 0.0f; v.penvStage = 2; } }

                if (glideCoef > 0.0f)
                    v.pitch = v.targetPitch + (v.pitch - v.targetPitch) * glideCoef;
                else
                    v.pitch = v.targetPitch;

                const float fe = v.fenv.process();
                juce::ignoreUnused (fe);

                if (v.ctrl-- <= 0)
                {
                    controlUpdate (v);
                    v.ctrl = kCtrlRate;
                }

                float s;
                if (oscType == Choices::OscVA)            s = v.osc.process (wave, v.inc, v.pw);
                else if (oscType == Choices::OscSuperSaw) s = v.ssaw.process (v.inc, detune);
                else                                      s = rng.nextFloat() * 2.0f - 1.0f;

                s = v.filter.process (fltType, steep, s);

                float a = v.aenv.process();
                if (ampLfo != 0.0f)
                    a *= juce::jmax (0.0f, 1.0f + ampLfo * 0.5f * (v.lfoValue - (ampLfo > 0.0f ? 1.0f : -1.0f)));

                L[i] += s * a * v.gainL;
                R[i] += s * a * v.gainR;

                if (! v.aenv.isActive())
                {
                    v.active = false;
                    break;
                }
            }
        }
    }
}
