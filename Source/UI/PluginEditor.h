#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Display.h"
#include "Panel.h"
#include "LookAndFeel.h"

namespace mcr7::ui
{
    class SeqGrid; class TrackStrip; class ClipGrid; class LockList; class MixerView; class BpmBox;

    // Facade du RMC7 (v0.14). La logique suit celle du MC-101 :
    //   un bouton seul choisit ce que font les C1-C4 ou les pads,
    //   SHIFT + ce bouton ouvre son menu.
    class MCR7Editor : public juce::AudioProcessorEditor,
                       public juce::FileDragAndDropTarget,
                       private juce::Timer
    {
    public:
        explicit MCR7Editor (MCR7Processor&);
        ~MCR7Editor() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        bool keyPressed (const juce::KeyPress&) override;

    private:
        friend class SeqGrid; friend class TrackStrip; friend class ClipGrid; friend class LockList;
        friend class MixerView; friend class BpmBox;
        enum class PadMode { Clip, Seq, Note, Scatter, Scene };
        enum class View { Seq, Menu, Mixer, Files };
        enum class Bank { Sound, Env, Filter, Mod, Fx };

        // Liaison d'un potentiometre C1-C4 a un parametre
        struct KnobBinding
        {
            juce::String name;
            int min = 0, max = 127;
            std::function<int()> get;
            std::function<void (int)> set;
            std::function<juce::String (int)> format;
            int motionKind = 0, motionParam = 0;   // cible MOTION (0 = pas enregistrable)
            bool motionUsesInst = false;
            bool valid() const { return (bool) get; }
        };

        void timerCallback() override;
        void buildPanel();
        void layoutPanel();

        // etat
        int  selTrack() const;
        bool isDrum (int track) const;
        bool isLooper (int track) const;
        bool isSampler (int track) const;
        void setTrackType (int track, int type);
        void showTrackTypeMenu (int track);
        void openSoundEdit();
        void openSamplerEdit();
        void chooseSamplerFile();
        KnobBinding makeSmpKnob (int param, const juce::String& name);
        Track& track (int t) { return project.tracks[(size_t) t]; }
        Clip& currentClip (int t) { return track (t).clips[(size_t) track (t).currentClip.load()]; }
        int  selInst() const;
        bool consumeShift (const juce::ModifierKeys& mods);
        int  clipLength (int t);
        int  numPages (int t);

        // actions des boutons
        void selectTrack (int t);
        void setPadMode (PadMode m);
        void setBank (Bank b);
        void onPadPress (int pad, const juce::ModifierKeys& mods);
        void onPadRelease (int pad);
        void onValueTurn (int delta, bool fast);
        void onValueEnter();
        void exitPressed (bool shift);
        int  padToNote (int pad) const;          // -1 = touche de fonction (OCT-, OCT+, REST/TIE)
        void measurePressed (int dir, bool shift);
        void stepRecord (int pad, bool tie = false);             // enregistrement pas a pas (REC arme, a l'arret)
        void browseSound (int delta, bool category);
        void popup (const juce::String& title, const juce::String& value, int ms = 1100);
        void repaintScreens();
        void refreshChips();

        // potentiometres
        void bindKnobs();
        KnobBinding makeMfxTypeKnob();
        KnobBinding makeToneKnob (int param, const juce::String& name);
        KnobBinding makeMixKnob (int param, const juce::String& name);
        KnobBinding makeDrumKnob (int param, const juce::String& name);
        KnobBinding makeMfxKnob (bool depth);
        void recordMotion (const KnobBinding& b, int value);
        MenuTab mfxTab (std::function<MfxSlot&()> slot, bool global);
        void openMotionMenu();
        void generateMotion();
        void refreshKnobs();
        void refreshPads();
        void refreshHome();
        void refreshButtons();

        // menus
        void openMenu (std::unique_ptr<Menu> m, std::function<void()> reopen);
        void closeMenu();
        void openToneEdit();
        void openKitEdit();
        void openTrackSetting (int t);
        void openClipEdit();
        void openFxEdit();
        void openProjectMenu();
        void openTempo();
        void openNoteSetting();
        void openScatterEdit();
        void openLooperEdit();
        void openSceneEdit();
        void finishLoopRecording();
        void chooseLoopFile();
        void exportLoop (int t, int c);
        void sliceLoop (int t, int target);
        void openStepRange();
        void scatterPad (int pad);
        void openRecSetting();
        void openCopyMenu();
        void openUtility();
        void comingSoon (const juce::String& what, const juce::String& version);

        // fichiers
        void chooseSample (int t, int inst, int layer);
        void choosePcm (int t, int partial);
        void saveToneFile();
        void loadToneFile();
        void saveKitFile();
        void loadKitFile();
        juce::File userFolder (const juce::String& sub) const;
        void saveProjectAs();
        void loadProject();
        void loadProjectFile (const juce::File& f);
        void renameProject();
        void tapTempo();

        MCR7Processor& proc;
        Project& project;
        MachineEngine& engine;
        LookAndFeel lnf;

        juce::Component content;   // facade a taille fixe, mise a l'echelle
        static constexpr int kFaderX = 298, kFaderW = 80;   // 6 colonnes de faders
        static constexpr int kCtrlX  = 788;                  // debut de la zone CONTROL
        static constexpr int kW = 1600;                 // facade v0.14 (format large, comme PROTEON)
        static constexpr int kDetailH = 230;            // ecran 2 (plus utilise)
        static constexpr int kPanelH = 960;
        bool showDetail = false;                        // bouton ECRAN 2
        int curH() const { return kPanelH + (showDetail ? kDetailH : 0); }
        int panelTop() const { return showDetail ? kDetailH : 0; }
        void applyWindowSize (int preferredWidth);
        void toggleDetail();

        Display mainScreen { Display::Mode::Big };
        Display detailScreen { Display::Mode::Detail };
        ValueDial valueDial;
        Knob volumeKnob;
        PanelButton btnExit { "EXIT", "TAP" }, btnShift { "SHIFT" };
        std::array<Knob, 4> cKnobs;
        PanelButton btnSound { "SOUND", "EDIT" }, btnFilter { "FILTER", "UTILITY" },
                    btnMod { "MOD", "MOTION" }, btnFx { "FX", "COPY" }, btnEnv { "ENV" };
        Knob fxPrm, fxDepth;
        PanelButton btnMfx { "MULTI FX", "EDIT" };
        PanelButton btnDetail { "ECRAN 2" };
        PanelButton btnUp { "" }, btnDown { "" }, btnLeft { "" }, btnRight { "" }, btnEnter { "ENTER" };
        void arrowPressed (int dx, int dy, bool alt);

        // ecoute des sons : on essaie, ENTER garde, sortir de la page remet le son d'avant
        struct Audition
        {
            bool active = false;
            juce::ValueTree original;
            SampleData* smp = nullptr;
            juce::String smpName;
            int bank = -1, item = -1;
        };
        std::array<Audition, kNumTracks> audition;
        void commitAudition();
        void cancelAudition (int track);
        void cancelAllAuditions();
        PanelButton btnTrackEdit { "EDIT" }, btnMeasEdit { "EDIT" };
        std::array<juce::Slider, kNumTracks> faders;
        std::array<std::unique_ptr<PanelButton>, kNumTracks> trackSel;
        PanelButton btnMeasPrev { "<" }, btnMeasNext { ">" };
        PanelButton btnProject { "PROJECT", "CLEAR" }, btnTempo { "TEMPO", "WRITE" };
        PanelButton btnRec { "REC", "SETTING" }, btnPlay { "PLAY" };
        PanelButton btnClip { "CLIP", "EDIT" }, btnSeq { "SEQ", "F/L" },
                    btnNote { "NOTE", "SETTING" }, btnScatter { "SCATTER", "EDIT" };
        std::array<std::unique_ptr<Pad>, kNumPads> pads;

        // enregistrement pas a pas
        int stepCursor = 0;
        int lastStepRec = -1;
        // navigateur de sons (banques / sons), pense pour la souris
        struct BrowserEntry { juce::String name; int preset = -1; juce::String file; };
        struct BrowserBank { juce::String name; std::vector<BrowserEntry> items; };
        std::vector<BrowserBank> brBanks;
        int brBanksType = -1, brBanksTrack = -1;
        std::array<int, kNumTracks> brView {}, brLoadedBank { -1, -1, -1, -1, -1, -1 }, brLoadedItem { -1, -1, -1, -1, -1, -1 };
        std::array<int, kNumTracks> brPage {};
        void rebuildBrowser (bool force = false);
        void browserLoad (int bank, int item);
        void browserStep (int what, int delta);
        void refreshBrowser();
        // onglets de navigation de l'ecran
        int navSel = 0;
        void navigate (int tab);
        juce::StringArray userTones, userKits;
        void scanUserFiles();

        std::unique_ptr<Menu> menu;
        std::function<void()> menuReopen;
        std::unique_ptr<juce::FileChooser> chooser;

        std::array<KnobBinding, 4> knobBindings;
        bool shiftLatched = false;
        PadMode padMode = PadMode::Clip;
        PadMode padModeBeforeScatter = PadMode::Note;
        Bank bank = Bank::Sound;
        int page = 0;
        int stepSel = -1;           // pas en cours d'edition (STEP EDIT)
        int selPartial = 0;         // partial edite (TONE EDIT)
        int selLayer = 0;           // couche editee (KIT EDIT)
        bool pendingReopen = false; // le menu doit etre reconstruit (type de MFX change)
        int lastGlobalMfxType = -1;
        // MOTION DESIGNER
        int dsgDest = 0, dsgForm = 0, dsgLen = 16, dsgMin = 0, dsgMax = 127;
        bool clearLatch = false;
        bool copyPending = false;
        int copyTrack = 0, copyClip = 0;
        std::array<int, kNumPads> heldNotes {};
        std::array<bool, kNumPads> padHeld {};
        int lastGeneration = -1;
        std::array<int, kNumTracks> soundClipShown { -1, -1, -1, -1, -1, -1 };   // Sound Src CLIP : clip dont le nom est affiche
        void syncClipSoundNames();
        std::vector<double> tapTimes;
        int blinkCounter = 0;

        // ================================================================ v0.14 : atelier
        View view = View::Seq, lastView = View::Seq;
        void showView (View v);
        std::unique_ptr<SeqGrid> seqGrid;
        std::unique_ptr<MixerView> mixerView;
        std::array<std::unique_ptr<TrackStrip>, kNumTracks> strips;
        std::unique_ptr<ClipGrid> clipGrid;
        std::unique_ptr<LockList> lockList;
        std::unique_ptr<BpmBox> bpmBox;
        PanelButton btnStop { "" }, btnTap { "TAP" }, btnUndo { "ANNULER" }, btnRedo { "REFAIRE" },
                    btnOpen { "OUVRIR" }, btnSave { "SAUVER" }, btnScenePads { "SCENES" },
                    btnTrig { "TRIG" }, btnLocks { "LOCKS" }, btnGenerate { "GENERER" }, btnFill { "FILL" },
                    btnMotion { "MOTION" }, btnRange { "DEBUT/FIN" };
        std::array<std::unique_ptr<PanelButton>, 4> scopeBtns;
        std::array<std::unique_ptr<PanelButton>, 8> editBtns;
        juce::Label helpLine;
        std::array<Knob, 8> stepKnobs;
        struct StepKnob { juce::String name; int min = 0, max = 127; std::function<int()> get; std::function<void (int)> set;
                          std::function<juce::String (int)> fmt; bool valid() const { return (bool) get; } };
        std::array<StepKnob, 8> stepBindings;
        void bindStepKnobs();
        void refreshStepPanel();
        void refreshHelp();

        // pas choisi dans la grille (et ligne : instrument DRUM / note TONE)
        int gridStep = -1;
        int gridNote = 60;          // note choisie (piano roll)
        int rollBase = 48;          // note du bas du piano roll
        bool lockMode = false;      // LOCKS : C1-C4 n'agissent que sur le pas choisi
        bool lockDragging = false;
        int editScope = 1;          // 0 PAS, 1 LIGNE, 2 PISTE, 3 SCENE
        int selScene = 0;

        // verrous de pas (LOCKS) : lignes de MOTION marquees lock
        MotionLane* findLock (Clip& c, int kind, int param, int inst, bool create);
        int  lockValue (int kind, int param, int inst) ;   // valeur au pas choisi (kEmpty = aucune)
        void setLock (int kind, int param, int inst, int value);
        void clearLock (MotionLane& lane, int step);
        bool stepHasLock (const Clip& c, int step, int inst) const;

        // edition
        void editAction (int action);      // 0 COPIER 1 COLLER 2 EFFACER 3 VIDER 4 <DECALER 5 DECALER> 6 INVERSER 7 DOUBLER
        void showGenerateMenu();
        void generate (int kind, int amount);
        struct Clipboard
        {
            int kind = -1;                                  // 0 pas, 1 ligne, 2 piste, 3 scene
            bool drum = false;
            std::array<uint8_t, kDrumInsts * 5> col {};     // pas DRUM (vel, mte, sub, sta, cond)
            std::array<int, kNotesPerStep * 3 + 5> step {}; // pas TONE
            std::vector<std::array<int, 5>> row;            // ligne DRUM
            std::unique_ptr<Clip> clip;
            std::array<int8_t, kNumTracks> scene {};
        } clipboard;

        // annuler / refaire (64 fois)
        struct Undo { int track = 0, clip = 0; std::unique_ptr<Clip> data; };
        std::vector<Undo> undoStack, redoStack;
        void pushUndo (int track);
        void undo();
        void redo();
        void launchClip (int t, int c);
        void toggleMute (int t);
        void toggleSolo (int t);
        juce::File lastProjectFile;
    };
}
