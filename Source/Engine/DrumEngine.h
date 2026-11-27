#pragma once

#include "Core/Project.h"
#include "DSP/Dsp.h"

// Moteur de la piste DRUM : 16 instruments, un sample chacun (v0.1).
// La v0.4 ajoutera les 3 couches par instrument et les compresseurs.

namespace mcr7
{
    class DrumEngine
    {
    public:
        void prepare (double sampleRate);
        void update (const Track& track);
        void trigger (int inst, int velocity);
        void release (int inst);   // fin de note (instruments a decroissance courte)
        void kill();
        void render (float* L, float* R, int start, int n);

    private:
        struct Voice
        {
            bool active = false;
            int inst = 0;
            const SampleData* sample = nullptr;
            double pos = 0.0, inc = 1.0;
            float gainL = 0.0f, gainR = 0.0f;
            float env = 1.0f, decayCoef = 1.0f;
            float fade = 1.0f;        // pour le "choke" des mute groups
            bool choking = false;
            uint32_t age = 0;
            dsp::Svf filterL, filterR;
            bool useFilter = false;
        };

        std::array<Voice, kDrumVoices> voices;
        const Track* track = nullptr;
        double sr = 48000.0;
        uint32_t ageCounter = 0;
    };
}
