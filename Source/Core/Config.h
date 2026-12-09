#pragma once

// MCR7 - ANKS Labs
// Constantes de taille de la machine.
// 6 pistes : piste 1 = DRUM, pistes 2-3 = TONE, pistes 4-6 = au choix (DRUM, TONE, SAMPLER, LOOPER).
// Tout le code lit kNumTracks.

namespace mcr7
{
    constexpr int kNumTracks      = 6;   // MCR7 : 1 DRUM, 2 TONE, 3 pistes au choix
    constexpr int kClipsPerTrack  = 16;  // un clip par pad
    constexpr int kMaxSteps       = 128; // Step Length 1-128
    constexpr int kStepsPerPage   = 16;  // une mesure = 16 pads
    constexpr int kDrumInsts      = 16;  // un instrument par pad
    constexpr int kNotesPerStep   = 4;   // notes empilees sur un pas TONE
    constexpr int kToneVoices     = 16;  // polyphonie par piste TONE (unison compris)
    constexpr int kDrumVoices     = 24;  // polyphonie par piste DRUM
    constexpr int kNumPads        = 16;

    inline const char* versionString()
    {
       #ifdef MCR7_VERSION_STRING
        return MCR7_VERSION_STRING;
       #else
        return "0.1.0";
       #endif
    }
}
