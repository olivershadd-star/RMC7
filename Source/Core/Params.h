#pragma once

#include <array>
#include <atomic>
#include <juce_core/juce_core.h>

// Definitions des parametres, a la maniere Roland : valeurs entieres,
// memes noms et memes plages que sur la machine quand c'est possible.

namespace mcr7
{
    enum class Fmt
    {
        Number,     // valeur brute
        Signed,     // +12 / -12
        Pan,        // L64 .. 0 .. 63R
        Choice,     // liste de noms
        Percent     // 0-100 %
    };

    struct ParamDef
    {
        const char* id;       // identifiant de sauvegarde
        const char* name;     // nom affiche a l'ecran
        const char* page;     // onglet du menu
        int min, max, def;
        Fmt fmt;
        const char* const* choices = nullptr;
    };

    juce::String formatParam (const ParamDef& d, int value);

    // --------------------------------------------------------------- TONE
    namespace ToneP
    {
        enum : int
        {
            // SOUND
            Level, Pan, MonoPoly, Octave, Coarse, Fine, PortaSw, PortaTime, BendRange,
            // OSC
            OscType, VaWave, PulseWidth, PwmDepth, SsawDetune, OscGain,
            // PITCH ENV
            PenvDepth, PenvA, PenvD,
            // FILTER
            FltType, FltSlope, Cutoff, Reso, Keyfollow,
            // FILTER ENV
            FenvDepth, FenvVelSens, FenvA, FenvD, FenvS, FenvR,
            // AMP
            AmpVelSens,
            // AMP ENV
            AenvA, AenvD, AenvS, AenvR,
            // LFO1
            LfoWave, LfoSync, LfoRate, LfoNote, LfoPitch, LfoFilter, LfoAmp, LfoPan,
            Count
        };
    }

    // Choix
    namespace Choices
    {
        enum OscType  { OscVA, OscSuperSaw, OscNoise };
        enum VaWave   { WSaw, WSqr, WTri, WSin, WRamp, WJuno, WTri2, WTri3, WSin2 };
        enum FltType  { FOff, FLpf, FBpf, FHpf, FPkg };
        enum LfoWave  { LSin, LTri, LSawUp, LSawDw, LSqr, LRnd, LSnH };
        enum Scale    { S8, S16, S32, S4T, S8T, S16T };
        enum Mode     { MFwd, MRev, MFwdRev, MInv, MRnd };
        enum TrackType{ TrackTone, TrackDrum };
    }

    // --------------------------------------------------------------- DRUM (par instrument)
    namespace DrumP
    {
        enum : int
        {
            Level, Pan, Coarse, Fine, Decay, Cutoff, Reso, MuteGrp, VelSens,
            Count
        };
    }

    // --------------------------------------------------------------- PISTE (mixage)
    namespace TrackP
    {
        enum : int { Level, Pan, RevSend, DlySend, Count };
    }

    // --------------------------------------------------------------- CLIP (reglages du clip)
    namespace ClipP
    {
        enum : int { StepLen, Scale, Mode, Shuffle, Transpose, Count };
    }

    // --------------------------------------------------------------- GLOBAL (projet + effets)
    namespace GlobalP
    {
        enum : int
        {
            Bpm, ProjLevel,
            RevTime, RevDamp, RevWidth, RevLevel,
            DlyTime, DlyFeedback, DlyHfDamp, DlyLevel,
            InputQtz, PadVelo, NoteOctave, NoteTranspose,
            Count
        };
    }

    extern const ParamDef toneDefs  [ToneP::Count];
    extern const ParamDef drumDefs  [DrumP::Count];
    extern const ParamDef trackDefs [TrackP::Count];
    extern const ParamDef clipDefs  [ClipP::Count];
    extern const ParamDef globalDefs[GlobalP::Count];

    // Duree d'un pas en noires pour chaque Scale
    double scaleToQuarters (int scaleIndex);
    // Duree d'une note de delay / LFO en noires
    double noteValueToQuarters (int index);
    extern const char* const noteValueNames[];
    constexpr int kNumNoteValues = 12;

    // Bloc de parametres a valeurs entieres, lisibles depuis le thread audio
    template <int N>
    struct ParamBlock
    {
        std::array<std::atomic<int>, (size_t) N> v;

        void reset (const ParamDef* defs)
        {
            for (int i = 0; i < N; ++i)
                v[(size_t) i].store (defs[i].def, std::memory_order_relaxed);
        }

        int get (int i) const noexcept { return v[(size_t) i].load (std::memory_order_relaxed); }

        void set (const ParamDef* defs, int i, int value) noexcept
        {
            v[(size_t) i].store (juce::jlimit (defs[i].min, defs[i].max, value), std::memory_order_relaxed);
        }
    };
}
