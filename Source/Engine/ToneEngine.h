#pragma once

#include "Core/Project.h"
#include "DSP/Dsp.h"

// Moteur de la piste TONE : un partial analogique virtuel par voix (v0.1).
// La v0.2 passera a 4 partials avec STRUCTURE (SYNC, RING, XMOD).

namespace mcr7
{
    // Copie des parametres, prise une fois par bloc audio
    struct ToneSnap
    {
        int v[ToneP::Count] {};
        int get (int i) const { return v[i]; }
    };

    class ToneEngine
    {
    public:
        void prepare (double sampleRate);
        void update (const Track& track, double bpm);   // debut de bloc

        void noteOn (int note, int velocity);
        void noteOff (int note);
        void pitchBend (float semitonesNormalised) { bend = semitonesNormalised; }
        void allNotesOff();
        void kill();

        // ajoute le son de la piste dans L/R (start..start+n)
        void render (float* L, float* R, int start, int n);

        bool isSilent() const;

    private:
        struct Voice
        {
            bool active = false;
            int note = 60;
            int vel = 100;
            uint32_t age = 0;
            float pitch = 60.0f;       // note courante (glissando)
            float targetPitch = 60.0f;
            dsp::VaOsc osc;
            dsp::SuperSaw ssaw;
            dsp::Tvf filter;
            dsp::Adsr aenv, fenv;
            dsp::Lfo lfo;
            float penv = 0.0f;         // enveloppe de pitch
            int penvStage = 0;         // 0 = attaque, 1 = decroissance, 2 = fin
            int ctrl = 0;              // compteur de controle
            float inc = 0.0f, pw = 0.5f, gainL = 0.0f, gainR = 0.0f;
            float lfoValue = 0.0f;
        };

        Voice* findVoice();
        void startVoice (Voice& v, int note, int velocity, bool retrigger);
        void controlUpdate (Voice& v);

        std::array<Voice, kToneVoices> voices;
        ToneSnap p;
        double sr = 48000.0, tempo = 120.0;
        uint32_t ageCounter = 0;
        float bend = 0.0f;
        juce::Random rng;

        // pile des notes tenues pour le mode MONO
        std::array<int, 16> held {};
        int numHeld = 0;

        // valeurs derivees (calculees dans update)
        float levelGain = 1.0f, oscGain = 1.0f, glideCoef = 0.0f, lfoInc = 0.0f;
        float penvAttackInc = 1.0f, penvDecayInc = 1.0f;
        bool  mono = false;
    };
}
