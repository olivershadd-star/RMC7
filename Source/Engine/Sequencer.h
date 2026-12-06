#pragma once

#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

#include "Core/Project.h"
#include "ToneEngine.h"
#include "DrumEngine.h"
#include "GlobalFx.h"
#include "Mfx.h"

// Le coeur de la machine : sequenceur des clips, lancement des clips a la mesure,
// enregistrement des pads, rendu des 4 pistes et des effets globaux.
// Ce moteur ne depend pas de l'interface : il sert aussi au test hors ligne.

namespace mcr7
{
    // Evenement envoye par l'interface vers le thread audio (file sans verrou)
    struct UiEvent
    {
        enum Kind : uint8_t { NoteOn, NoteOff, Play, Stop, TogglePlay, QueueClip, ToggleTrack, Panic };
        Kind kind = Panic;
        int8_t track = 0;
        int16_t a = 0;   // note / instrument / clip
        int16_t b = 0;   // velocite
    };

    struct HostTransport
    {
        bool valid = false;      // l'hote fournit une position
        bool playing = false;
        double ppq = 0.0;
        double bpm = 120.0;
    };

    class MachineEngine
    {
    public:
        explicit MachineEngine (Project& p);

        void prepare (double sampleRate, int maxBlock);
        void process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const HostTransport& host);

        // ---- depuis l'interface
        void push (const UiEvent& e);

        // ---- etat partage avec l'interface
        std::atomic<int>  selectedTrack { 0 };
        std::atomic<bool> recArmed { false };
        std::atomic<bool> playing { false };
        std::atomic<double> position { 0.0 };   // en noires
        std::atomic<double> currentBpm { 120.0 };
        std::array<std::atomic<int>, kNumTracks> playStep;      // pas joue (-1 = aucun)
        std::array<std::atomic<int>, kNumTracks> lastNote;      // derniere note jouee (pour SEQ)
        std::array<std::atomic<int>, kNumTracks> selectedInst;  // instrument choisi (DRUM)
        std::array<std::atomic<float>, kNumTracks> meter;       // niveau de sortie par piste

        Project& project;

    private:
        struct Ev
        {
            int sample;
            int8_t order;     // 0 = note off, 1 = note on
            int8_t track;
            int16_t a, b;
            bool isDrum;
        };

        struct Pending
        {
            bool used = false;
            bool off = true;  // true = fin de note, false = declenchement DRUM (sous-pas)
            bool drum = false;
            int8_t track = 0;
            int16_t a = 0, b = 0;
            double ppq = 0.0;
        };

        void handleUiEvents (double ppqNow);
        void startPlayback (double ppq);
        void stopPlayback();
        void applyQueued();
        void sequenceRange (double p0, double p1, double samplesPerQuarter, int sampleBase);
        void schedule (bool off, int track, int a, int b, double ppq, bool drum = false);
        int  mapStep (int track, const Clip& clip, long long k);
        void liveNoteOn  (int track, int note, int vel, double ppq, int sample);
        void liveNoteOff (int track, int note, double ppq, int sample);
        void recordNoteOn (int track, int note, int vel, double ppq);
        void recordNoteOff (int track, int note, double ppq);
        void dispatch (const Ev& e);
        bool wasJustRecorded (int track, long long k, int value);
        void applyMotion (int track, const Clip& clip, int step);

        std::array<ToneEngine, kNumTracks> tones;
        std::array<DrumEngine, kNumTracks> drums;
        GlobalFx fx;
        std::array<MfxUnit, kNumTracks> trackMfx;
        MfxUnit masterMfx;
        std::vector<float> scratchL, scratchR;

        double sr = 48000.0;
        int maxBlockSize = 512;

        juce::AbstractFifo fifo { 512 };
        std::array<UiEvent, 512> fifoData;

        std::vector<Ev> events;
        std::array<Pending, 1024> pending;

        bool running = false;           // le sequenceur avance
        bool internalPlay = false;      // lecture sans transport de l'hote
        bool hostWasPlaying = false;
        double internalPpq = 0.0;
        double bpm = 120.0;

        // Notes en cours d'enregistrement (pour mesurer leur longueur)
        struct RecNote { bool used = false; int8_t track = 0; int8_t note = 0; int16_t step = 0; int8_t slot = 0; double ppqOn = 0.0; double stepDur = 0.25; };
        std::array<RecNote, 32> recNotes;

        // Pas qui viennent d'etre enregistres (evite de les rejouer en double)
        struct Recent { long long k = -1; int value = -1; };
        std::array<std::array<Recent, 8>, kNumTracks> recent;
        std::array<int, kNumTracks> recentPos {};

        // Bus de rendu
        std::array<std::vector<float>, kNumTracks> busL, busR;
        std::vector<float> revL, revR, dlyL, dlyR, mixL, mixR;

        juce::Random rng;
    };
}
