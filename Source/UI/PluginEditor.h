#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Display.h"
#include "Panel.h"
#include "LookAndFeel.h"

namespace mcr7::ui
{
    // Facade du MCR7. La logique suit celle du MC-101 :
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
        enum class PadMode { Clip, Seq, Note, Scatter, Scene };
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
        static constexpr int kW = 1460;                 // largeur de la facade (format MC-101 : env. 2,4 x plus large que haute)
        static constexpr int kDetailH = 230;            // ecran 2 (optionnel) au-dessus
        static constexpr int kPanelH = 790;             // facade facon MC-101, avec un grand ecran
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
        std::array<int, kNumTracks> brView { 0, 0, 0, 0 }, brLoadedBank { -1, -1, -1, -1 }, brLoadedItem { -1, -1, -1, -1 };
        std::array<int, kNumTracks> brPage { 0, 0, 0, 0 };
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
        std::array<int, kNumTracks> soundClipShown { -1, -1, -1, -1 };   // Sound Src CLIP : clip dont le nom est affiche
        void syncClipSoundNames();
        std::vector<double> tapTimes;
        int blinkCounter = 0;
    };
}
