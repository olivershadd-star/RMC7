#pragma once

#include "Core/Project.h"
#include "DSP/Dsp.h"

// Moteur de la piste SAMPLER : un seul sample par piste.
//  KEY   : le sample est joue au clavier (Root Key = hauteur d'origine), en polyphonie.
//  SLICE : le sample est coupe en 4, 8 ou 16 tranches, une par pad (notes 36 a 51).

namespace mcr7
{
    class SamplerEngine
    {
    public:
        static constexpr int kVoices = 12;
        static constexpr int kSliceBaseNote = 36;

        void prepare (double sampleRate);
        void update (const Track& track);
        void noteOn (int note, int velocity);
        void noteOff (int note);
        void allNotesOff();
        void kill();
        void render (float* L, float* R, int start, int n);

    private:
        struct Voice
        {
            bool active = false;
            int note = -1;
            uint32_t age = 0, samples = 0, holdSamples = 0;
            const SampleData* sample = nullptr;
            double pos = 0.0, a = 0.0, b = 0.0, inc = 1.0;
            bool reverse = false, loop = false, oneShot = false, endless = false;
            float gainL = 0.0f, gainR = 0.0f;
            dsp::Adsr aenv;
            int fltType = 0;
            float cutoff = 1023.0f, q = 0.7f, fenvDepth = 0.0f, fenvDecay = 1.0f;
            dsp::Tvf filterL, filterR;
            float drive = 1.0f, driveNorm = 1.0f, toneLo = 1.0f, toneHi = 1.0f, tiltL = 0.0f, tiltR = 0.0f;
            int ctrl = 0;
            float fade = 1.0f;
            bool stealing = false;
        };

        std::array<Voice, kVoices> voices;
        const Track* track = nullptr;
        double sr = 48000.0;
        uint32_t ageCounter = 0;
    };
}
