#pragma once

#include <functional>
#include <vector>
#include <juce_events/juce_events.h>
#include "Engine/Sequencer.h"

// Commandes du RMC7 (v0.14.1) : une seule facon de designer un reglage (ParamRef), les 8 potards
// K1-K8 et leurs pages, et le controleur MIDI (apprentissage, reprise sans saut, profils).
// Tout vit dans le processeur : le controleur marche aussi quand la fenetre est fermee.

namespace mcr7
{
    // ------------------------------------------------------------------ un reglage de la machine
    struct ParamRef
    {
        enum Scope { None, Tone, Part, Drum, Layer, Smp, Trk, Clp, Glob, Fx, FxType, GFx, GFxType, GFxOn, NumScopes };
        Scope scope = None;
        int idx = 0;
        int sub = -1;      // Trk : numero de piste (-1 = piste choisie)

        ParamRef() = default;
        ParamRef (Scope s, int i, int sb = -1) : scope (s), idx (i), sub (sb) {}
        bool operator== (const ParamRef& o) const noexcept { return scope == o.scope && idx == o.idx && sub == o.sub; }
        bool operator!= (const ParamRef& o) const noexcept { return ! (*this == o); }
        bool valid() const noexcept { return scope != None; }
    };

    struct KSlot { ParamRef ref; juce::String label; };
    struct KPage { juce::String id, title; std::vector<KSlot> slots; };

    class ControlSurface : private juce::Timer
    {
    public:
        ControlSurface (Project& p, MachineEngine& e);
        ~ControlSurface() override;

        // ---- etat partage (interface, controleur)
        std::atomic<int> selPartial { 0 }, selLayer { 0 };
        std::atomic<int> lfoTab { 0 }, voiceTab { 0 };     // onglets des blocs LFO et VOIX (les potards les suivent)
        int track() const noexcept { return juce::jlimit (0, kNumTracks - 1, engine.selectedTrack.load()); }
        int inst()  const noexcept { return juce::jlimit (0, kDrumInsts - 1, engine.selectedInst[(size_t) track()].load()); }
        Track& trk (int t) noexcept { return project.tracks[(size_t) t]; }
        Clip& clipOf (int t) noexcept { return trk (t).clips[(size_t) trk (t).currentClip.load()]; }
        MfxSlot& fxSlot() noexcept;

        // ---- reglages
        bool describe (const ParamRef& r, ParamDef& out);          // false = n'existe pas ici
        int  get (const ParamRef& r);
        void set (const ParamRef& r, int v);                       // ecriture simple
        void setUser (const ParamRef& r, int v);                   // geste : LOCK du pas, MOTION, puis ecriture
        int  shown (const ParamRef& r);                            // valeur affichee (celle du LOCK s'il y en a un)
        juce::String text (const ParamRef& r);
        juce::String format (const ParamRef& r, int v);            // valeur lisible : Hz, ms, notes...
        void reset (const ParamRef& r);
        juce::String toId (const ParamRef& r) const;
        static ParamRef fromId (const juce::String& id);
        std::function<void()> onUserEdit;                          // un reglage du son vient de bouger

        // ---- LOCKS : potards qui n'agissent que sur un pas
        std::atomic<int> lockStep { -1 };                          // pas verrouille (-1 = LOCKS eteint)
        bool motionTarget (const ParamRef& r, int& kind, int& param, int& inst);
        static MotionLane* findLock (Clip& c, int kind, int param, int inst, bool create);
        bool motionShape (const ParamRef& r, int shape, int lenSteps);   // dessine un mouvement sur le clip
        void motionClear (const ParamRef& r);
        bool hasMotion (const ParamRef& r);
        MotionLane* activeLock (const ParamRef& r);                // LOCK que le moteur applique en ce moment
        bool movedByClip (const ParamRef& r);                      // le clip fait bouger ce reglage (LOCK ou mouvement)

        // ---- K1-K8
        std::vector<KPage> pages();
        KPage page();
        juce::String pageId = "main";
        void stepPage (int d);
        KSlot kSlot (int n);
        int  kIndexOf (const ParamRef& r);                         // 0-7 si le reglage est sous un potard K, sinon -1
        std::vector<KSlot> oscSlots();
        std::vector<KSlot> lfoSlots();
        std::vector<KSlot> voiceSlots();
        std::vector<KSlot> fxSlots (bool global);
        std::array<float, 8> kGhost;                               // position physique du potard non repris (-1 = repris)

        // ---- commandes (boutons)
        void action (const juce::String& id, bool down);
        std::function<void (const juce::String&)> onAction;        // l'interface suit
        void tapTempo();
        void toggleMute (int t);
        void toggleSolo (int t);
        void launchClip (int t, int c);
        void selectTrack (int t);

        // ---- controleur MIDI
        struct Mapping
        {
            bool note = false;
            int ch = 0, num = 0;
            juce::String target;       // reglage, "k.0" a "k.7", ou "act.xxx"
            bool relative = false;     // potard sans fin
            int last = -1;             // etat de reprise
            bool caught = false;
            ParamRef lastRef;
            int lastSet = 0;
        };
        std::vector<Mapping> maps;
        juce::String learnTarget;                                  // non vide = on attend une commande du controleur
        int learnK = -1;                                           // 0-7 : apprentissage de la suite K1-K8
        void beginLearn (const juce::String& target);
        void beginLearnK();
        void cancelLearn();
        bool learning() const { return learnTarget.isNotEmpty() || learnK >= 0; }
        void forget (const juce::String& target);
        void forgetAll();
        const Mapping* mappingFor (const juce::String& target) const;
        void loadProfileMidiMix();
        void changed();                                            // enregistre et met a jour le filtre audio
        int  mapGeneration = 0;                                    // change quand la liste bouge
        double lastActivity = 0.0;
        juce::String lastMessage;
        static juce::String describeSource (const Mapping& m);

        // thread audio : retire du flux MIDI ce qui est assigne et l'envoie a la machine
        void filterMidi (juce::MidiBuffer& midi);
        void pump();                                               // traite les messages recus

        juce::File file;                                           // Documents/RMC7/controleur.xml
        void load();
        void save();

        Project& project;
        MachineEngine& engine;

    private:
        void timerCallback() override { pump(); }
        struct Msg { uint8_t note = 0, ch = 0, num = 0, val = 0; };
        void handle (const Msg& m);
        void apply (Mapping& m, const Msg& msg);

        juce::AbstractFifo fifo { 1024 };
        std::array<Msg, 1024> fifoData;
        std::array<std::atomic<uint8_t>, 2 * 16 * 128> captured;   // [note?][canal][numero]
        std::atomic<bool> captureAll { false };
        juce::MidiBuffer scratch;
        std::vector<double> tapTimes;
    };
}
