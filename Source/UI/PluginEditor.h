#pragma once

#include "PluginProcessor.h"
#include "Widgets.h"

// Fenetre du RMC7 (v0.14.1) :
//   en haut le transport, a gauche pistes / clips / scenes, au centre un grand ecran a 4 onglets,
//   dessous les 8 potards K1-K8 (souris et controleur) et la bande de jeu.

namespace mcr7::ui
{
    class TrackStrip;
    class ClipGrid;
    class SceneGrid;
    class BpmBox;
    class PlayBand;
    class SequencePage;
    class SoundPage;
    class MixerPage;
    class FilesPage;
    class ControlPanel;

    const char* versionString();

    class MCR7Editor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
    {
    public:
        explicit MCR7Editor (MCR7Processor&);
        ~MCR7Editor() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int x, int y) override;

        static constexpr int kW = 1600, kH = 960;

        MCR7Processor& proc;
        Project& project;
        MachineEngine& engine;
        ControlSurface& control;

        // ---- onglets
        enum class View { Seq, Sound, Mixer, Files };
        View view = View::Seq;
        void setView (View v);
        void showControlPanel (bool on);
        void refreshAll();                       // met tout a jour maintenant (sans attendre le minuteur)

        // ---- etat
        int  selTrack() const { return control.track(); }
        int  selInst() const  { return control.inst(); }
        Track& track (int t) { return project.tracks[(size_t) t]; }
        Clip& currentClip (int t) { return control.clipOf (t); }
        bool isDrum (int t) const    { return project.tracks[(size_t) t].type.load() == Choices::TrackDrum; }
        bool isLooper (int t) const  { return project.tracks[(size_t) t].type.load() == Choices::TrackLooper; }
        bool isSampler (int t) const { return project.tracks[(size_t) t].type.load() == Choices::TrackSampler; }
        juce::String soundName (int t);
        juce::String typeName (int t) const;
        void selectTrack (int t);
        void setTrackType (int t, int type);
        void showTrackTypeMenu (int t);
        void popup (const juce::String& title, const juce::String& value, int ms = 900);

        // ---- potards K1-K8
        std::array<KSlot, 8> kSlots;             // ce que pilotent les 8 potards en ce moment
        void setKPage (const juce::String& id);

        // ---- controleur : menus du clic droit
        void showParamMenu (const ParamRef& r, const juce::String& name, const juce::String& target);
        void showActionMenu (const juce::String& id, const juce::String& name);
        juce::String targetName (const juce::String& target);

        // ---- jeu
        void playNote (int note, int vel, bool on);
        void stepEnter (int note, int vel);      // REC arme a l'arret : ecriture pas a pas

        // ---- sequenceur (EditorSequence.cpp)
        int page = 0, gridStep = -1, gridNote = 48, rollBase = 45;
        int editScope = 1;
        bool lockMode = false;
        void toggleLocks();
        int clipLength (int t) { return currentClip (t).settings.get (ClipP::StepLen); }
        int numPages (int t)   { return juce::jmax (1, (clipLength (t) + kStepsPerPage - 1) / kStepsPerPage); }
        struct StepKnob { juce::String name; int min = 0, max = 127, def = 0; std::function<int()> get; std::function<void (int)> set;
                          std::function<juce::String (int)> fmt; bool valid() const { return (bool) get; } };
        std::array<StepKnob, 8> stepBindings;
        void bindStepKnobs();
        juce::String stepLabel (int i);
        int  lockValue (int kind, int param, int inst);
        void setLock (int kind, int param, int inst, int value);
        void clearLock (MotionLane& lane, int step);
        bool stepHasLock (const Clip& c, int step, int inst) const;
        void editAction (int action);
        void showGenerateMenu();
        void generate (int kind, int amount);
        void pushUndo (int track);
        void undo();
        void redo();

        // ---- banques et fichiers (EditorFiles.cpp)
        struct Audition
        {
            bool active = false;
            juce::ValueTree original;
            SampleData* smp = nullptr;
            juce::String smpName;
            int bank = -1, item = -1;
        };
        std::array<Audition, kNumTracks> audition;
        void commitAudition (bool silent = false);
        void cancelAudition (int t);
        void cancelAllAuditions();
        struct BrowserEntry { juce::String name; int preset = -1; juce::String file; };
        struct BrowserBank { juce::String name; std::vector<BrowserEntry> items; };
        std::vector<BrowserBank> brBanks;
        int brBanksType = -1, brBanksTrack = -1;
        std::array<int, kNumTracks> brView {}, brLoadedBank { -1, -1, -1, -1, -1, -1 }, brLoadedItem { -1, -1, -1, -1, -1, -1 };
        std::array<int, kNumTracks> brPage {};
        void scanUserFiles();
        void rebuildBrowser (bool force = false);
        void browserLoad (int bank, int item);
        void browserStep (int what, int delta);   // 0 = banque, 1 = son, 2 = page
        juce::File userFolder (const juce::String& sub) const;
        void chooseSamplerFile();
        void chooseLoopFile();
        void chooseSample (int t, int inst, int layer);
        void choosePcm (int t, int partial);
        void saveToneFile();
        void loadToneFile();
        void saveKitFile();
        void loadKitFile();
        void sliceLoop (int t, int dst);
        void finishLoopRecording();
        void saveProjectAs();
        void saveProject();
        void loadProject();
        void loadProjectFile (const juce::File& f);
        void renameProject();
        void newProject();

    private:
        void timerCallback() override;
        void buildTop();
        void layout();
        void applyWindowSize (int preferredWidth);
        void showProjectMenu();
        void syncClipSoundNames();
        void refreshHelp();
        void paintTop (juce::Graphics&);

        LookAndFeel lnf;
        struct Content : public juce::Component
        {
            explicit Content (MCR7Editor& e) : ed (e) {}
            void paint (juce::Graphics& g) override { ed.paintTop (g); }
            MCR7Editor& ed;
        } content { *this };

        PanelButton btnStop, btnPlay, btnRec, btnTap { "TAP" }, btnUndo { "ANNULER" }, btnRedo { "REFAIRE" }, btnOpen { "OUVRIR" }, btnSave { "SAUVER" },
                    btnProject { "PROJET" }, btnControl { "CONTROLEUR" };
        std::array<PanelButton, 4> tabs;
        PanelButton btnPlayMode { "JOUER" }, btnScatter { "SCATTER" }, btnOctDown { "OCT -" }, btnOctUp { "OCT +" };
        juce::OwnedArray<PanelButton> chips;
        std::vector<KPage> chipPages;
        std::unique_ptr<BpmBox> bpmBox;
        juce::OwnedArray<TrackStrip> strips;
        std::unique_ptr<ClipGrid> clipGrid;
        std::unique_ptr<SceneGrid> sceneGrid;
        juce::OwnedArray<Dial> chainDials, kDials;
        juce::OwnedArray<ParamDial> playDials;
        std::unique_ptr<SequencePage> seqPage;
        std::unique_ptr<SoundPage> soundPage;
        std::unique_ptr<MixerPage> mixerPage;
        std::unique_ptr<FilesPage> filesPage;
        std::unique_ptr<ControlPanel> controlPanel;
        std::unique_ptr<PlayBand> playBand;
        juce::Label helpLine;
        juce::TooltipWindow* tips = nullptr;

        juce::String msgTitle, msgValue;
        double msgUntil = 0.0;
        juce::String soundPageId { "main" };
        int playDialsType = -1;
        void buildPlayDials();
        void updateChips();

        struct Undo { int track = 0, clip = 0; std::unique_ptr<Clip> data; };
        std::vector<Undo> undoStack, redoStack;
        struct Clipboard
        {
            int kind = -1;                                  // 0 pas, 1 ligne, 2 piste, 3 scene
            bool drum = false;
            std::array<uint8_t, kDrumInsts * 5> col {};     // pas DRUM (vel, mte, sub, sta, cond)
            std::array<int, 17> step {};                    // pas TONE
            std::vector<std::array<int, 5>> row;            // ligne DRUM
            std::unique_ptr<Clip> clip;                     // piste
            std::array<int8_t, kNumTracks> scene {};
        } clipboard;

        juce::StringArray userTones, userKits;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::File lastProjectFile;
        std::array<int, kNumTracks> soundClipShown {};
        int lastGeneration = -1, lastTrack = -1, blinkCounter = 0;
        bool resizingSelf = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MCR7Editor)
    };
}
