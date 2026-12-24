#include "PluginEditor.h"
#include "Workspace.h"
#include "Core/Presets.h"
#include "Engine/Mfx.h"

namespace mcr7::ui
{
    namespace
    {
        juce::String noteName (int n)
        {
            if (n < 0) return "---";
            return juce::MidiMessage::getMidiNoteName (n, true, true, 4);
        }

        bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buf, double sampleRate)
        {
            juce::WavAudioFormat wav;
            if (auto out = file.createOutputStream())
            {
                std::unique_ptr<juce::OutputStream> os (out.release());
                auto opts = juce::AudioFormatWriterOptions().withSampleRate (sampleRate)
                                .withNumChannels (buf.getNumChannels()).withBitsPerSample (24);
                if (auto writer = wav.createWriterFor (os, opts))
                    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            }
            return false;
        }

        const char* trackTypeName (int type)
        {
            switch (type)
            {
                case Choices::TrackDrum:    return "DRUM";
                case Choices::TrackLooper:  return "LOOPER";
                case Choices::TrackSampler: return "SAMPLER";
                default:                    return "TONE";
            }
        }

        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }

        // dossier de travail : Documents/RMC7 (on y recopie l'ancien Documents/MCR7 la premiere fois)
        juce::File rmc7Dir()
        {
            const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
            auto dir = docs.getChildFile ("RMC7");
            static bool checked = false;
            if (! checked)
            {
                checked = true;
                const auto old = docs.getChildFile ("MCR7");
                if (! dir.exists() && old.isDirectory()) old.copyDirectoryTo (dir);
            }
            dir.createDirectory();
            return dir;
        }
    }

    // ===================================================================== construction
    MCR7Editor::MCR7Editor (MCR7Processor& p)
        : AudioProcessorEditor (p), proc (p), project (p.getProject()), engine (p.getEngine())
    {
        setLookAndFeel (&lnf);
        addAndMakeVisible (content);
        content.setSize (kW, curH());
        buildPanel();

        setResizable (true, true);
        applyWindowSize (kW);
        setWantsKeyboardFocus (true);

        scanUserFiles();
        bindKnobs();
        startTimerHz (30);
    }

    void MCR7Editor::applyWindowSize (int preferredWidth)
    {
        // la fenetre garde le format de la machine et tient dans l'ecran (mise a l'echelle Windows comprise)
        double maxW = 1800.0, maxH = 1000.0;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            maxW = d->userArea.getWidth() * 0.96;
            maxH = (d->userArea.getHeight() - 70) * 0.96;   // barre de titre de la fenetre du plugin
        }
        const double ratio = (double) kW / (double) curH();
        double w = juce::jmin ((double) preferredWidth, maxW, maxH * ratio);
        w = juce::jmax (w, kW * 0.35);
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio (ratio);
            c->setSizeLimits ((int) (kW * 0.35), (int) (curH() * 0.35), (int) juce::jmax (w, maxW), (int) juce::jmax (w / ratio, maxH));
        }
        content.setSize (kW, curH());
        setSize ((int) w, (int) std::lround (w / ratio));
    }

    void MCR7Editor::toggleDetail()
    {
        showDetail = ! showDetail;
        detailScreen.setVisible (showDetail);
        layoutPanel();
        applyWindowSize (getWidth());
        repaint();
    }

    MCR7Editor::~MCR7Editor()
    {
        cancelAllAuditions();
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void MCR7Editor::buildPanel()
    {
        // ---- ecrans
        for (auto* scr : { &mainScreen, &detailScreen })
        {
            content.addAndMakeVisible (*scr);
            scr->onTabClicked = [this] (int t) { if (menu) { menu->setTab (t); bindKnobs(); repaintScreens(); } };
            scr->onRowClicked = [this] (int r)
            {
                if (! menu) return;
                if (menu->row == r) { onValueEnter(); return; }   // deuxieme clic = ENTER
                menu->row = r;
                bindKnobs();
                repaintScreens();
            };
            scr->onWheel = [this] (int d)
            {
                if (menu) { menu->moveRow (-d); bindKnobs(); repaintScreens(); }
                else browserStep (2, -d);   // molette de la souris sur le navigateur : pages
            };
            scr->onRowValue = [this] (int row, int d)
            {
                if (! menu) return;
                menu->row = row;
                if (auto* it = menu->selected()) if (it->change) it->change (d);
                bindKnobs();
                repaintScreens();
            };
            scr->onNavClicked   = [this] (int i) { navigate (i); };
            scr->onTrackClicked = [this] (int t) { selectTrack (t); refreshBrowser(); repaintScreens(); };
            scr->onTrackRightClicked = [this] (int t) { selectTrack (t); showTrackTypeMenu (t); };
            scr->onBankClicked  = [this] (int b)
            {
                const int t = selTrack();
                brView[(size_t) t] = b;
                brPage[(size_t) t] = 0;
                refreshBrowser();
                repaintScreens();
            };
            scr->onItemClicked  = [this] (int i)
            {
                // 1er clic = on ecoute ; 2e clic sur le meme son = on le garde (comme ENTER)
                const int t = selTrack(), b = brView[(size_t) t];
                if (audition[(size_t) t].active && brLoadedBank[(size_t) t] == b && brLoadedItem[(size_t) t] == i) commitAudition();
                else browserLoad (b, i);
            };
            scr->onBrowseStep   = [this] (int what, int d) { browserStep (what, d); };
            scr->onChipClicked = [this] (int i)
            {
                if (! menu) return;
                if (menu->title.startsWith ("TONE EDIT"))
                {
                    auto& tn = track (selTrack()).tone;
                    if (selPartial == i)   // deuxieme clic : allume / eteint le partial
                        tn.setP (i, PartialP::Switch, tn.getP (i, PartialP::Switch) == 1 ? 0 : 1);
                    selPartial = i;
                }
                else if (menu->title.startsWith ("KIT EDIT"))
                    selLayer = i;
                bindKnobs();
                repaintScreens();
            };
        }

        content.addAndMakeVisible (valueDial);
        valueDial.onTurn  = [this] (int d, bool fast) { onValueTurn (d, fast); };
        valueDial.onEnter = [this] { onValueEnter(); };

        // VALUE devient trois boutons : +, -, ENTER
        btnUp.symbol = "up"; btnDown.symbol = "down"; btnLeft.symbol = "left"; btnRight.symbol = "right";
        for (auto* b : { &btnUp, &btnDown, &btnLeft, &btnRight, &btnEnter, &btnTrackEdit, &btnMeasEdit })
            content.addAndMakeVisible (*b);
        // fleches : clic droit = ancienne fonction de VALUE (instrument en SEQ batterie, longueur de boucle, scatter)
        btnUp.onClick    = [this] (const juce::ModifierKeys& m) { arrowPressed (0, -1, m.isPopupMenu()); };
        btnDown.onClick  = [this] (const juce::ModifierKeys& m) { arrowPressed (0,  1, m.isPopupMenu()); };
        btnLeft.onClick  = [this] (const juce::ModifierKeys& m) { arrowPressed (-1, 0, m.isPopupMenu()); };
        btnRight.onClick = [this] (const juce::ModifierKeys& m) { arrowPressed (1,  0, m.isPopupMenu()); };
        btnEnter.onClick   = [this] (const juce::ModifierKeys&) { onValueEnter(); };
        btnTrackEdit.onClick = [this] (const juce::ModifierKeys&) { openTrackSetting (selTrack()); navSel = 3; };
        btnMeasEdit.onClick  = [this] (const juce::ModifierKeys&) { openClipEdit(); navSel = 2; };

        for (auto* b : { &btnExit, &btnShift, &btnSound, &btnEnv, &btnFilter, &btnMod, &btnFx, &btnMfx,
                         &btnMeasPrev, &btnMeasNext, &btnProject, &btnTempo, &btnRec, &btnPlay,
                         &btnClip, &btnSeq, &btnNote, &btnScatter, &btnDetail })
            content.addAndMakeVisible (*b);
        btnDetail.onClick = [this] (const juce::ModifierKeys&) { toggleDetail(); };

        btnPlay.symbol = "play";
        btnRec.symbol = "rec";
        btnPlay.ledColour = juce::Colour (0xff4cd964);
        btnRec.ledColour = juce::Colour (0xffff3b30);

        btnShift.onClick = [this] (const juce::ModifierKeys&) { shiftLatched = ! shiftLatched; refreshButtons(); };
        btnExit.onClick  = [this] (const juce::ModifierKeys& m) { exitPressed (consumeShift (m)); };

        auto bankButton = [this] (PanelButton& b, Bank bk, std::function<void()> shiftFn)
        {
            b.onClick = [this, bk, shiftFn] (const juce::ModifierKeys& m)
            {
                if (consumeShift (m)) shiftFn();
                else setBank (bk);
            };
        };
        bankButton (btnSound,  Bank::Sound,  [this] { openSoundEdit(); });
        bankButton (btnEnv,    Bank::Env,    [this] { setBank (Bank::Env); });
        bankButton (btnFilter, Bank::Filter, [this] { openUtility(); });
        bankButton (btnMod,    Bank::Mod,    [this] { openMotionMenu(); });
        bankButton (btnFx,     Bank::Fx,     [this] { openCopyMenu(); });

        btnMfx.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openFxEdit(); return; }
            const bool on = ! project.globalMfxOn.load();
            const int gt = project.globalMfx.type.load();
            // les loopers partent quand on allume MULTI FX, et s'arretent quand on l'eteint
            if (gt == Mfx::DjfxLooper) Mfx::setParam (project.globalMfx, 2, on ? 1 : 0);
            if (gt == Mfx::BpmLooper)  Mfx::setParam (project.globalMfx, 1, on ? 1 : 0);
            project.globalMfxOn.store (on);
            popup ("MULTI FX", juce::String (Mfx::info (gt).name) + (on ? "  ON" : "  OFF"), 900);
            refreshButtons();
        };

        btnMeasPrev.onClick = [this] (const juce::ModifierKeys& m) { measurePressed (-1, consumeShift (m)); };
        btnMeasNext.onClick = [this] (const juce::ModifierKeys& m) { measurePressed (1, consumeShift (m)); };

        btnProject.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m))
            {
                clearLatch = ! clearLatch;
                if (clearLatch) popup ("CLEAR", "Appuie sur un pad", 1500);
                refreshButtons();
            }
            else openProjectMenu();
        };
        btnTempo.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) saveProjectAs();
            else openTempo();
        };
        btnRec.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openRecSetting(); return; }
            if (isLooper (selTrack()))
            {
                // piste LOOPER : enregistre une boucle des la prochaine mesure
                const int st = engine.loopState.load();
                UiEvent e;
                e.track = (int8_t) selTrack();
                if (st == MachineEngine::LoopArmed || st == MachineEngine::LoopRecording)
                {
                    e.kind = UiEvent::LoopCancel;
                    popup ("LOOPER", "ENREGISTREMENT ANNULE", 900);
                }
                else
                {
                    auto& tr = track (selTrack());
                    e.kind = UiEvent::LoopRec;
                    e.a = (int16_t) tr.currentClip.load();
                    const int bars = tr.clips[(size_t) tr.currentClip.load()].settings.get (ClipP::LoopBars);
                    const bool od = tr.clips[(size_t) tr.currentClip.load()].loop.load() != nullptr
                                 && tr.mix.get (TrackP::LoopRecMode) == Choices::LoopOverdub;
                    popup (od ? "LOOPER OVERDUB" : "LOOPER REC", juce::String (bars) + (bars > 1 ? " MESURES" : " MESURE")
                           + (engine.playing.load() ? " : mesure suivante" : " : lance PLAY"), 1500);
                }
                engine.push (e);
                refreshButtons();
                return;
            }
            engine.recArmed.store (! engine.recArmed.load());
            if (engine.recArmed.load() && ! engine.playing.load() && padMode == PadMode::Note && ! isDrum (selTrack()))
            {
                stepCursor = 0;
                lastStepRec = -1;
                popup ("STEP REC", "pads = notes, REST/TIE = avancer", 1500);
            }
            refreshButtons();
        };
        btnPlay.onClick = [this] (const juce::ModifierKeys&)
        {
            if (proc.hostIsPlaying())
            {
                popup ("TRANSPORT", "Pilote par l'hote");
                return;
            }
            UiEvent e; e.kind = UiEvent::TogglePlay;
            engine.push (e);
        };

        btnClip.onClick    = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { if (padMode == PadMode::Scene) openSceneEdit(); else openClipEdit(); return; }
            // CLIP une deuxieme fois : les pads deviennent les 16 SCENES
            if (padMode == PadMode::Clip)
            {
                setPadMode (PadMode::Scene);
                popup ("SCENE", "clic = rappeler   clic droit = memoriser", 1400);
            }
            else setPadMode (PadMode::Clip);
        };
        btnSeq.onClick     = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) openStepRange(); else setPadMode (PadMode::Seq); };
        btnNote.onClick    = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) openNoteSetting(); else setPadMode (PadMode::Note); };
        btnScatter.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openScatterEdit(); return; }
            if (padMode == PadMode::Scatter)
            {
                // deuxieme appui : coupe le SCATTER et revient au mode de pads precedent
                project.scatterOn.store (false);
                setPadMode (padModeBeforeScatter);
            }
            else
            {
                padModeBeforeScatter = padMode;
                setPadMode (PadMode::Scatter);
                popup ("SCATTER", "pads 1-10 : type   + - : profondeur   pad 16 : OFF", 1400);
            }
        };

        // ---- C1-C4
        for (int i = 0; i < 4; ++i)
        {
            auto& k = cKnobs[(size_t) i];
            k.caption = "C" + juce::String (i + 1);
            k.captionAbove = true;
            content.addAndMakeVisible (k);
            k.slider.onValueChange = [this, i]
            {
                auto& b = knobBindings[(size_t) i];
                if (! b.valid()) return;
                const int v = (int) std::lround (cKnobs[(size_t) i].slider.getValue());
                if (lockMode && gridStep >= 0 && ! menu && b.motionKind != 0)
                {
                    // LOCKS : la valeur ne vaut que pour le pas choisi
                    const int inst = b.motionUsesInst ? selInst() : 0;
                    if (v != lockValue (b.motionKind, b.motionParam, inst))
                    {
                        if (! cKnobs[(size_t) i].slider.isMouseButtonDown() || ! lockDragging) pushUndo (selTrack());
                        lockDragging = cKnobs[(size_t) i].slider.isMouseButtonDown();
                        setLock (b.motionKind, b.motionParam, inst, v);
                        popup ("LOCK PAS " + juce::String (gridStep + 1), b.name + " " + b.format (v), 700);
                    }
                    return;
                }
                if (v != b.get())
                {
                    b.set (v);
                    recordMotion (b, b.get());
                    if (menu)
                    {
                        menu->row = menu->pageFirst() + i;   // le reglage touche devient le reglage choisi
                        repaintScreens();
                    }
                    else
                        popup (b.name, b.format (b.get()), 900);
                }
            };
        }

        // ---- FX PRM / FX DEPTH : les deux parametres principaux du MULTI FX global
        auto setupFxKnob = [this] (Knob& k, const juce::String& caption, bool depth)
        {
            k.caption = caption;
            k.slider.setRange (0, 127, 1);
            k.slider.onValueChange = [this, &k, depth]
            {
                auto& slot = project.globalMfx;
                const auto& ti = Mfx::info (slot.type.load());
                const int idx = depth ? ti.depth : ti.prm;
                if (idx < 0) return;
                const int v = (int) std::lround (k.slider.getValue());
                if (v == slot.get (idx)) return;
                Mfx::setParam (slot, idx, v);
                popup (juce::String (ti.name) + " : " + ti.params[idx].name, formatParam (ti.params[idx], slot.get (idx)), 900);
            };
            content.addAndMakeVisible (k);
        };
        setupFxKnob (fxPrm, "FX PRM", false);
        setupFxKnob (fxDepth, "FX DEPTH", true);

        // ---- VOLUME (niveau general)
        volumeKnob.caption = "VOLUME";
        volumeKnob.slider.setRange (0, 127, 1);
        volumeKnob.slider.setValue (project.global.get (GlobalP::ProjLevel), juce::dontSendNotification);
        volumeKnob.slider.onValueChange = [this]
        {
            project.global.set (globalDefs, GlobalP::ProjLevel, (int) volumeKnob.slider.getValue());
            popup ("VOLUME", juce::String (project.global.get (GlobalP::ProjLevel)), 700);
        };
        content.addAndMakeVisible (volumeKnob);

        // ---- faders + TRACK SEL
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& f = faders[(size_t) t];
            f.setSliderStyle (juce::Slider::LinearVertical);
            f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            f.setRange (0, 127, 1);
            f.setColour (juce::Slider::trackColourId, Colours::track (t));
            f.setValue (track (t).mix.get (TrackP::Level), juce::dontSendNotification);
            f.onValueChange = [this, t]
            {
                track (t).mix.set (trackDefs, TrackP::Level, (int) faders[(size_t) t].getValue());
                popup ("TRACK " + juce::String (t + 1) + " LEVEL", juce::String (track (t).mix.get (TrackP::Level)), 700);
            };
            content.addAndMakeVisible (f);

            auto b = std::make_unique<PanelButton> (juce::String (t + 1));
            b->ledColour = Colours::track (t);
            b->onClick = [this, t] (const juce::ModifierKeys& m)
            {
                if (m.isPopupMenu())
                {
                    UiEvent e; e.kind = UiEvent::ToggleTrack; e.track = (int8_t) t;
                    engine.push (e);
                    return;
                }
                if (consumeShift (m)) { selectTrack (t); openTrackSetting (t); }
                else selectTrack (t);
            };
            content.addAndMakeVisible (*b);
            trackSel[(size_t) t] = std::move (b);
        }

        // ---- pads (2 rangees de 8, comme sur la machine)
        static const char* printed[16] = { "OCT-", "C#", "D#", "REST/TIE", "F#", "G#", "A#", "OCT+",
                                           "C", "D", "E", "F", "G", "A", "B", "C" };
        for (int i = 0; i < kNumPads; ++i)
        {
            auto pad = std::make_unique<Pad> (i);
            pad->printed = printed[i];
            pad->onPress   = [this] (int idx, const juce::ModifierKeys& m) { onPadPress (idx, m); };
            pad->onRelease = [this] (int idx) { onPadRelease (idx); };
            content.addAndMakeVisible (*pad);
            pads[(size_t) i] = std::move (pad);
        }

        // la deuxieme fonction de chaque bouton (ancienne fonction SHIFT) a son propre petit bouton
        for (auto* b : { &btnExit, &btnSound, &btnFilter, &btnMod, &btnFx, &btnMfx, &btnProject, &btnTempo,
                         &btnRec, &btnClip, &btnSeq, &btnNote, &btnScatter })
            b->onSubClick = [this, b]
            {
                shiftLatched = true;
                if (b->onClick) b->onClick ({});
                shiftLatched = false;
                refreshButtons();
            };

        // ================================================================ v0.14 : l'atelier
        for (auto* b : { &btnExit, &btnSound, &btnFilter, &btnMod, &btnFx, &btnMfx, &btnProject, &btnTempo,
                         &btnRec, &btnClip, &btnSeq, &btnNote, &btnScatter })
            b->shiftLabel = {};
        btnNote.label = "JOUER"; btnSeq.label = "PAS"; btnClip.label = "CLIPS"; btnMfx.label = "EFFET GENERAL ON/OFF";
        btnPlay.ledColour = Colours::accent;
        btnRec.ledColour = Colours::accent;
        btnStop.symbol = "stop";
        for (juce::Component* c : { (juce::Component*) &btnShift, (juce::Component*) &btnExit, (juce::Component*) &btnTempo,
                                    (juce::Component*) &btnProject, (juce::Component*) &btnMeasPrev, (juce::Component*) &btnMeasNext,
                                    (juce::Component*) &btnTrackEdit, (juce::Component*) &btnMeasEdit, (juce::Component*) &btnUp,
                                    (juce::Component*) &btnDown, (juce::Component*) &btnLeft, (juce::Component*) &btnRight,
                                    (juce::Component*) &btnEnter, (juce::Component*) &btnDetail, (juce::Component*) &valueDial,
                                    (juce::Component*) &detailScreen })
            c->setVisible (false);
        for (auto& b : trackSel) b->setVisible (false);

        seqGrid = std::make_unique<SeqGrid> (*this);
        mainScreen.addChildComponent (*seqGrid);
        mixerView = std::make_unique<MixerView> (*this);
        mainScreen.addChildComponent (*mixerView);
        for (auto& f : faders) mixerView->addAndMakeVisible (f);
        mixerView->addAndMakeVisible (btnMfx);
        mixerView->addAndMakeVisible (fxPrm);
        mixerView->addAndMakeVisible (fxDepth);
        for (int t = 0; t < kNumTracks; ++t)
        {
            strips[(size_t) t] = std::make_unique<TrackStrip> (*this, t);
            strips[(size_t) t]->setTooltip ("Clic = choisir la piste   clic droit = son type (TONE, DRUM, SAMPLER, LOOPER)   S = solo   M = muet");
            content.addAndMakeVisible (*strips[(size_t) t]);
        }
        clipGrid = std::make_unique<ClipGrid> (*this);
        clipGrid->setTooltip ("Clic = lancer le clip (re-clic = arreter la piste)   clic droit = le choisir pour l'editer");
        content.addAndMakeVisible (*clipGrid);
        lockList = std::make_unique<LockList> (*this);
        lockList->setTooltip ("Les reglages qui ne valent que pour ce pas. x = retirer.");
        content.addAndMakeVisible (*lockList);
        bpmBox = std::make_unique<BpmBox> (*this);
        bpmBox->setTooltip ("Tempo : glisser vers le haut ou le bas, molette, double-clic = menu TEMPO");
        content.addAndMakeVisible (*bpmBox);

        for (auto* b : { &btnStop, &btnTap, &btnUndo, &btnRedo, &btnOpen, &btnSave, &btnScenePads,
                         &btnTrig, &btnLocks, &btnGenerate, &btnFill, &btnMotion })
            content.addAndMakeVisible (*b);
        btnStop.onClick = [this] (const juce::ModifierKeys&)
        {
            if (proc.hostIsPlaying()) { popup ("TRANSPORT", "Pilote par l'hote"); return; }
            UiEvent e; e.kind = UiEvent::Stop; engine.push (e);
        };
        btnTap.onClick  = [this] (const juce::ModifierKeys&) { tapTempo(); };
        btnUndo.onClick = [this] (const juce::ModifierKeys&) { undo(); };
        btnRedo.onClick = [this] (const juce::ModifierKeys&) { redo(); };
        btnOpen.onClick = [this] (const juce::ModifierKeys&) { loadProject(); };
        btnSave.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (! m.isPopupMenu() && lastProjectFile != juce::File())
                popup ("SAUVER", project.saveToFile (lastProjectFile) ? "ENREGISTRE : " + lastProjectFile.getFileName() : juce::String ("ECHEC"), 1200);
            else saveProjectAs();
        };
        btnClip.onClick      = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) openClipEdit(); else setPadMode (PadMode::Clip); };
        btnScenePads.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openSceneEdit(); return; }
            setPadMode (PadMode::Scene);
            popup ("SCENES", "clic = rappeler   clic droit = memoriser", 1200);
        };
        btnTrig.onClick  = [this] (const juce::ModifierKeys&) { lockMode = false; bindKnobs(); refreshButtons(); };
        btnLocks.onClick = [this] (const juce::ModifierKeys&)
        {
            lockMode = ! lockMode;
            if (lockMode && gridStep < 0) popup ("LOCKS", "Choisis d'abord un pas dans la grille", 1200);
            else if (lockMode) popup ("LOCKS", "C1-C4 ne changent plus que le pas " + juce::String (gridStep + 1), 1200);
            bindKnobs();
            refreshButtons();
        };
        btnGenerate.onClick = [this] (const juce::ModifierKeys&) { showGenerateMenu(); };
        btnFill.onClick   = [this] (const juce::ModifierKeys&) { engine.fill.store (true); refreshButtons(); };
        btnFill.onRelease = [this] { engine.fill.store (false); refreshButtons(); };
        btnMotion.onClick = [this] (const juce::ModifierKeys&) { openMotionMenu(); };

        static const char* scopeNames[4] = { "PAS", "LIGNE", "PISTE", "SCENE" };
        for (int i = 0; i < 4; ++i)
        {
            scopeBtns[(size_t) i] = std::make_unique<PanelButton> (scopeNames[i]);
            scopeBtns[(size_t) i]->fontSize = 11.0f;
            scopeBtns[(size_t) i]->onClick = [this, i] (const juce::ModifierKeys&) { editScope = i; refreshButtons(); };
            content.addAndMakeVisible (*scopeBtns[(size_t) i]);
        }
        scopeBtns[0]->setHelpText (juce::CharPointer_UTF8 ("ÉDITION sur le pas choisi (toutes les lignes de ce pas)."));
        scopeBtns[1]->setHelpText (juce::CharPointer_UTF8 ("ÉDITION sur la ligne choisie (un instrument de batterie ; tout le clip pour un synthé)."));
        scopeBtns[2]->setHelpText (juce::CharPointer_UTF8 ("ÉDITION sur tout le clip de la piste."));
        scopeBtns[3]->setHelpText (juce::CharPointer_UTF8 ("ÉDITION sur la scène en cours (quels clips jouent)."));
        static const char* editNames[8] = { "COPIER", "COLLER", "EFFACER", "VIDER LE CLIP", "< DECALER", "DECALER >", "INVERSER", "DOUBLER" };
        static const char* editHelp[8] = { "Copier (Ctrl+C) le pas, la ligne, le clip ou la scène.", "Coller (Ctrl+V) au pas, à la ligne, au clip ou à la scène choisis.",
                                           "Effacer (Suppr) le pas, la ligne, le clip ou la scène.", "Vider tout le clip de la piste.",
                                           "Décaler d'un pas vers la gauche (en boucle).", "Décaler d'un pas vers la droite (en boucle).",
                                           "Inverser l'ordre des pas.", "Doubler la longueur du clip en recopiant ses pas." };
        for (int i = 0; i < 8; ++i)
        {
            editBtns[(size_t) i] = std::make_unique<PanelButton> (editNames[i]);
            editBtns[(size_t) i]->fontSize = 11.5f;
            editBtns[(size_t) i]->onClick = [this, i] (const juce::ModifierKeys&) { editAction (i); };
            editBtns[(size_t) i]->setHelpText (juce::CharPointer_UTF8 (editHelp[i]));
            content.addAndMakeVisible (*editBtns[(size_t) i]);
        }

        for (int i = 0; i < 8; ++i)
        {
            auto& k = stepKnobs[(size_t) i];
            k.showValue = true;
            content.addAndMakeVisible (k);
            k.slider.onValueChange = [this, i]
            {
                auto& b = stepBindings[(size_t) i];
                if (! b.valid() || ! b.set) return;
                const int v = (int) std::lround (stepKnobs[(size_t) i].slider.getValue());
                if (v == b.get()) return;
                if (! stepKnobs[(size_t) i].slider.isMouseButtonDown()) pushUndo (selTrack());
                b.set (v);
                if (seqGrid) seqGrid->repaint();
            };
            k.slider.onDragStart = [this] { pushUndo (selTrack()); };
        }
        for (auto& k : cKnobs) { k.captionAbove = false; k.showValue = true; }
        volumeKnob.caption = {};
        fxPrm.showValue = fxDepth.showValue = true;

        helpLine.setFont (panelFont (12.0f));
        helpLine.setColour (juce::Label::textColourId, Colours::textDim);
        helpLine.setInterceptsMouseClicks (false, false);
        content.addAndMakeVisible (helpLine);

        auto help = [] (juce::Component& c, const char* txt) { c.setHelpText (juce::CharPointer_UTF8 (txt)); };
        help (btnStop, "Arrêter la lecture (2e appui : couper tout le son).");
        help (btnPlay, "Lecture / pause (barre d'espace).");
        help (btnRec, "Enregistrer : en lecture, ce que tu joues s'inscrit ; à l'arrêt, pas à pas. Piste LOOPER : enregistre une boucle.");
        help (btnTap, "Tape le tempo en rythme.");
        help (volumeKnob, "Volume général.");
        help (btnUndo, "Annuler la dernière modification des pas (Ctrl+Z).");
        help (btnRedo, "Refaire (Ctrl+Y).");
        help (btnOpen, "Ouvrir un projet (Documents/RMC7).");
        help (btnSave, "Enregistrer le projet (clic droit : enregistrer sous un autre nom).");
        help (btnTrig, "TRIG : les potards ci-dessous règlent le pas choisi.");
        help (btnLocks, "LOCKS : C1-C4 (bloc SON) ne changent que le pas choisi.");
        help (btnGenerate, "Générer : euclidien, hasard, accidents, vélocités... sur la ligne choisie (Ctrl+Z si ça ne plaît pas).");
        help (btnFill, "Tenir FILL : les pas marqués FILL jouent, ceux marqués !FILL se taisent.");
        help (btnMotion, "MOTION : enregistrer et dessiner des mouvements de potards sur le clip.");
        help (btnNote, "Pads : jouer le son (clavier pour un synthé, les 16 instruments pour une batterie).");
        help (btnSeq, "Pads : les 16 pas de la page en cours (instrument choisi pour une batterie). Clic droit = choisir le pas.");
        help (btnClip, "Pads : les 16 clips de la piste.");
        help (btnScenePads, "Pads : les 16 scènes (clic = rappeler, clic droit = mémoriser).");
        help (btnScatter, "Pads : effets SCATTER (pads 1-10), pad 16 = arrêt.");
        help (btnSound, "C1-C4 : PITCH, GAIN, DRIVE, TONE.");
        help (btnEnv, "C1-C4 : l'enveloppe ATTACK, DECAY, SUSTAIN, RELEASE.");
        help (btnFilter, "C1-C4 : le filtre.");
        help (btnMod, "C1-C4 : modulations.");
        help (btnFx, "C1-C4 : effet de la piste, son réglage, envois reverb et delay.");
        help (btnMfx, "Allumer / éteindre l'effet général (menu EFFETS pour le choisir).");
        for (auto& k : cKnobs) help (k, "C1-C4 : réglages du son (ou du menu ouvert). Avec LOCKS : seulement pour le pas choisi.");
        for (auto& k : stepKnobs) help (k, "Réglage du pas choisi dans la grille.");
        for (auto& p : pads) help (*p, "Pads : selon le mode choisi à droite (JOUER, PAS, CLIPS, SCÈNES, SCATTER).");

        mainScreen.navSel = 0;
        mainScreen.nav = { "SEQUENCE", "SON", "MIXER", "SCENES", "FICHIERS", "CLIP", "PISTE", "NOTE/ARP", "EFFETS", "SCATTER", "REC", "PROJET" };
        showView (View::Seq);
        scanUserFiles();

        heldNotes.fill (-1);
        layoutPanel();
    }

    void MCR7Editor::layoutPanel()
    {
        // ---- barre du haut
        btnStop.setBounds (520, 12, 56, 40);
        btnPlay.setBounds (582, 12, 68, 40);
        btnRec.setBounds (656, 12, 56, 40);
        bpmBox->setBounds (748, 12, 80, 40);
        btnTap.setBounds (834, 12, 50, 40);
        volumeKnob.setBounds (1186, 6, 52, 52);
        btnUndo.setBounds (1248, 12, 82, 40);
        btnRedo.setBounds (1334, 12, 82, 40);
        btnOpen.setBounds (1420, 12, 82, 40);
        btnSave.setBounds (1506, 12, 82, 40);

        // ---- colonne des pistes
        for (int t = 0; t < kNumTracks; ++t)
            strips[(size_t) t]->setBounds (12, 104 + t * 68, 250, 62);
        clipGrid->setBounds (20, 522, 234, 130);

        // ---- le grand ecran
        mainScreen.setBounds (274, 76, 1012, 584);
        const auto cb = mainScreen.contentBounds();
        seqGrid->setBounds (cb);
        mixerView->setBounds (cb);

        // ---- le pas choisi
        btnTrig.setBounds (1310, 112, 130, 28);
        btnLocks.setBounds (1446, 112, 130, 28);
        for (int i = 0; i < 8; ++i)
            stepKnobs[(size_t) i].setBounds (1304 + (i % 4) * 70, 150 + (i / 4) * 104, 70, 100);
        lockList->setBounds (1310, 362, 266, 196);
        btnMotion.setBounds (1310, 566, 266, 30);
        btnGenerate.setBounds (1310, 608, 130, 40);
        btnFill.setBounds (1446, 608, 130, 40);

        // ---- EDITION
        for (int i = 0; i < 4; ++i) scopeBtns[(size_t) i]->setBounds (22 + i * 58, 708, 54, 28);
        for (int i = 0; i < 8; ++i) editBtns[(size_t) i]->setBounds (22 + (i % 2) * 118, 746 + (i / 2) * 42, 112, 36);

        // ---- SON : 5 rangees + C1-C4
        PanelButton* banks[] = { &btnSound, &btnEnv, &btnFilter, &btnMod, &btnFx };
        for (int i = 0; i < 5; ++i) banks[i]->setBounds (520 + i * 54, 678, 50, 26);
        for (int i = 0; i < 4; ++i) cKnobs[(size_t) i].setBounds (288 + i * 126, 716, 116, 196);

        // ---- PADS
        PanelButton* modes[] = { &btnNote, &btnSeq, &btnClip, &btnScenePads, &btnScatter };
        for (int i = 0; i < 5; ++i) modes[i]->setBounds (1176 + i * 82, 678, 78, 26);
        for (int i = 0; i < kNumPads; ++i)
            pads[(size_t) i]->setBounds (818 + (i % 8) * 95, (i < 8 ? 714 : 814), 90, 96);

        // ---- ligne d'aide
        helpLine.setBounds (40, 930, 1300, 30);
    }

    void MCR7Editor::paint (juce::Graphics& g)
    {
        g.fillAll (Colours::panel);
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (content.getTransform());

        const auto W = (float) kW;
        // ---- barre du haut
        g.setColour (Colours::bgDeep);
        g.fillRect (0.0f, 0.0f, W, 64.0f);
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (64, 0.0f, W);
        {
            juce::Path logo;   // le "A" ANKS
            logo.startNewSubPath (38.0f, 14.0f); logo.lineTo (54.0f, 46.0f); logo.lineTo (46.0f, 46.0f);
            logo.lineTo (38.0f, 30.0f); logo.lineTo (30.0f, 46.0f); logo.lineTo (22.0f, 46.0f); logo.closeSubPath();
            g.setColour (Colours::accent);
            g.fillPath (logo);
        }
        g.setColour (Colours::text);
        g.setFont (panelFont (14.0f, true));
        g.drawText ("ANKS", 62, 14, 60, 18, juce::Justification::centredLeft);
        g.drawText ("LABS", 62, 31, 60, 18, juce::Justification::centredLeft);
        g.setColour (Colours::accent);
        g.fillRect (112.0f, 16.0f, 3.0f, 32.0f);
        g.setColour (Colours::text);
        g.setFont (panelFont (30.0f, true));
        g.drawText ("RMC7", 126, 12, 110, 40, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f));
        g.drawText ("GROOVEBOX", 238, 16, 120, 16, juce::Justification::centredLeft);
        g.drawText ("6 PISTES  .  v" + juce::String (versionString()), 238, 32, 160, 16, juce::Justification::centredLeft);
        g.drawText ("BPM", 716, 12, 30, 40, juce::Justification::centredRight);
        g.drawText ("SCENE", 896, 12, 44, 40, juce::Justification::centredRight);
        {
            const int cs = project.currentScene.load();
            auto sb = juce::Rectangle<float> (946.0f, 12.0f, 96.0f, 40.0f);
            g.setColour (juce::Colour (0xff17161a));
            g.fillRoundedRectangle (sb, 3.0f);
            g.setColour (Colours::buttonEdge);
            g.drawRoundedRectangle (sb.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (Colours::text);
            g.setFont (panelFont (15.0f, true));
            g.drawText (cs >= 0 ? juce::String (cs + 1).paddedLeft ('0', 2) : juce::String ("--"), sb, juce::Justification::centred);
        }
        {
            // niveau general (la piste la plus forte)
            float lv = 0.0f;
            for (auto& m : engine.meter) lv = juce::jmax (lv, m.load());
            lv = juce::jlimit (0.0f, 1.0f, lv * 1.6f);
            g.setColour (Colours::panelEdge);
            g.fillRect (1058.0f, 20.0f, 120.0f, 7.0f);
            g.fillRect (1058.0f, 31.0f, 120.0f, 7.0f);
            g.setColour (lv > 0.95f ? Colours::accent : Colours::gold);
            g.fillRect (1058.0f, 20.0f, 120.0f * lv, 7.0f);
            g.fillRect (1058.0f, 31.0f, 120.0f * lv * 0.94f, 7.0f);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (10.0f));
            g.drawText ("MASTER", 1058, 40, 120, 14, juce::Justification::centredLeft);
        }

        // ---- blocs
        auto block = [&] (juce::Rectangle<float> r, const juce::String& title)
        {
            g.setColour (Colours::panelLight);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (Colours::panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
            if (title.isNotEmpty())
            {
                g.setColour (Colours::accent);
                g.fillRect (r.getX() + 12.0f, r.getY() + 12.0f, 3.0f, 15.0f);
                g.setColour (Colours::text);
                g.setFont (panelFont (15.0f, true));
                g.drawText (title, (int) r.getX() + 22, (int) r.getY() + 9, (int) r.getWidth() - 34, 20, juce::Justification::centredLeft);
            }
        };
        g.setColour (Colours::accent);
        g.fillRect (14.0f, 82.0f, 3.0f, 15.0f);
        g.setColour (Colours::text);
        g.setFont (panelFont (15.0f, true));
        g.drawText ("PISTES", 24, 79, 100, 20, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f));
        g.drawText ("clic droit = type", 94, 79, 160, 20, juce::Justification::centredLeft);
        block ({ 12.0f, 514.0f, 250.0f, 146.0f }, {});

        {
            const int t = selTrack();
            juce::String title = "PAS";
            if (gridStep >= 0) title << " " << (gridStep + 1);
            if (gridStep >= 0 && isDrum (t))
            {
                auto* sm = track (t).insts[(size_t) selInst()].firstSample();
                title << "  .  " << (sm != nullptr ? sm->name : "PAD " + juce::String (selInst() + 1));
            }
            else if (gridStep >= 0 && ! isLooper (t)) title << "  .  " << noteName (currentClip (t).tone[(size_t) gridStep].firstNote());
            if (gridStep < 0) title = "PAS CHOISI";
            block ({ 1298.0f, 76.0f, 290.0f, 584.0f }, title);
        }

        block ({ 12.0f, 670.0f, 250.0f, 250.0f }, "EDITION");
        {
            const int t = selTrack();
            const char* bankNames[] = { "SOUND", "ENV", "FILTER", "MOD", "FX" };
            juce::String title = menu ? juce::String ("SON . reglages du menu") : juce::String ("SON . ") + bankNames[(int) bank];
            if (! menu && isDrum (t)) title << "  .  PAD " << (selInst() + 1);
            if (lockMode && gridStep >= 0 && ! menu) title = "LOCK SUR LE PAS " + juce::String (gridStep + 1);
            block ({ 274.0f, 670.0f, 520.0f, 250.0f }, title.substring (0, 30));
        }
        block ({ 806.0f, 670.0f, 782.0f, 250.0f }, "PADS");

        // ---- ligne d'aide
        g.setColour (Colours::bgDeep);
        g.fillRect (0.0f, 926.0f, W, 34.0f);
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (926, 0.0f, W);
        g.setColour (Colours::accent);
        g.fillEllipse (22.0f, 940.0f, 8.0f, 8.0f);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f));
        g.drawText ("RMC7  .  ANKS LABS", 1380, 930, 200, 30, juce::Justification::centredRight);
    }

    void MCR7Editor::popup (const juce::String& title, const juce::String& value, int ms)
    {
        mainScreen.showPopup (title, value, ms);
    }

    void MCR7Editor::repaintScreens()
    {
        mainScreen.repaint();
        detailScreen.repaint();
    }

    void MCR7Editor::resized()
    {
        const float scale = (float) getWidth() / (float) kW;
        content.setTransform (juce::AffineTransform::scale (scale));
        content.setBounds (0, 0, kW, curH());
        repaint();
    }

    // ===================================================================== etat
    int MCR7Editor::selTrack() const { return juce::jlimit (0, kNumTracks - 1, engine.selectedTrack.load()); }
    bool MCR7Editor::isDrum (int t) const { return project.tracks[(size_t) t].type.load() == Choices::TrackDrum; }
    bool MCR7Editor::isLooper (int t) const { return project.tracks[(size_t) t].type.load() == Choices::TrackLooper; }
    bool MCR7Editor::isSampler (int t) const { return project.tracks[(size_t) t].type.load() == Choices::TrackSampler; }

    void MCR7Editor::setTrackType (int t, int nt)
    {
        nt = juce::jlimit (0, 3, nt);
        if (nt == track (t).type.load() || ! Project::trackTypeAllowed (t, nt)) return;
        cancelAllAuditions();
        UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
        track (t).type.store (nt);
        if (nt == Choices::TrackDrum && ! track (t).insts[0].hasSound())
            project.loadDefaultKit (t);
        closeMenu();
        bindKnobs();
        refreshBrowser();
        refreshButtons();
        repaintScreens();
        popup ("PISTE " + juce::String (t + 1), trackTypeName (nt), 1000);
    }

    void MCR7Editor::showTrackTypeMenu (int t)
    {
        juce::PopupMenu pm;
        pm.addSectionHeader ("PISTE " + juce::String (t + 1) + " : TYPE");
        const int cur = track (t).type.load();
        const int order[] = { Choices::TrackTone, Choices::TrackDrum, Choices::TrackLooper, Choices::TrackSampler };
        for (int ty : order)
            if (Project::trackTypeAllowed (t, ty))
                pm.addItem (ty + 1, trackTypeName (ty), true, ty == cur);
        if (t < 3) pm.addItem (-1, t == 0 ? "(piste 1 : toujours DRUM)" : "(pistes 2-3 : toujours TONE)", false, false);
        pm.showMenuAsync (juce::PopupMenu::Options(), [this, t] (int r) { if (r > 0) setTrackType (t, r - 1); });
    }

    void MCR7Editor::openSoundEdit()
    {
        const int t = selTrack();
        if (isLooper (t)) openLooperEdit();
        else if (isSampler (t)) openSamplerEdit();
        else if (isDrum (t)) openKitEdit();
        else openToneEdit();
    }
    int MCR7Editor::selInst() const { return juce::jlimit (0, kDrumInsts - 1, engine.selectedInst[(size_t) selTrack()].load()); }

    bool MCR7Editor::consumeShift (const juce::ModifierKeys& mods)
    {
        // SHIFT : le bouton SHIFT, la touche Maj, ou le clic droit
        const bool s = shiftLatched || mods.isShiftDown() || mods.isPopupMenu();
        if (shiftLatched)
        {
            shiftLatched = false;
            refreshButtons();
        }
        return s;
    }

    int MCR7Editor::clipLength (int t) { return currentClip (t).settings.get (ClipP::StepLen); }
    int MCR7Editor::numPages (int t)   { return juce::jmax (1, (clipLength (t) + kStepsPerPage - 1) / kStepsPerPage); }

    void MCR7Editor::selectTrack (int t)
    {
        if (t != selTrack())
        {
            cancelAllAuditions();
            // relache les notes tenues sur l'ancienne piste
            for (int i = 0; i < kNumPads; ++i)
                if (padHeld[(size_t) i]) onPadRelease (i);
            stepSel = -1;
            page = 0;
        }
        engine.selectedTrack.store (t);
        bindKnobs();
        if (menu && menuReopen) menuReopen();
    }

    void MCR7Editor::setPadMode (PadMode m)
    {
        padMode = m;
        stepSel = -1;
        bindKnobs();
        refreshButtons();
    }

    void MCR7Editor::setBank (Bank b)
    {
        bank = b;
        stepSel = -1;
        bindKnobs();
        refreshButtons();
        const char* names[] = { "SOUND", "ENV", "FILTER", "MOD", "FX" };
        juce::String txt;
        for (auto& kb : knobBindings) txt << (kb.valid() ? kb.name : "-") << "  ";
        popup (names[(int) b], txt.trim(), 900);
    }

    int MCR7Editor::padToNote (int pad) const
    {
        // clavier imprime sur les pads du MC-101 :
        //   rangee du haut : OCT-  C#  D#  REST/TIE  F#  G#  A#  OCT+
        //   rangee du bas  : C  D  E  F  G  A  B  C
        static const int semis[16] = { -1, 1, 3, -1, 6, 8, 10, -1, 0, 2, 4, 5, 7, 9, 11, 12 };
        if (! juce::isPositiveAndBelow (pad, 16) || semis[pad] < 0)
            return -1;
        const int oct = project.global.get (GlobalP::NoteOctave);
        const int trans = project.global.get (GlobalP::NoteTranspose);
        return juce::jlimit (0, 127, 60 + 12 * oct + trans + semis[pad]);
    }

    void MCR7Editor::measurePressed (int dir, bool shift)
    {
        if (menu)
        {
            // dans un menu : page (ou section avec SHIFT)
            if (shift) menu->setTab (menu->tab + dir);
            else       menu->nextPage (dir);
            bindKnobs();
            repaintScreens();
            return;
        }
        if (shift) { openClipEdit(); return; }
        page = juce::jlimit (0, numPages (selTrack()) - 1, page + dir);
        popup ("MEASURE", juce::String (page + 1) + " / " + juce::String (numPages (selTrack())), 700);
    }

    void MCR7Editor::stepRecord (int pad, bool tie)
    {
        const int t = selTrack();
        auto& clip = currentClip (t);
        const int L = clipLength (t);
        stepCursor = juce::jlimit (0, L - 1, stepCursor);

        if (pad == 3)   // REST/TIE
        {
            if (lastStepRec >= 0 && (tie || shiftLatched))
            {
                // TIE : allonge la note precedente d'un pas
                auto& s = clip.tone[(size_t) lastStepRec];
                for (auto& l : s.len) l.store ((uint8_t) juce::jmin (128, (int) l.load() + 4));
                shiftLatched = false;
                popup ("STEP REC", "TIE", 500);
            }
            else
                popup ("STEP REC", "REST", 500);
            stepCursor = (stepCursor + 1) % L;
            return;
        }

        const int note = padToNote (pad);
        if (note < 0) return;
        auto& s = clip.tone[(size_t) stepCursor];
        s.clear();
        s.note[0].store ((int8_t) note);
        s.vel[0].store ((uint8_t) project.global.get (GlobalP::PadVelo));
        s.len[0].store (4);
        lastStepRec = stepCursor;
        popup ("STEP REC  " + juce::String (stepCursor + 1) + "/" + juce::String (L),
               juce::MidiMessage::getMidiNoteName (note, true, true, 4), 600);
        stepCursor = (stepCursor + 1) % L;
        page = stepCursor / kStepsPerPage;
    }

    void MCR7Editor::scanUserFiles()
    {
        userTones.clear();
        userKits.clear();
        for (const auto& f : userFolder ("Tones").findChildFiles (juce::File::findFiles, false, "*.mcr7tone"))
            userTones.add (f.getFullPathName());
        for (const auto& f : userFolder ("Kits").findChildFiles (juce::File::findFiles, false, "*.mcr7kit"))
            userKits.add (f.getFullPathName());
        userTones.sort (true);
        userKits.sort (true);
    }

    void MCR7Editor::browseSound (int delta, bool category)
    {
        const int t = selTrack();
        auto& tr = track (t);

        if (isSampler (t) || isLooper (t))
        {
            browserStep (category ? 0 : 1, delta);
            return;
        }

        if (isDrum (t))
        {
            const int nPresets = numKitPresets();
            const int total = nPresets + userKits.size();
            int cur = -1;
            for (int i = 0; i < nPresets; ++i) if (tr.kitName == kitPresetName (i)) cur = i;
            for (int i = 0; i < userKits.size(); ++i)
                if (juce::File (userKits[i]).getFileNameWithoutExtension().toUpperCase().substring (0, 16) == tr.kitName) cur = nPresets + i;
            const int next = juce::jlimit (0, total - 1, cur + delta);
            if (next == cur) return;
            if (next < nPresets) applyKitPreset (project, t, next);
            else project.loadKit (t, juce::File (userKits[next - nPresets]));
            popup (next < nPresets ? "KIT ANKS" : "KIT USER", tr.kitName, 900);
            bindKnobs();
            return;
        }

        const int nPresets = numTonePresets();
        const int total = nPresets + userTones.size();
        int cur = findTonePreset (tr.tone.name);
        if (cur < 0)
            for (int i = 0; i < userTones.size(); ++i)
                if (juce::File (userTones[i]).getFileNameWithoutExtension().toUpperCase().substring (0, 16) == tr.tone.name) cur = nPresets + i;

        int next = cur + delta;
        if (category && cur >= 0 && cur < nPresets)
        {
            // saute a la premiere entree de la categorie suivante / precedente
            const juce::String cat = tonePresetCategory (cur);
            next = cur;
            if (delta > 0) { while (next < nPresets && cat == tonePresetCategory (next)) ++next; }
            else
            {
                while (next > 0 && cat == tonePresetCategory (next - 1)) --next;   // debut de la categorie
                if (next > 0) { --next; const juce::String prev = tonePresetCategory (next);
                                while (next > 0 && prev == tonePresetCategory (next - 1)) --next; }
            }
        }
        next = juce::jlimit (0, total - 1, next);
        if (next == cur) return;

        if (next < nPresets) applyTonePreset (tr.tone, next);
        else project.loadTone (t, juce::File (userTones[next - nPresets]));
        popup (next < nPresets ? juce::String (tonePresetCategory (next)) : juce::String ("USER"), tr.tone.name, 900);
        bindKnobs();
    }

    // ===================================================================== navigateur de sons
    void MCR7Editor::rebuildBrowser (bool force)
    {
        const int t = selTrack();
        const int type = track (t).type.load();
        if (! force && type == brBanksType && t == brBanksTrack) return;
        if (brBanksType == -1) scanUserFiles();   // reconstruction demandee : relit aussi tes fichiers
        brBanksType = type;
        brBanksTrack = t;
        brBanks.clear();

        if (type == Choices::TrackDrum)
        {
            BrowserBank ks { "KITS ANKS", {} };
            for (int i = 0; i < numKitPresets(); ++i) ks.items.push_back ({ kitPresetName (i), i, {} });
            brBanks.push_back (std::move (ks));
            if (! userKits.isEmpty())
            {
                BrowserBank mk { "MES KITS", {} };
                for (auto& f : userKits) mk.items.push_back ({ juce::File (f).getFileNameWithoutExtension().toUpperCase(), -1, f });
                brBanks.push_back (std::move (mk));
            }
        }
        else if (type == Choices::TrackSampler)
        {
            for (auto [bank, sub] : { std::pair<const char*, const char*> { "SAMPLES", "Samples" }, { "BOUCLES", "Loops" } })
            {
                BrowserBank sb { bank, {} };
                for (const auto& f : userFolder (sub).findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac"))
                    if (! f.getFullPathName().contains ("Slices"))
                        sb.items.push_back ({ f.getFileNameWithoutExtension().toUpperCase(), -1, f.getFullPathName() });
                std::sort (sb.items.begin(), sb.items.end(), [] (const BrowserEntry& x, const BrowserEntry& y) { return x.name < y.name; });
                if (! sb.items.empty()) brBanks.push_back (std::move (sb));
            }
        }
        else if (type == Choices::TrackLooper)
        {
            BrowserBank lb { "BOUCLES", {} };
            for (const auto& f : userFolder ("Loops").findChildFiles (juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac"))
                lb.items.push_back ({ f.getFileNameWithoutExtension().toUpperCase(), -1, f.getFullPathName() });
            std::sort (lb.items.begin(), lb.items.end(), [] (const BrowserEntry& x, const BrowserEntry& y) { return x.name < y.name; });
            if (! lb.items.empty()) brBanks.push_back (std::move (lb));
        }
        else
        {
            // une banque par categorie, dans l'ordre de la banque ANKS
            for (int i = 0; i < numTonePresets(); ++i)
            {
                const juce::String cat (tonePresetCategory (i));
                if (brBanks.empty() || brBanks.back().name != cat) brBanks.push_back ({ cat, {} });
                brBanks.back().items.push_back ({ tonePresetName (i), i, {} });
            }
            if (! userTones.isEmpty())
            {
                BrowserBank mt { "MES SONS", {} };
                for (auto& f : userTones) mt.items.push_back ({ juce::File (f).getFileNameWithoutExtension().toUpperCase(), -1, f });
                brBanks.push_back (std::move (mt));
            }
        }

        // retrouve le son actuel de la piste dans les banques
        const auto curName = type == Choices::TrackDrum ? track (t).kitName : type == Choices::TrackSampler ? track (t).smpName : track (t).tone.name;
        const int lb = brLoadedBank[(size_t) t], li = brLoadedItem[(size_t) t];
        const bool stillValid = juce::isPositiveAndBelow (lb, (int) brBanks.size())
                             && juce::isPositiveAndBelow (li, (int) brBanks[(size_t) lb].items.size())
                             && brBanks[(size_t) lb].items[(size_t) li].name == curName;
        if (! stillValid)
        {
            brLoadedBank[(size_t) t] = brLoadedItem[(size_t) t] = -1;
            for (int b = 0; b < (int) brBanks.size() && brLoadedBank[(size_t) t] < 0; ++b)
                for (int i = 0; i < (int) brBanks[(size_t) b].items.size(); ++i)
                    if (brBanks[(size_t) b].items[(size_t) i].name == curName)
                    {
                        brLoadedBank[(size_t) t] = b;
                        brLoadedItem[(size_t) t] = i;
                        break;
                    }
            if (brLoadedBank[(size_t) t] >= 0) brView[(size_t) t] = brLoadedBank[(size_t) t];
        }
        brView[(size_t) t] = juce::jlimit (0, juce::jmax (0, (int) brBanks.size() - 1), brView[(size_t) t]);
    }

    void MCR7Editor::browserLoad (int b, int i)
    {
        const int t = selTrack();
        rebuildBrowser();
        if (! juce::isPositiveAndBelow (b, (int) brBanks.size())) return;
        auto& bank = brBanks[(size_t) b];
        if (! juce::isPositiveAndBelow (i, (int) bank.items.size())) return;
        const auto& en = bank.items[(size_t) i];
        auto& tr = track (t);

        // premiere ecoute : on garde le son d'origine pour pouvoir y revenir
        auto& au = audition[(size_t) t];
        const int ty = tr.type.load();
        if (! au.active && ty != Choices::TrackLooper)
        {
            au.original = ty == Choices::TrackDrum ? project.kitToValueTree (t)
                        : ty == Choices::TrackTone ? project.toneToValueTree (t) : juce::ValueTree();
            au.smp = tr.smpSample.load();
            au.smpName = tr.smpName;
            au.bank = brLoadedBank[(size_t) t];
            au.item = brLoadedItem[(size_t) t];
        }

        if (tr.type.load() == Choices::TrackDrum)
        {
            if (en.preset >= 0) applyKitPreset (project, t, en.preset);
            else project.loadKit (t, juce::File (en.file));
            tr.kitName = en.name;
        }
        else if (tr.type.load() == Choices::TrackSampler)
        {
            juce::String err;
            if (! project.loadSamplerSample (t, juce::File (en.file), err)) { popup ("ERREUR", err, 1400); return; }
        }
        else if (tr.type.load() == Choices::TrackLooper)
        {
            juce::String err;
            const int c = tr.currentClip.load();
            if (! project.loadLoop (t, c, juce::File (en.file), err)) { popup ("ERREUR", err, 1400); return; }
        }
        else
        {
            if (en.preset >= 0) applyTonePreset (tr.tone, en.preset);
            else project.loadTone (t, juce::File (en.file));
            tr.tone.name = en.name;
        }

        if (ty != Choices::TrackLooper) au.active = true;
        brLoadedBank[(size_t) t] = b;
        brLoadedItem[(size_t) t] = i;
        brView[(size_t) t] = b;
        bindKnobs();
        refreshBrowser();
        repaintScreens();
    }

    void MCR7Editor::commitAudition()
    {
        const int t = selTrack();
        auto& au = audition[(size_t) t];
        if (! au.active) return;
        au = {};
        const auto& tr = track (t);
        const int ty = tr.type.load();
        popup ("PISTE " + juce::String (t + 1), (ty == Choices::TrackDrum ? tr.kitName : ty == Choices::TrackSampler ? tr.smpName : tr.tone.name) + " GARDE", 900);
        refreshBrowser();
        repaintScreens();
    }

    void MCR7Editor::cancelAudition (int t)
    {
        auto& au = audition[(size_t) t];
        if (! au.active) return;
        auto& tr = track (t);
        const int ty = tr.type.load();
        if (ty == Choices::TrackDrum && au.original.isValid())      project.kitFromValueTree (t, au.original);
        else if (ty == Choices::TrackTone && au.original.isValid()) project.toneFromValueTree (t, au.original);
        else if (ty == Choices::TrackSampler) { tr.smpSample.store (au.smp); tr.smpName = au.smpName; }
        brLoadedBank[(size_t) t] = au.bank;
        brLoadedItem[(size_t) t] = au.item;
        au = {};
    }

    void MCR7Editor::cancelAllAuditions()
    {
        bool any = false;
        for (int t = 0; t < kNumTracks; ++t)
        {
            any = any || audition[(size_t) t].active;
            cancelAudition (t);
        }
        if (any) { bindKnobs(); refreshBrowser(); repaintScreens(); }
    }

    void MCR7Editor::arrowPressed (int dx, int dy, bool alt)
    {
        if (alt) { onValueTurn (dx != 0 ? dx : -dy, menu != nullptr); return; }
        if (menu)
        {
            if (dy != 0) { menu->moveRow (dy); bindKnobs(); repaintScreens(); }
            else onValueTurn (dx, false);
            return;
        }
        if (view == View::Seq)
        {
            // grille : gauche/droite = pas choisi, haut/bas = instrument (batterie) ou note (synthe)
            const int t = selTrack();
            const int L = clipLength (t);
            if (dx != 0)
            {
                gridStep = gridStep < 0 ? 0 : (gridStep + dx + L) % L;
                page = gridStep / kStepsPerPage;
            }
            if (dy != 0)
            {
                if (isDrum (t)) engine.selectedInst[(size_t) t].store (juce::jlimit (0, kDrumInsts - 1, selInst() + dy));
                else
                {
                    gridNote = juce::jlimit (0, 127, gridNote - dy);
                    if (gridNote < rollBase) rollBase = gridNote;
                    if (gridNote > rollBase + 15) rollBase = gridNote - 15;
                }
            }
            bindKnobs();
            bindStepKnobs();
            return;
        }
        // ecran FICHIERS : haut/bas = son precedent/suivant (on l'ecoute), gauche/droite = banque
        if (dy != 0) browserStep (1, dy);
        else         browserStep (0, dx);
    }

    void MCR7Editor::browserStep (int what, int delta)
    {
        if (what == 3) { commitAudition(); return; }   // bouton GARDER
        const int t = selTrack();
        rebuildBrowser();
        if (brBanks.empty()) return;
        const int nb = (int) brBanks.size();
        auto& view = brView[(size_t) t];

        if (what == 0)
        {
            // banque precedente / suivante (on regarde, on ne charge pas)
            view = (view + delta + nb) % nb;
            brPage[(size_t) t] = 0;
        }
        else if (what == 1)
        {
            // son precedent / suivant dans la banque affichee
            const int n = (int) brBanks[(size_t) view].items.size();
            if (n == 0) return;
            int i = brLoadedBank[(size_t) t] == view ? brLoadedItem[(size_t) t] + delta : (delta > 0 ? 0 : n - 1);
            i = (i + n) % n;
            browserLoad (view, i);
            brPage[(size_t) t] = i / juce::jmax (1, mainScreen.browserItemsPerPage());   // la page suit le son
            refreshBrowser();
            repaintScreens();
            return;
        }
        else
            brPage[(size_t) t] = juce::jmax (0, brPage[(size_t) t] + delta);

        refreshBrowser();
        repaintScreens();
    }

    void MCR7Editor::refreshBrowser()
    {
        const int t = selTrack();
        rebuildBrowser();
        auto& bi = mainScreen.browser;
        const int type = track (t).type.load();
        bi.title = juce::String (type == Choices::TrackDrum ? "KITS" : type == Choices::TrackLooper ? "BOUCLES" : type == Choices::TrackSampler ? "SAMPLES" : "SONS")
                 + "  -  PISTE " + juce::String (t + 1)
                 + (audition[(size_t) t].active ? "   ECOUTE : ENTER = GARDER" : "");
        bi.banks.clear();
        for (auto& b : brBanks) bi.banks.push_back (b.name + " " + juce::String ((int) b.items.size()));
        bi.bank = brView[(size_t) t];
        bi.loadedBank = brLoadedBank[(size_t) t];
        bi.loadedItem = brLoadedItem[(size_t) t];
        bi.items.clear();
        if (juce::isPositiveAndBelow (bi.bank, (int) brBanks.size()))
            for (auto& e : brBanks[(size_t) bi.bank].items) bi.items.push_back (e.name);
        bi.page = brPage[(size_t) t];
        // la page suit le son charge quand on navigue avec < SON >
        bi.empty = type == Choices::TrackLooper ? "Aucune boucle dans Documents/RMC7/Loops.\nEnregistre une boucle (REC) ou glisse un WAV sur la machine."
                 : type == Choices::TrackSampler ? "Aucun sample dans Documents/RMC7/Samples.\nGlisse un WAV sur la machine ou mets tes WAV dans ce dossier."
                                                : "Rien a choisir";
    }

    void MCR7Editor::showView (View v)
    {
        view = v;
        if (seqGrid) seqGrid->setVisible (v == View::Seq);
        if (mixerView) mixerView->setVisible (v == View::Mixer);
        mainScreen.overlay = v == View::Seq || v == View::Mixer;
        if (v == View::Seq)   navSel = 0;
        if (v == View::Mixer) navSel = 2;
        if (v == View::Files) { navSel = 4; refreshBrowser(); }
        mainScreen.navSel = navSel;
        repaintScreens();
        repaint();
    }

    void MCR7Editor::navigate (int tab)
    {
        const int t = selTrack();
        if (tab != 4) cancelAllAuditions();   // on quitte FICHIERS sans ENTER : retour au son d'origine
        switch (tab)
        {
            case 0: closeMenu(); showView (View::Seq); break;
            case 1: openSoundEdit(); break;
            case 2: closeMenu(); showView (View::Mixer); break;
            case 3: openSceneEdit(); break;
            case 4: closeMenu(); showView (View::Files); break;
            case 5: openClipEdit(); break;
            case 6: openTrackSetting (t); break;
            case 7: openNoteSetting(); break;
            case 8: openFxEdit(); break;
            case 9: openScatterEdit(); break;
            case 10: openRecSetting(); break;
            case 11: openProjectMenu(); break;
            default: break;
        }
        navSel = tab;
        mainScreen.navSel = tab;
        repaintScreens();
        repaint();
    }

    // ===================================================================== pads
    void MCR7Editor::onPadPress (int pad, const juce::ModifierKeys& mods)
    {
        const int t = selTrack();
        auto& tr = track (t);
        const bool shift = consumeShift (mods);
        const int velo = project.global.get (GlobalP::PadVelo);

        if (padMode == PadMode::Scene)
        {
            if (shift)
            {
                project.storeScene (pad);
                popup ("SCENE " + juce::String (pad + 1), "MEMORISEE", 900);
            }
            else if (clearLatch)
            {
                project.scenes[(size_t) pad].clear();
                if (project.currentScene.load() == pad) project.currentScene.store (-1);
                clearLatch = false;
                refreshButtons();
                popup ("CLEAR", "SCENE " + juce::String (pad + 1));
            }
            else if (project.scenes[(size_t) pad].used.load())
            {
                UiEvent e; e.kind = UiEvent::SceneRecall; e.a = (int16_t) pad;
                engine.push (e);
                popup ("SCENE " + juce::String (pad + 1), engine.playing.load() ? "a la mesure suivante" : "RAPPELEE", 800);
            }
            else popup ("SCENE " + juce::String (pad + 1), "vide : clic droit pour memoriser", 1200);
            return;
        }

        if (isLooper (t) && padMode != PadMode::Clip && padMode != PadMode::Scatter)
        {
            popup ("LOOPER", "pads en mode CLIP ; REC = enregistrer une boucle", 1200);
            return;
        }

        if (padMode == PadMode::Clip)
        {
            if (copyPending)
            {
                tr.clips[(size_t) pad].copyFrom (project.tracks[(size_t) copyTrack].clips[(size_t) copyClip]);
                copyPending = false;
                popup ("COPY", "CLIP " + two (copyClip + 1) + " > " + two (pad + 1));
                return;
            }
            if (clearLatch)
            {
                tr.clips[(size_t) pad].clear();
                clearLatch = false;
                refreshButtons();
                popup ("CLEAR", "CLIP " + two (pad + 1));
                return;
            }
            if (shift)
            {
                // SHIFT + pad : choisit le clip sans le lancer, puis ouvre CLIP EDIT
                UiEvent e; e.kind = UiEvent::QueueClip; e.track = (int8_t) t; e.a = (int16_t) pad;
                engine.push (e);
                openClipEdit();
                return;
            }

            UiEvent e;
            e.track = (int8_t) t;
            if (pad == tr.currentClip.load() && tr.running.load() && tr.queuedClip.load() == -1)
                e.kind = UiEvent::ToggleTrack;   // re-appui sur le clip en cours : arret de la piste
            else
            {
                e.kind = UiEvent::QueueClip;
                e.a = (int16_t) pad;
            }
            engine.push (e);
            return;
        }

        if (padMode == PadMode::Seq)
        {
            const int step = page * kStepsPerPage + pad;
            if (step >= clipLength (t))
                return;

            auto& clip = currentClip (t);

            if (clearLatch)
            {
                if (isDrum (t)) for (auto& c : clip.drum[(size_t) step]) c.clear();
                else clip.tone[(size_t) step].clear();
                clearLatch = false;
                refreshButtons();
                return;
            }

            if (shift)
            {
                // clic droit sur un pad : choisir ce pas (ses reglages a droite)
                gridStep = step;
                bindStepKnobs();
                return;
            }

            if (stepSel >= 0)
            {
                // en STEP EDIT, un pad change simplement de pas
                stepSel = step;
                bindKnobs();
                return;
            }

            if (isDrum (t))
            {
                auto& c = clip.drum[(size_t) step][(size_t) selInst()];
                if (c.vel.load() > 0) c.clear();
                else c.vel.store ((uint8_t) velo);
            }
            else
            {
                auto& s = clip.tone[(size_t) step];
                if (! s.isEmpty()) s.clear();
                else
                {
                    s.clear();
                    s.note[0].store ((int8_t) engine.lastNote[(size_t) t].load());
                    s.vel[0].store ((uint8_t) velo);
                    s.len[0].store (4);
                }
            }
            return;
        }

        if (padMode == PadMode::Scatter)
        {
            juce::ignoreUnused (shift);
            scatterPad (pad);
            return;
        }

        // NOTE
        UiEvent e;
        e.kind = UiEvent::NoteOn;
        e.track = (int8_t) t;
        e.b = (int16_t) velo;
        if (isSampler (t) && track (t).smp.get (SamplerP::Mode) == Choices::SmpSlice)
        {
            // SAMPLER en SLICE : chaque pad joue sa tranche (notes 36 a 51)
            e.a = (int16_t) (SamplerEngine::kSliceBaseNote + pad);
            if (engine.recArmed.load() && ! engine.playing.load())
            {
                auto& clip = currentClip (t);
                const int L = clipLength (t);
                stepCursor = juce::jlimit (0, L - 1, stepCursor);
                auto& s = clip.tone[(size_t) stepCursor];
                s.clear();
                s.note[0].store ((int8_t) e.a);
                s.vel[0].store ((uint8_t) velo);
                s.len[0].store (4);
                stepCursor = (stepCursor + 1) % L;
            }
        }
        else if (isDrum (t))
        {
            e.a = (int16_t) pad;
            engine.selectedInst[(size_t) t].store (pad);
            bindKnobs();
        }
        else
        {
            // touches de fonction du clavier
            if (pad == 0 || pad == 7)
            {
                const int oct = juce::jlimit (-5, 5, project.global.get (GlobalP::NoteOctave) + (pad == 0 ? -1 : 1));
                project.global.set (globalDefs, GlobalP::NoteOctave, oct);
                popup ("OCTAVE", formatParam (globalDefs[GlobalP::NoteOctave], oct), 600);
                return;
            }
            const bool stepRec = engine.recArmed.load() && ! engine.playing.load();
            if (stepRec)
                stepRecord (pad, shift);
            if (pad == 3)
            {
                if (! stepRec) popup ("REST/TIE", "REC a l'arret = pas a pas", 900);
                return;
            }
            e.a = (int16_t) padToNote (pad);
        }

        heldNotes[(size_t) pad] = e.a;
        padHeld[(size_t) pad] = true;
        engine.push (e);
    }

    void MCR7Editor::onPadRelease (int pad)
    {
        if (! padHeld[(size_t) pad])
            return;
        padHeld[(size_t) pad] = false;

        UiEvent e;
        e.kind = UiEvent::NoteOff;
        e.track = (int8_t) selTrack();
        e.a = (int16_t) heldNotes[(size_t) pad];
        engine.push (e);
        heldNotes[(size_t) pad] = -1;
    }

    // ===================================================================== VALUE / EXIT
    void MCR7Editor::onValueTurn (int delta, bool fast)
    {
        const bool shiftHeld = shiftLatched || juce::ModifierKeys::getCurrentModifiers().isShiftDown();
        if (menu)
        {
            if (shiftHeld)
                menu->moveRow (-delta);
            else if (auto* it = menu->selected())
            {
                if (it->change) it->change (delta * (fast ? it->coarseStep : 1));
                else menu->moveRow (-delta);   // sur une action : deplace le curseur
            }
            bindKnobs();
            repaintScreens();
            return;
        }

        if (padMode == PadMode::Scatter)
        {
            const int d = juce::jlimit (1, 10, project.global.get (GlobalP::ScatterDepth) + delta);
            project.global.set (globalDefs, GlobalP::ScatterDepth, d);
            popup ("SCATTER DEPTH", juce::String (d), 600);
            return;
        }

        const int t = selTrack();
        if (isDrum (t) && padMode == PadMode::Seq)
        {
            // TR-REC : VALUE choisit l'instrument a programmer
            const int inst = juce::jlimit (0, kDrumInsts - 1, selInst() + delta);
            engine.selectedInst[(size_t) t].store (inst);
            bindKnobs();
            auto* s = track (t).insts[(size_t) inst].firstSample();
            popup ("INST " + two (inst + 1), s != nullptr ? s->name : "(vide)", 800);
            return;
        }

        if (isLooper (t))
        {
            // piste LOOPER : VALUE regle la longueur de la boucle
            auto& clip = currentClip (t);
            static const int choices[] = { 1, 2, 4, 8, 16 };
            int idx = 0;
            for (int i = 0; i < 5; ++i) if (choices[i] <= clip.settings.get (ClipP::LoopBars)) idx = i;
            idx = juce::jlimit (0, 4, idx + (delta > 0 ? 1 : -1));
            clip.settings.set (clipDefs, ClipP::LoopBars, choices[idx]);
            popup ("LOOP LENGTH", juce::String (choices[idx]) + (choices[idx] > 1 ? " MESURES" : " MESURE"), 700);
            return;
        }

        // ecran d'accueil : + / - passent au son suivant / precedent de la banque
        if (shiftLatched) { shiftLatched = false; refreshButtons(); }
        browserStep (shiftHeld ? 0 : 1, delta);
    }

    void MCR7Editor::onValueEnter()
    {
        if (! menu) { commitAudition(); return; }
        if (menu)
            if (auto* it = menu->selected())
                if (it->action)
                {
                    auto fn = it->action;   // l'action peut fermer le menu
                    fn();
                    repaintScreens();
                }
    }

    void MCR7Editor::exitPressed (bool shift)
    {
        if (shift) { tapTempo(); return; }

        if (menu) { closeMenu(); return; }
        if (audition[(size_t) selTrack()].active) { cancelAllAuditions(); popup ("SON D'ORIGINE", "", 700); return; }
        if (stepSel >= 0) { stepSel = -1; bindKnobs(); return; }
        clearLatch = false;
        copyPending = false;
        refreshButtons();
    }

    void MCR7Editor::tapTempo()
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (! tapTimes.empty() && now - tapTimes.back() > 2000.0)
            tapTimes.clear();
        tapTimes.push_back (now);
        if (tapTimes.size() > 5) tapTimes.erase (tapTimes.begin());

        if (tapTimes.size() >= 2)
        {
            const double avg = (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
            project.global.set (globalDefs, GlobalP::Bpm, (int) std::lround (60000.0 / avg));
        }
        popup ("TAP TEMPO", juce::String (project.global.get (GlobalP::Bpm)) + " BPM", 800);
    }

    bool MCR7Editor::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::spaceKey)   { btnPlay.onClick ({}); return true; }
        if (k == juce::KeyPress::escapeKey)  { exitPressed (false); return true; }

        const int code = k.getKeyCode();
        // raccourcis d'edition
        const auto mods = k.getModifiers();
        if (mods.isCommandDown())
        {
            if (code == 'Z' || code == 'z') { if (mods.isShiftDown()) redo(); else undo(); return true; }
            if (code == 'Y' || code == 'y') { redo(); return true; }
            if (code == 'C' || code == 'c') { editAction (0); return true; }
            if (code == 'V' || code == 'v') { editAction (1); return true; }
            if (code == 'S' || code == 's') { btnSave.onClick ({}); return true; }
            if (code == 'O' || code == 'o') { loadProject(); return true; }
        }
        if (! k.getModifiers().isCommandDown() && code >= '1' && code < '1' + kNumTracks) { selectTrack (code - '1'); refreshBrowser(); repaintScreens(); return true; }
        if (menu)
        {
            // dans un menu : haut/bas = reglage, gauche/droite = valeur, PageUp/PageDown = section, Entree = action
            if (code == juce::KeyPress::upKey)    { menu->moveRow (-1); bindKnobs(); repaintScreens(); return true; }
            if (code == juce::KeyPress::downKey)  { menu->moveRow (1);  bindKnobs(); repaintScreens(); return true; }
            if (code == juce::KeyPress::leftKey)  { onValueTurn (-1, k.getModifiers().isShiftDown()); return true; }
            if (code == juce::KeyPress::rightKey) { onValueTurn (1,  k.getModifiers().isShiftDown()); return true; }
            if (code == juce::KeyPress::pageUpKey)   { menu->setTab (menu->tab - 1); bindKnobs(); repaintScreens(); return true; }
            if (code == juce::KeyPress::pageDownKey) { menu->setTab (menu->tab + 1); bindKnobs(); repaintScreens(); return true; }
            if (code == juce::KeyPress::returnKey)   { onValueEnter(); return true; }
            return false;
        }
        if (view == View::Seq && (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)) { editAction (2); return true; }
        // navigateur : haut/bas = son (on l'ecoute), gauche/droite = banque, Entree = garder, PageUp/PageDown = page
        if (code == juce::KeyPress::upKey)       { arrowPressed (0, -1, false); return true; }
        if (code == juce::KeyPress::downKey)     { arrowPressed (0, 1, false);  return true; }
        if (code == juce::KeyPress::leftKey)     { arrowPressed (-1, 0, false); return true; }
        if (code == juce::KeyPress::rightKey)    { arrowPressed (1, 0, false);  return true; }
        if (code == juce::KeyPress::returnKey)   { commitAudition(); return true; }
        if (code == juce::KeyPress::pageUpKey)   { browserStep (2, -1); return true; }
        if (code == juce::KeyPress::pageDownKey) { browserStep (2, 1);  return true; }
        // 1-6 : choisir la piste
        if (code >= '1' && code < '1' + kNumTracks) { selectTrack (code - '1'); refreshBrowser(); repaintScreens(); return true; }
        return false;
    }

    // ===================================================================== C1-C4
    MCR7Editor::KnobBinding MCR7Editor::makeToneKnob (int param, const juce::String& name)
    {
        KnobBinding b;
        b.name = name;
        b.min = toneDefs[param].min; b.max = toneDefs[param].max;
        b.get = [this, param] { return track (selTrack()).tone.common.get (param); };
        b.set = [this, param] (int v) { track (selTrack()).tone.set (param, v); };
        b.motionKind = Motion::ToneCommon; b.motionParam = param;
        b.format = [param] (int v) { return formatParam (toneDefs[param], v); };
        return b;
    }

    MCR7Editor::KnobBinding MCR7Editor::makeMixKnob (int param, const juce::String& name)
    {
        KnobBinding b;
        b.name = name;
        b.min = trackDefs[param].min; b.max = trackDefs[param].max;
        b.get = [this, param] { return track (selTrack()).mix.get (param); };
        b.set = [this, param] (int v) { track (selTrack()).mix.set (trackDefs, param, v); };
        b.motionKind = Motion::TrackMix; b.motionParam = param;
        b.format = [param] (int v) { return formatParam (trackDefs[param], v); };
        return b;
    }

    MCR7Editor::KnobBinding MCR7Editor::makeDrumKnob (int param, const juce::String& name)
    {
        KnobBinding b;
        b.name = name;
        b.min = drumDefs[param].min; b.max = drumDefs[param].max;
        b.get = [this, param] { return track (selTrack()).insts[(size_t) selInst()].p.get (param); };
        b.set = [this, param] (int v) { track (selTrack()).insts[(size_t) selInst()].p.set (drumDefs, param, v); };
        b.motionKind = Motion::DrumInst; b.motionParam = param; b.motionUsesInst = true;
        b.format = [param] (int v) { return formatParam (drumDefs[param], v); };
        return b;
    }

    MCR7Editor::KnobBinding MCR7Editor::makeSmpKnob (int param, const juce::String& name)
    {
        KnobBinding b;
        b.name = name;
        b.min = samplerDefs[param].min; b.max = samplerDefs[param].max;
        b.get = [this, param] { return track (selTrack()).smp.get (param); };
        b.set = [this, param] (int v) { track (selTrack()).smp.set (samplerDefs, param, v); };
        b.format = [param] (int v) { return formatParam (samplerDefs[param], v); };
        return b;
    }

    MCR7Editor::KnobBinding MCR7Editor::makeMfxTypeKnob()
    {
        // FX : le premier bouton choisit directement l'effet de la piste
        KnobBinding b;
        const int t = selTrack();
        MfxSlot& slot = isDrum (t) ? track (t).kitMfx : track (t).tone.mfx;
        b.name = "EFFET";
        b.min = 0; b.max = Mfx::NumTypes - 1;
        b.get = [&slot] { return slot.type.load(); };
        b.set = [this, &slot] (int v) { if (v != slot.type.load()) { Mfx::setType (slot, v); pendingReopen = true; } };
        b.format = [] (int v) { return juce::String (Mfx::info (v).name); };
        return b;
    }

    MCR7Editor::KnobBinding MCR7Editor::makeMfxKnob (bool depth)
    {
        // FX : reglage principal de l'effet choisi
        KnobBinding b;
        const int t = selTrack();
        const bool drum = isDrum (t);
        MfxSlot& slot = drum ? track (t).kitMfx : track (t).tone.mfx;
        const auto& ti = Mfx::info (slot.type.load());
        int idx = depth ? ti.depth : ti.prm;
        if (idx < 0) idx = ti.depth;
        if (idx < 0) return {};
        const auto& pd = ti.params[idx];
        b.name = juce::String (pd.name).toUpperCase();
        b.min = pd.min; b.max = pd.max;
        b.get = [&slot, idx] { return slot.get (idx); };
        b.set = [&slot, idx] (int v) { Mfx::setParam (slot, idx, v); };
        const int type = slot.type.load();
        b.format = [type, idx] (int v) { return formatParam (Mfx::info (type).params[idx], v); };
        b.motionKind = drum ? Motion::KitMfx : Motion::ToneMfx;
        b.motionParam = idx;
        return b;
    }

    void MCR7Editor::recordMotion (const KnobBinding& b, int value)
    {
        // MOTION : REC arme + lecture -> la valeur est ecrite sur le pas en cours
        if (b.motionKind == Motion::None || ! engine.recArmed.load() || ! engine.playing.load() || stepSel >= 0)
            return;
        const int t = selTrack();
        const int step = engine.playStep[(size_t) t].load();
        if (step < 0) return;
        auto& clip = currentClip (t);
        if (auto* lane = clip.findOrCreateLane (b.motionKind, b.motionParam, b.motionUsesInst ? selInst() : 0))
            lane->v[(size_t) step].store ((int16_t) value);
    }

    void MCR7Editor::bindKnobs()
    {
        for (auto& b : knobBindings) b = {};
        const int t = selTrack();

        if (menu)
        {
            // dans un menu, C1-C4 reglent les 4 reglages de la page affichee
            for (int i = 0; i < 4; ++i)
            {
                auto* it = menu->onPage (i);
                if (it == nullptr || ! it->get || ! it->set) continue;
                KnobBinding b;
                b.name = it->label;
                b.min = it->min; b.max = it->max;
                b.get = it->get;
                b.set = it->set;
                auto val = it->value;
                b.format = [val] (int) { return val ? val() : juce::String(); };
                knobBindings[(size_t) i] = b;
            }
            for (int i = 0; i < 4; ++i)
            {
                auto& k = cKnobs[(size_t) i];
                const auto& b = knobBindings[(size_t) i];
                if (b.valid() && b.max > b.min) k.slider.setRange (b.min, b.max, 1);
            }
            refreshKnobs();
            return;
        }

        if (stepSel >= 0 && padMode == PadMode::Seq)
        {
            // STEP EDIT
            const int step = juce::jlimit (0, kMaxSteps - 1, stepSel);
            if (isDrum (t))
            {
                auto cell = [this, step]() -> DrumCell& { return currentClip (selTrack()).drum[(size_t) step][(size_t) selInst()]; };
                knobBindings[0] = { "VEL", 0, 127, [cell] { return (int) cell().vel.load(); },
                                    [cell] (int v) { cell().vel.store ((uint8_t) v); },
                                    [] (int v) { return v == 0 ? juce::String ("OFF") : juce::String (v); } };
                knobBindings[1] = { "STA", -50, 50, [cell] { return (int) cell().sta.load(); },
                                    [cell] (int v) { cell().sta.store ((int8_t) v); },
                                    [] (int v) { return (v > 0 ? "+" : "") + juce::String (v) + "%"; } };
                knobBindings[2] = { "MTE", 0, 100, [cell] { return (int) cell().mte.load(); },
                                    [cell] (int v) { cell().mte.store ((uint8_t) v); },
                                    [] (int v) { return juce::String (v) + "%"; } };
                knobBindings[3] = { "SUB", 1, 3, [cell] { return (int) cell().sub.load(); },
                                    [cell] (int v) { cell().sub.store ((uint8_t) v); },
                                    [] (int v) { return v == 1 ? juce::String ("OFF") : "1/" + juce::String (v); } };
            }
            else
            {
                auto st = [this, step]() -> ToneStep& { return currentClip (selTrack()).tone[(size_t) step]; };
                knobBindings[0] = { "NOTE", -1, 127, [st] { return st().firstNote(); },
                                    [this, st] (int v)
                                    {
                                        auto& s = st();
                                        if (v < 0) { s.clear(); return; }
                                        int slot = 0;
                                        for (int i = 0; i < kNotesPerStep; ++i) if (s.note[(size_t) i].load() >= 0) { slot = i; break; }
                                        if (s.isEmpty()) { s.vel[0].store ((uint8_t) project.global.get (GlobalP::PadVelo)); s.len[0].store (4); }
                                        s.note[(size_t) slot].store ((int8_t) v);
                                    },
                                    [] (int v) { return noteName (v); } };
                knobBindings[1] = { "VEL", 1, 127, [st] { return (int) st().vel[0].load(); },
                                    [st] (int v) { for (auto& x : st().vel) x.store ((uint8_t) v); },
                                    [] (int v) { return juce::String (v); } };
                knobBindings[2] = { "STA", -50, 50, [st] { return (int) st().sta.load(); },
                                    [st] (int v) { st().sta.store ((int8_t) v); },
                                    [] (int v) { return (v > 0 ? "+" : "") + juce::String (v) + "%"; } };
                knobBindings[3] = { "LEN", 1, 128, [st] { return (int) st().len[0].load(); },
                                    [st] (int v) { for (auto& x : st().len) x.store ((uint8_t) v); },
                                    [] (int v) { return juce::String ((double) v / 4.0, 2); } };
            }
            refreshKnobs();
            return;
        }

        if (isLooper (t))
        {
            // piste LOOPER : niveau, pan, envois
            auto mixKnob = [this, t] (int prm, const char* name)
            {
                KnobBinding b;
                b.name = name;
                b.min = trackDefs[prm].min; b.max = trackDefs[prm].max;
                b.get = [this, t, prm] { return track (t).mix.get (prm); };
                b.set = [this, t, prm] (int v) { track (t).mix.set (trackDefs, prm, v); };
                b.format = [prm] (int v) { return formatParam (trackDefs[prm], v); };
                b.motionKind = Motion::TrackMix; b.motionParam = prm;
                return b;
            };
            knobBindings = { mixKnob (TrackP::Level, "LEVEL"), mixKnob (TrackP::Pan, "PAN"),
                             mixKnob (TrackP::RevSend, "REVERB"), mixKnob (TrackP::DlySend, "DELAY") };
            for (int i = 0; i < 4; ++i)
                cKnobs[(size_t) i].slider.setRange (knobBindings[(size_t) i].min, knobBindings[(size_t) i].max, 1);
            refreshKnobs();
            return;
        }

        if (isSampler (t))
        {
            switch (bank)
            {
                case Bank::Sound:
                    knobBindings = { makeSmpKnob (SamplerP::Coarse, "PITCH"), makeSmpKnob (SamplerP::Gain, "GAIN"),
                                     makeSmpKnob (SamplerP::Drive, "DRIVE"), makeSmpKnob (SamplerP::Tone, "TONE") };
                    break;
                case Bank::Env:
                    knobBindings = { makeSmpKnob (SamplerP::AenvA, "ATTACK"), makeSmpKnob (SamplerP::AenvD, "DECAY"),
                                     makeSmpKnob (SamplerP::AenvS, "SUSTAIN"), makeSmpKnob (SamplerP::AenvR, "RELEASE") };
                    break;
                case Bank::Filter:
                    knobBindings = { makeSmpKnob (SamplerP::FltType, "TYPE"), makeSmpKnob (SamplerP::Cutoff, "CUTOFF"),
                                     makeSmpKnob (SamplerP::Reso, "RESO"), makeSmpKnob (SamplerP::FenvDepth, "ENV AMOUNT") };
                    break;
                case Bank::Mod:
                    knobBindings = { makeSmpKnob (SamplerP::Start, "START"), makeSmpKnob (SamplerP::End, "END"),
                                     makeSmpKnob (SamplerP::Mode, "MODE"), makeSmpKnob (SamplerP::Root, "ROOT") };
                    break;
                case Bank::Fx:
                    knobBindings = { makeMfxTypeKnob(), makeMfxKnob (false),
                                     makeMixKnob (TrackP::RevSend, "REVERB"), makeMixKnob (TrackP::DlySend, "DELAY") };
                    break;
            }
        }
        else if (! isDrum (t))
        {
            switch (bank)
            {
                case Bank::Sound:
                    knobBindings = { makeToneKnob (ToneP::Coarse, "PITCH"), makeToneKnob (ToneP::Level, "GAIN"),
                                     makeToneKnob (ToneP::DriveOfs, "DRIVE"), makeToneKnob (ToneP::ToneOfs, "TONE") };
                    break;
                case Bank::Env:
                    knobBindings = { makeToneKnob (ToneP::AttackOfs, "ATTACK"), makeToneKnob (ToneP::DecayOfs, "DECAY"),
                                     makeToneKnob (ToneP::SustainOfs, "SUSTAIN"), makeToneKnob (ToneP::ReleaseOfs, "RELEASE") };
                    break;
                case Bank::Filter:
                    knobBindings = { makeToneKnob (ToneP::CutoffOfs, "CUTOFF"), makeToneKnob (ToneP::ResoOfs, "RESO"),
                                     makeToneKnob (ToneP::FenvDepthOfs, "ENV AMOUNT"), makeToneKnob (ToneP::LfoFilterOfs, "LFO FILTER") };
                    break;
                case Bank::Mod:
                    knobBindings = { makeToneKnob (ToneP::LfoRateOfs, "LFO RATE"), makeToneKnob (ToneP::LfoPitchOfs, "LFO PITCH"),
                                     makeToneKnob (ToneP::LfoAmpOfs, "LFO AMP"), makeToneKnob (ToneP::Pan, "PAN") };
                    break;
                case Bank::Fx:
                    knobBindings = { makeMfxTypeKnob(), makeMfxKnob (false),
                                     makeMixKnob (TrackP::RevSend, "REVERB"), makeMixKnob (TrackP::DlySend, "DELAY") };
                    break;
            }
        }
        else
        {
            switch (bank)
            {
                case Bank::Sound:
                    knobBindings = { makeDrumKnob (DrumP::Coarse, "PITCH"), makeDrumKnob (DrumP::Level, "GAIN"),
                                     makeDrumKnob (DrumP::Drive, "DRIVE"), makeDrumKnob (DrumP::Tone, "TONE") };
                    break;
                case Bank::Env:
                    knobBindings = { makeDrumKnob (DrumP::AenvA, "ATTACK"), makeDrumKnob (DrumP::AenvD, "DECAY"),
                                     makeDrumKnob (DrumP::AenvS, "SUSTAIN"), makeDrumKnob (DrumP::AenvR, "RELEASE") };
                    break;
                case Bank::Filter:
                    knobBindings = { makeDrumKnob (DrumP::FltType, "TYPE"), makeDrumKnob (DrumP::Cutoff, "CUTOFF"),
                                     makeDrumKnob (DrumP::Reso, "RESO"), makeDrumKnob (DrumP::FenvDepth, "ENV AMOUNT") };
                    break;
                case Bank::Mod:
                    knobBindings = { makeDrumKnob (DrumP::PenvDepth, "PITCH DROP"), makeDrumKnob (DrumP::PenvD, "DROP TIME"),
                                     makeDrumKnob (DrumP::Pan, "PAN"), makeDrumKnob (DrumP::Variation, "VARIATION") };
                    break;
                case Bank::Fx:
                    knobBindings = { makeMfxTypeKnob(), makeMfxKnob (false),
                                     makeMixKnob (TrackP::RevSend, "REVERB"), makeMixKnob (TrackP::DlySend, "DELAY") };
                    break;
            }
        }

        for (int i = 0; i < 4; ++i)
        {
            auto& k = cKnobs[(size_t) i];
            const auto& b = knobBindings[(size_t) i];
            k.slider.setEnabled (b.valid());
            if (b.valid())
            {
                k.slider.setRange (b.min, b.max, 1);
                k.slider.setValue (b.get(), juce::dontSendNotification);
            }
        }
        refreshKnobs();
    }

    void MCR7Editor::refreshKnobs()
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& k = cKnobs[(size_t) i];
            const auto& b = knobBindings[(size_t) i];
            k.slider.setEnabled (b.valid());
            if (! b.valid())
            {
                if (k.caption != "-") { k.caption = "-"; k.valueText = {}; k.repaint(); }
                continue;
            }

            if (k.slider.getMinimum() != b.min || k.slider.getMaximum() != b.max)
                k.slider.setRange (b.min, b.max, 1);
            int shown = b.get();
            const bool locked = lockMode && gridStep >= 0 && ! menu && b.motionKind != 0;
            if (locked)
            {
                const int lv = lockValue (b.motionKind, b.motionParam, b.motionUsesInst ? selInst() : 0);
                if (lv != Motion::kEmpty) shown = lv;
            }
            if (! k.slider.isMouseButtonDown() && (int) k.slider.getValue() != shown)
                k.slider.setValue (shown, juce::dontSendNotification);

            k.slider.setColour (juce::Slider::rotarySliderFillColourId, locked ? Colours::gold : Colours::accent);
            const auto cap = b.name.substring (0, 16);
            const auto val = b.format ? b.format (shown) : juce::String();
            if (k.caption != cap || k.valueText != val) { k.caption = cap; k.valueText = val; k.repaint(); }
        }

        for (int t = 0; t < kNumTracks; ++t)
            if (! faders[(size_t) t].isMouseButtonDown())
                faders[(size_t) t].setValue (track (t).mix.get (TrackP::Level), juce::dontSendNotification);

        {
            const auto& slot = project.globalMfx;
            const auto& ti = Mfx::info (slot.type.load());
            Knob* ks[2] = { &fxPrm, &fxDepth };
            const int idxs[2] = { ti.prm, ti.depth };
            for (int k = 0; k < 2; ++k)
            {
                auto& sl = ks[k]->slider;
                const int idx = idxs[k];
                sl.setEnabled (idx >= 0);
                if (idx < 0) continue;
                const auto& pd = ti.params[idx];
                if ((int) sl.getMinimum() != pd.min || (int) sl.getMaximum() != pd.max)
                    sl.setRange (pd.min, pd.max, 1);
                if (! sl.isMouseButtonDown() && (int) sl.getValue() != slot.get (idx))
                    sl.setValue (slot.get (idx), juce::dontSendNotification);
                sl.setColour (juce::Slider::rotarySliderFillColourId, project.globalMfxOn.load() ? Colours::accent : Colours::textDim);
                const auto cap = juce::String (pd.name).toUpperCase(), val = formatParam (pd, slot.get (idx));
                if (ks[k]->caption != cap || ks[k]->valueText != val) { ks[k]->caption = cap; ks[k]->valueText = val; ks[k]->repaint(); }
            }
        }
    }

    // ===================================================================== rafraichissement
    void MCR7Editor::timerCallback()
    {
        if (proc.projectGeneration.load() != lastGeneration)
        {
            lastGeneration = proc.projectGeneration.load();
            for (int t = 0; t < kNumTracks; ++t) soundClipShown[(size_t) t] = track (t).currentClip.load();
            stepSel = -1;
            page = 0;
            closeMenu();
            bindKnobs();
        }

        if (++blinkCounter >= 8)
        {
            blinkCounter = 0;
            PanelButton::blinkPhase = ! PanelButton::blinkPhase;
        }

        if (pendingReopen)
        {
            pendingReopen = false;
            bindKnobs();
            if (menu && menuReopen) menuReopen();
        }

        if (engine.loopState.load() == MachineEngine::LoopDone)
            finishLoopRecording();
        syncClipSoundNames();

        page = juce::jlimit (0, numPages (selTrack()) - 1, page);
        refreshKnobs();
        refreshPads();
        refreshHome();
        refreshChips();
        refreshButtons();
        refreshStepPanel();
        refreshHelp();
        repaintScreens();
        if (seqGrid && seqGrid->isVisible()) seqGrid->repaint();
        if (mixerView && mixerView->isVisible()) mixerView->repaint();
        for (auto& st : strips) st->repaint();
        clipGrid->repaint();
        lockList->repaint();
        bpmBox->repaint();
        {
            const float sc = (float) getWidth() / (float) kW;   // barre du haut (master, scene) et titres des blocs
            repaint ((int) (880 * sc), 0, (int) (310 * sc), (int) (64 * sc));
            repaint ((int) (1298 * sc), (int) (76 * sc), (int) (290 * sc), (int) (34 * sc));
            repaint ((int) (274 * sc), (int) (670 * sc), (int) (520 * sc), (int) (34 * sc));
        }
    }

    void MCR7Editor::refreshButtons()
    {
        btnShift.lit = shiftLatched;
        btnMfx.lit = project.globalMfxOn.load();
        btnMfx.repaint();
        btnSound.lit  = bank == Bank::Sound  && stepSel < 0;
        btnEnv.lit    = bank == Bank::Env    && stepSel < 0;
        btnFilter.lit = bank == Bank::Filter && stepSel < 0;
        btnMod.lit    = bank == Bank::Mod    && stepSel < 0;
        btnFx.lit     = bank == Bank::Fx     && stepSel < 0;
        btnClip.lit = padMode == PadMode::Clip;
        btnClip.blink = false;
        btnScenePads.lit = padMode == PadMode::Scene;
        btnTrig.lit = ! lockMode;
        btnLocks.lit = lockMode;
        btnLocks.ledColour = Colours::gold;
        btnFill.lit = engine.fill.load();
        btnUndo.setEnabled (! undoStack.empty());
        btnRedo.setEnabled (! redoStack.empty());
        for (int i = 0; i < 4; ++i) { scopeBtns[(size_t) i]->lit = editScope == i; scopeBtns[(size_t) i]->repaint(); }
        for (auto* b : { &btnScenePads, &btnTrig, &btnLocks, &btnFill, &btnUndo, &btnRedo }) b->repaint();
        btnSeq.lit  = padMode == PadMode::Seq;
        btnNote.lit = padMode == PadMode::Note;
        btnScatter.lit = padMode == PadMode::Scatter || project.scatterOn.load();
        btnScatter.blink = project.scatterOn.load() && padMode != PadMode::Scatter;
        btnRec.lit  = engine.recArmed.load();
        btnRec.ledColour = Colours::warn;
        btnRec.blink = engine.recArmed.load() && ! engine.playing.load();
        {
            const int ls = engine.loopState.load();
            if (ls == MachineEngine::LoopArmed)     { btnRec.lit = true; btnRec.blink = true; }
            if (ls == MachineEngine::LoopRecording) { btnRec.lit = true; btnRec.blink = false; }
        }
        btnPlay.lit = engine.playing.load();
        btnProject.lit = clearLatch;
        btnProject.blink = clearLatch;
        btnFx.blink = copyPending;
        if (copyPending) btnFx.lit = true;

        const int pages = numPages (selTrack());
        btnMeasPrev.lit = page > 0;
        btnMeasNext.lit = page < pages - 1;

        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& b = *trackSel[(size_t) t];
            b.lit = t == selTrack();
            b.blink = project.tracks[(size_t) t].queuedClip.load() != -1;
            if (b.blink) b.lit = true;
            b.repaint();
        }

        for (auto* b : { &btnShift, &btnSound, &btnEnv, &btnFilter, &btnMod, &btnFx, &btnClip, &btnSeq, &btnNote, &btnScatter,
                         &btnRec, &btnPlay, &btnProject, &btnMeasPrev, &btnMeasNext })
            b->repaint();
    }

    void MCR7Editor::refreshPads()
    {
        const int t = selTrack();
        auto& tr = track (t);
        const auto col = Colours::track (t);
        const bool playing = engine.playing.load();
        const int playStep = engine.playStep[(size_t) t].load();
        const bool blinkOn = PanelButton::blinkPhase;

        for (int i = 0; i < kNumPads; ++i)
        {
            auto& p = *pads[(size_t) i];
            p.colour = col;
            p.outline = false;
            p.label = {};
            p.subLabel = {};
            p.brightness = 0.0f;

            if (padMode == PadMode::Clip)
            {
                const auto& clip = tr.clips[(size_t) i];
                const bool hasNotes = clip.hasContent();
                const bool current = tr.currentClip.load() == i;
                const bool queued = tr.queuedClip.load() == i;

                p.label = "CLIP " + two (i + 1);
                if (current && tr.running.load())
                {
                    p.brightness = playing ? 1.0f : 0.75f;
                    p.subLabel = playing ? "PLAY" : "";
                }
                else if (queued)          p.brightness = blinkOn ? 0.9f : 0.25f;
                else if (current)         { p.brightness = 0.2f; p.outline = true; p.subLabel = "STOP"; }
                else if (hasNotes)        p.brightness = 0.32f;
                if (copyPending && blinkOn) p.outline = true;
            }
            else if (padMode == PadMode::Scene)
            {
                const auto& sc = project.scenes[(size_t) i];
                p.label = "SCENE " + juce::String (i + 1);
                p.colour = Colours::accent;
                const int a = project.global.get (GlobalP::ChainStart) - 1, b = project.global.get (GlobalP::ChainEnd) - 1;
                const bool inChain = project.global.get (GlobalP::ChainSw) == 1 && i >= juce::jmin (a, b) && i <= juce::jmax (a, b);
                if (project.currentScene.load() == i) p.brightness = 1.0f;
                else if (sc.used.load())               p.brightness = 0.35f;
                else                                   p.brightness = 0.05f;
                if (inChain) p.subLabel = "CHAIN";
                if (sc.used.load()) p.outline = inChain;
            }
            else if (isLooper (t) && padMode != PadMode::Scatter)
            {
                p.brightness = 0.04f;
            }
            else if (padMode == PadMode::Seq)
            {
                const int step = page * kStepsPerPage + i;
                const int L = clipLength (t);
                if (step >= L) { p.colour = Colours::padOff; continue; }

                auto& clip = currentClip (t);
                if (isDrum (t))
                {
                    const auto& c = clip.drum[(size_t) step][(size_t) selInst()];
                    const int v = c.vel.load();
                    if (v > 0)
                    {
                        p.brightness = 0.45f + 0.55f * (float) v / 127.0f;
                        if (c.sub.load() > 1) p.subLabel = "1/" + juce::String ((int) c.sub.load());
                        else if (c.mte.load() > 0) p.subLabel = juce::String ((int) c.mte.load()) + "%";
                    }
                    else p.brightness = (i % 4 == 0) ? 0.14f : 0.07f;
                }
                else
                {
                    const auto& s = clip.tone[(size_t) step];
                    if (! s.isEmpty())
                    {
                        p.brightness = 0.85f;
                        p.label = noteName (s.firstNote());
                        int count = 0;
                        for (auto& n : s.note) if (n.load() >= 0) ++count;
                        if (count > 1) p.subLabel = "+" + juce::String (count - 1);
                    }
                    else p.brightness = (i % 4 == 0) ? 0.14f : 0.07f;
                }

                if (step == stepSel) { p.colour = Colours::warn; p.brightness = 1.0f; }
                if (playing && step == playStep) p.outline = true;
            }
            else if (padMode == PadMode::Scatter)
            {
                const int type = project.global.get (GlobalP::ScatterType);
                const bool on = project.scatterOn.load();
                p.colour = Colours::warn;
                if (i < kNumScatterTypes)
                {
                    p.label = scatterTypeNames[i];
                    p.brightness = (i == type) ? (on ? 1.0f : 0.45f) : 0.12f;
                    if (i == type) p.outline = true;
                }
                else if (i == 15) { p.label = "OFF"; p.brightness = on ? 0.2f : 0.05f; }
            }
            else // NOTE
            {
                if (isDrum (t))
                {
                    auto* s = tr.insts[(size_t) i].firstSample();
                    p.label = s != nullptr ? s->name : juce::String ("-");
                    p.brightness = s != nullptr ? 0.3f : 0.05f;
                    if (i == selInst()) { p.brightness = 0.6f; p.outline = true; }
                }
                else
                {
                    const int n = padToNote (i);
                    p.brightness = n >= 0 && n % 12 == 0 ? 0.25f : 0.0f;
                    if (n >= 0 && (i == 8 || i == 15)) p.label = noteName (n);
                    if (i == 0 || i == 7) p.label = formatParam (globalDefs[GlobalP::NoteOctave], project.global.get (GlobalP::NoteOctave));
                }
                if (padHeld[(size_t) i]) p.brightness = 1.0f;
            }
        }

        for (auto& p : pads) p->repaint();
    }

    void MCR7Editor::refreshHome()
    {
        mainScreen.navSel = navSel;
        if (! menu) refreshBrowser();
        auto& h = mainScreen.home;
        h.project = project.name;
        h.tempo = (proc.hasHostTransport() ? "HOST " : "") + juce::String (engine.currentBpm.load(), 1) + " BPM";

        const double pos = engine.position.load();
        const int bar = (int) std::floor (pos / 4.0) + 1;
        const int beat = (int) std::floor (std::fmod (pos, 4.0)) + 1;
        h.position = "BAR " + juce::String (bar) + "." + juce::String (beat);
        h.playing = engine.playing.load();
        h.rec = engine.recArmed.load();

        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& tr = track (t);
            auto& ht = h.tracks[(size_t) t];
            ht.type = trackTypeName (tr.type.load());
            ht.selected = t == selTrack();
            ht.running = tr.running.load();
            ht.meter = engine.meter[(size_t) t].load();
            const int q = tr.queuedClip.load();
            ht.clip = q == -2 ? "STOP>" : (q >= 0 ? "> " + two (q + 1) : (ht.running ? "CLIP " + two (tr.currentClip.load() + 1) : "STOP"));

            if (isLooper (t))
            {
                const auto& clip = tr.clips[(size_t) tr.currentClip.load()];
                auto* lp = clip.loop.load();
                const int bars = clip.settings.get (ClipP::LoopBars);
                const int ls = engine.loopState.load();
                if (engine.loopTrack.load() == t && ls == MachineEngine::LoopRecording)
                    ht.sound = "REC " + juce::String ((int) (engine.loopProgress.load() * 100.0f)) + "%";
                else if (engine.loopTrack.load() == t && ls == MachineEngine::LoopArmed)
                    ht.sound = "REC ATTEND LA MESURE";
                else
                    ht.sound = (lp != nullptr ? lp->name.substring (0, 10) : juce::String ("(vide)")) + " " + juce::String (bars) + "BAR";
            }
            else if (isSampler (t))
            {
                ht.sound = tr.smpName.substring (0, 12) + (tr.smp.get (SamplerP::Mode) == Choices::SmpSlice ? " SLICE" : " KEY");
            }
            else if (isDrum (t))
            {
                auto* s = tr.insts[(size_t) engine.selectedInst[(size_t) t].load()].firstSample();
                ht.sound = "INST " + two (engine.selectedInst[(size_t) t].load() + 1) + (s != nullptr ? " " + s->name : "");
            }
            else
            {
                ht.sound = tr.tone.name.substring (0, 10) + " ";
                for (int p = 0; p < kNumPartials; ++p)
                    ht.sound << (tr.tone.getP (p, PartialP::Switch) == 1 ? juce::String (p + 1) : juce::String ("-"));
            }
        }

        const int t = selTrack();
        switch (padMode)
        {
            case PadMode::Clip: h.mode = "PAD: CLIP"; break;
            case PadMode::Seq:
                h.mode = "PAD: SEQ  MEAS " + juce::String (page + 1) + "/" + juce::String (numPages (t))
                       + (isDrum (t) ? "  INST " + two (selInst() + 1) : "");
                break;
            case PadMode::Scene:
            {
                const int cs = project.currentScene.load();
                h.mode = "PAD: SCENE" + (cs >= 0 ? "  " + juce::String (cs + 1) : juce::String())
                       + (project.global.get (GlobalP::ChainSw) == 1 ? "  CHAIN ON" : "");
                break;
            }
            case PadMode::Scatter:
                h.mode = juce::String ("PAD: SCATTER  ") + scatterTypeNames[project.global.get (GlobalP::ScatterType)]
                       + "  DEPTH " + juce::String (project.global.get (GlobalP::ScatterDepth))
                       + (project.scatterOn.load() ? "  ON" : "  OFF");
                break;
            case PadMode::Note:
                h.mode = "PAD: NOTE  OCT " + formatParam (globalDefs[GlobalP::NoteOctave], project.global.get (GlobalP::NoteOctave));
                break;
        }
        if (clearLatch) h.mode = "CLEAR : appuie sur un pad";
        if (copyPending) h.mode = "COPY : pad CLIP de destination";

        const char* banks[] = { "SOUND", "FILTER", "MOD", "FX" };
        h.bank = banks[(int) bank];

        for (int i = 0; i < 4; ++i)
        {
            const auto& b = knobBindings[(size_t) i];
            h.knobNames[(size_t) i]  = b.valid() ? b.name : "-";
            h.knobValues[(size_t) i] = b.valid() ? b.format (b.get()) : "";
        }

        // STEP EDIT
        h.measure = page;
        h.measures = numPages (t);
        if (engine.recArmed.load() && ! engine.playing.load() && padMode == PadMode::Note && ! isDrum (t))
            h.mode = "STEP REC  pas " + juce::String (stepCursor + 1) + "/" + juce::String (clipLength (t)) + "   (REST/TIE : avancer, clic droit : lier)";

        for (int tt = 0; tt < kNumTracks; ++tt)
        {
            auto& ht = h.tracks[(size_t) tt];
            if (isDrum (tt))
            {
                ht.sound = track (tt).kitName;
                ht.category = "KIT";
            }
            else if (isSampler (tt))
            {
                ht.sound = track (tt).smpName;
                ht.category = track (tt).smp.get (SamplerP::Mode) == Choices::SmpSlice ? "SAMPLER SLICE" : "SAMPLER KEY";
            }
            else
            {
                ht.sound = track (tt).tone.name;
                const int pi = findTonePreset (track (tt).tone.name);
                ht.category = pi >= 0 ? juce::String (tonePresetCategory (pi)) : juce::String ("USER");
                juce::String ptl = "  PTL ";
                for (int p = 0; p < kNumPartials; ++p)
                    ptl << (track (tt).tone.getP (p, PartialP::Switch) == 1 ? juce::String (p + 1) : juce::String ("-"));
                ht.category << ptl;
            }
        }

        auto& se = mainScreen.stepEdit;
        se.active = stepSel >= 0 && padMode == PadMode::Seq;
        if (se.active)
        {
            se.title = "STEP EDIT  TR" + juce::String (t + 1) + "  STEP " + juce::String (stepSel + 1)
                     + (isDrum (t) ? "  INST " + two (selInst() + 1) : "");
            for (int i = 0; i < 4; ++i)
            {
                const auto& b = knobBindings[(size_t) i];
                se.names[(size_t) i] = b.valid() ? b.name : "";
                se.values[(size_t) i] = b.valid() ? b.format (b.get()) : "";
            }
        }
        detailScreen.home = mainScreen.home;
        detailScreen.stepEdit = mainScreen.stepEdit;
    }

    void MCR7Editor::refreshChips()
    {
        std::vector<Chip> chips;
        if (menu && menu->title.startsWith ("TONE EDIT"))
        {
            auto& tn = track (selTrack()).tone;
            for (int p = 0; p < kNumPartials; ++p)
                chips.push_back ({ "PARTIAL " + juce::String (p + 1), p == selPartial, tn.getP (p, PartialP::Switch) == 1 });
        }
        else if (menu && menu->title.startsWith ("KIT EDIT"))
        {
            auto& in = track (selTrack()).insts[(size_t) selInst()];
            for (int l = 0; l < kNumLayers; ++l)
                chips.push_back ({ "WAVE " + juce::String (l + 1), l == selLayer, in.layers[(size_t) l].sample.load() != nullptr });
        }
        detailScreen.chips = chips;
    }

    // ===================================================================== menus
    void MCR7Editor::openMenu (std::unique_ptr<Menu> m, std::function<void()> reopen)
    {
        cancelAllAuditions();
        // en rouvrant le meme menu (changement de piste), on garde l'onglet et la ligne
        if (menu && m && menu->title.upToFirstOccurrenceOf (" ", false, false) == m->title.upToFirstOccurrenceOf (" ", false, false))
        {
            m->tab = juce::jlimit (0, (int) m->tabs.size() - 1, menu->tab);
            m->row = menu->row;
        }
        menu = std::move (m);
        menuReopen = std::move (reopen);
        {
            // l'onglet de l'ecran suit le menu ouvert, quelle que soit la facon de l'ouvrir
            struct T { const char* prefix; int tab; };
            static const T map[] = { { "TONE EDIT", 1 }, { "KIT EDIT", 1 }, { "LOOPER EDIT", 1 }, { "SAMPLER EDIT", 1 }, { "CLIP EDIT", 5 },
                                     { "FIRST/LAST", 5 }, { "TRACK SETTING", 6 }, { "NOTE MODE", 7 }, { "FX EDIT", 8 },
                                     { "SCATTER", 9 }, { "SCENE", 3 }, { "RECORDING", 10 }, { "PROJECT", 11 }, { "TEMPO", 11 } };
            navSel = -1;
            for (auto& e : map) if (menu->title.startsWith (e.prefix)) navSel = e.tab;
            if (view != View::Menu) lastView = view;
            view = View::Menu;
            if (seqGrid) seqGrid->setVisible (false);
            if (mixerView) mixerView->setVisible (false);
            mainScreen.overlay = false;
            mainScreen.navSel = navSel;
        }
        mainScreen.menu = detailScreen.menu = menu.get();
        refreshChips();
        bindKnobs();
        repaintScreens();
    }

    void MCR7Editor::closeMenu()
    {
        const bool hadMenu = menu != nullptr;
        mainScreen.menu = detailScreen.menu = nullptr;
        menu.reset();
        menuReopen = nullptr;
        if (hadMenu || view == View::Menu) showView (lastView == View::Menu ? View::Seq : lastView);
        detailScreen.chips.clear();
        bindKnobs();
        repaintScreens();
    }

    void MCR7Editor::comingSoon (const juce::String& what, const juce::String& version)
    {
        popup (what, "arrive en " + version, 1400);
    }

    void MCR7Editor::openToneEdit()
    {
        const int t = selTrack();
        auto& tone = track (t).tone;
        auto m = std::make_unique<Menu>();
        m->title = "TONE EDIT  TRACK " + juce::String (t + 1);

        // reglages communs
        m->tabs.push_back (pageFromDefs ("SOUND", tone.common, toneDefs, "COMMON"));
        m->tabs.push_back (pageFromDefs ("STRUCT", tone.common, toneDefs, "STRUCTURE"));
        m->tabs.push_back (pageFromDefs ("UNISON", tone.common, toneDefs));

        // pages d'un partial : le partial edite se choisit avec les cases PARTIAL 1-4 (ecran de detail)
        // ou avec le premier reglage de chaque page
        auto partialPage = [this] (const juce::String& page)
        {
            MenuTab tab;
            tab.name = page;
            tab.items.push_back (pickerItem ("PARTIAL", 0, kNumPartials - 1,
                                             [this] { return selPartial; },
                                             [this] (int v) { selPartial = v; },
                                             [] (int v) { return juce::String (v + 1); }));

            for (int i = 0; i < PartialP::Count; ++i)
            {
                if (page != partialDefs[i].page) continue;
                tab.items.push_back (dynItem (partialDefs[i],
                    [this, i] { return track (selTrack()).tone.getP (selPartial, i); },
                    [this, i] (int v) { track (selTrack()).tone.setP (selPartial, i, v); }));
            }

            if (page == "OSC")
            {
                tab.items.push_back (infoItem ("PCM Sample", [this]
                {
                    auto* s = track (selTrack()).tone.pcm[(size_t) selPartial].load();
                    return s != nullptr ? s->name : juce::String ("(aucun)");
                }));
                tab.items.push_back (actionItem ("LOAD PCM SAMPLE...", [this] { choosePcm (selTrack(), selPartial); }));
                tab.items.push_back (actionItem ("COPIER VERS LES AUTRES PARTIALS", [this]
                {
                    auto& tn = track (selTrack()).tone;
                    for (int p = 0; p < kNumPartials; ++p)
                        if (p != selPartial)
                        {
                            const int sw = tn.getP (p, PartialP::Switch);
                            tn.partials[(size_t) p].copyFrom (tn.partials[(size_t) selPartial]);
                            tn.setP (p, PartialP::Switch, sw);
                        }
                    popup ("PARTIAL " + juce::String (selPartial + 1), "COPIE");
                }));
            }
            return tab;
        };

        for (auto* pg : { "OSC", "FM", "WTABLE", "PHYSICAL", "DRIVE", "PITCH", "FILTER", "FENV", "AMP", "AENV", "LFO1", "LFO2", "STEP1", "STEP2", "EQ", "RANGE" })
            m->tabs.push_back (partialPage (pg));

        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return track (selTrack()).tone.mfx; }, false));
        m->tabs.push_back (pageFromDefs ("MATRIX", tone.common, toneDefs));
        m->tabs.push_back (pageFromDefs ("OFFSET", tone.common, toneDefs));

        // banque de sons ANKS + fichiers
        MenuTab lib;
        lib.name = "LIBRARY";
        lib.items.push_back (infoItem ("Son actuel", [this] { return track (selTrack()).tone.name; }));
        lib.items.push_back (actionItem ("SAVE TONE...", [this] { saveToneFile(); }));
        lib.items.push_back (actionItem ("LOAD TONE...", [this] { loadToneFile(); }));
        lib.items.push_back (actionItem ("INIT TONE", [this]
        {
            track (selTrack()).tone.reset();
            popup ("TONE", "INIT TONE");
        }));
        for (int i = 0; i < numTonePresets(); ++i)
        {
            const juce::String label = juce::String (tonePresetCategory (i)).paddedRight (' ', 5) + " " + tonePresetName (i);
            lib.items.push_back (actionItem (label, [this, i]
            {
                applyTonePreset (track (selTrack()).tone, i);
                popup ("TONE", tonePresetName (i));
            }));
        }
        m->tabs.push_back (std::move (lib));

        openMenu (std::move (m), [this] { openSoundEdit(); });
    }

    void MCR7Editor::openKitEdit()
    {
        const int t = selTrack();
        auto m = std::make_unique<Menu>();
        m->title = "KIT EDIT  TRACK " + juce::String (t + 1);

        auto instPicker = [this]
        {
            return pickerItem ("INST", 0, kDrumInsts - 1,
                               [this] { return selInst(); },
                               [this] (int v) { engine.selectedInst[(size_t) selTrack()].store (v); },
                               [this] (int v)
                               {
                                   auto* s = track (selTrack()).insts[(size_t) v].firstSample();
                                   return two (v + 1) + " " + (s != nullptr ? s->name : juce::String ("(vide)"));
                               });
        };

        // pages de l'instrument choisi
        auto instPage = [this, instPicker] (const juce::String& page)
        {
            MenuTab tab;
            tab.name = page;
            tab.items.push_back (instPicker());
            for (int i = 0; i < DrumP::Count; ++i)
            {
                if (page != drumDefs[i].page) continue;
                tab.items.push_back (dynItem (drumDefs[i],
                    [this, i] { return track (selTrack()).insts[(size_t) selInst()].p.get (i); },
                    [this, i] (int v) { track (selTrack()).insts[(size_t) selInst()].p.set (drumDefs, i, v); }));
            }
            return tab;
        };

        m->tabs.push_back (instPage ("SOUND"));

        // couches (WAVE 1-3)
        MenuTab wave;
        wave.name = "WAVE";
        wave.items.push_back (instPicker());
        wave.items.push_back (pickerItem ("WAVE", 0, kNumLayers - 1, [this] { return selLayer; }, [this] (int v) { selLayer = v; },
                                          [] (int v) { return juce::String (v + 1) + " / 3"; }));
        wave.items.push_back (infoItem ("Sample", [this]
        {
            auto* s = track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].sample.load();
            return s != nullptr ? s->name : juce::String ("(vide)");
        }));
        wave.items.push_back (actionItem ("LOAD SAMPLE...", [this] { chooseSample (selTrack(), selInst(), selLayer); }));
        for (int i = 0; i < LayerP::Count; ++i)
            wave.items.push_back (dynItem (layerDefs[i],
                [this, i] { return track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].p.get (i); },
                [this, i] (int v) { track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].p.set (layerDefs, i, v); }));
        wave.items.push_back (actionItem ("CLEAR SAMPLE", [this]
        {
            project.clearDrumSample (selTrack(), selInst(), selLayer);
            popup ("WAVE " + juce::String (selLayer + 1), "VIDE");
        }));
        m->tabs.push_back (std::move (wave));

        for (auto* pg : { "ENV", "FILTER", "MOD" })
            m->tabs.push_back (instPage (pg));
        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return track (selTrack()).kitMfx; }, false));

        MenuTab kit;
        kit.name = "KIT";
        kit.items.push_back (infoItem ("Kit", [this] { return track (selTrack()).kitName; }));
        kit.items.push_back (actionItem ("SAVE KIT...", [this] { saveKitFile(); }));
        kit.items.push_back (actionItem ("LOAD KIT...", [this] { loadKitFile(); }));
        for (int i = 0; i < numKitPresets(); ++i)
            kit.items.push_back (actionItem (juce::String ("KIT  ") + kitPresetName (i), [this, t, i]
            {
                applyKitPreset (project, t, i);
                popup ("KIT", kitPresetName (i));
            }));
        kit.items.push_back (actionItem ("VIDER LE KIT", [this, t]
        {
            for (int i = 0; i < kDrumInsts; ++i) project.clearDrumSample (t, i);
            popup ("KIT", "VIDE");
        }));
        kit.items.push_back (actionItem ("COPIER L'INST VERS TOUS LES PADS", [this, t]
        {
            const auto& src = track (t).insts[(size_t) selInst()].p;
            for (int i = 0; i < kDrumInsts; ++i)
                if (i != selInst()) track (t).insts[(size_t) i].p.copyFrom (src);
            popup ("KIT", "REGLAGES COPIES");
        }));
        m->tabs.push_back (std::move (kit));

        openMenu (std::move (m), [this] { openSoundEdit(); });
    }



    void MCR7Editor::openTrackSetting (int t)
    {
        auto& tr = track (t);
        auto m = std::make_unique<Menu>();
        m->title = "TRACK SETTING  TRACK " + juce::String (t + 1);

        MenuTab gen;
        gen.name = "GEN";
        MenuItem type;
        type.label = "Type";
        type.value = [this, t] { return juce::String (trackTypeName (track (t).type.load())); };
        type.change = [this, t] (int d)
        {
            int nt = track (t).type.load();
            do nt += d; while (nt >= 0 && nt <= 3 && ! Project::trackTypeAllowed (t, nt));
            if (nt < 0 || nt > 3 || nt == track (t).type.load()) return;
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            track (t).type.store (nt);
            if (nt == Choices::TrackDrum && ! track (t).insts[0].hasSound())
                project.loadDefaultKit (t);
            bindKnobs();
            refreshBrowser();
        };
        gen.items.push_back (type);
        gen.items.push_back (pickerItem ("Sound Src", 0, 1,
            [this, t] { return track (t).mix.get (TrackP::SoundSrc); },
            [this, t] (int v)
            {
                auto& trk = track (t);
                if (v == trk.mix.get (TrackP::SoundSrc)) return;
                if (v == Choices::SrcClip)
                {
                    // chaque clip part du son actuel ; ensuite chaque clip garde le sien
                    project.initClipSounds (t);
                    soundClipShown[(size_t) t] = trk.currentClip.load();
                    popup ("SOUND SRC : CLIP", "chaque clip a maintenant son propre son", 1600);
                }
                trk.mix.set (trackDefs, TrackP::SoundSrc, v);
            },
            [] (int v) { return juce::String (v == Choices::SrcClip ? "CLIP" : "TRACK"); }));
        m->tabs.push_back (std::move (gen));

        m->tabs.push_back (pageFromDefs ("MIX", tr.mix, trackDefs));
        m->tabs.push_back (pageFromDefs ("COMP", tr.mix, trackDefs));

        openMenu (std::move (m), [this] { openTrackSetting (selTrack()); });
    }

    void MCR7Editor::openClipEdit()
    {
        const int t = selTrack();
        auto& tr = track (t);
        const int c = tr.queuedClip.load() >= 0 ? tr.queuedClip.load() : tr.currentClip.load();
        auto& clip = tr.clips[(size_t) c];

        auto m = std::make_unique<Menu>();
        m->title = "CLIP EDIT  TRACK " + juce::String (t + 1) + "  CLIP " + two (c + 1);
        m->tabs.push_back (pageFromDefs ("CLIP", clip.settings, clipDefs, "MEASURE"));
        m->tabs[0].items[0].coarseStep = 16;

        MenuTab tools;
        tools.name = "TOOLS";
        tools.items.push_back (actionItem ("DOUBLER LA LONGUEUR", [this, t, c]
        {
            auto& cl = track (t).clips[(size_t) c];
            const int L = cl.settings.get (ClipP::StepLen);
            if (L * 2 > kMaxSteps) { popup ("CLIP", "128 PAS MAXIMUM"); return; }
            for (int s = 0; s < L; ++s)
            {
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    cl.tone[(size_t) (s + L)].note[(size_t) n].store (cl.tone[(size_t) s].note[(size_t) n].load());
                    cl.tone[(size_t) (s + L)].vel [(size_t) n].store (cl.tone[(size_t) s].vel [(size_t) n].load());
                    cl.tone[(size_t) (s + L)].len [(size_t) n].store (cl.tone[(size_t) s].len [(size_t) n].load());
                }
                cl.tone[(size_t) (s + L)].sta.store (cl.tone[(size_t) s].sta.load());
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& a = cl.drum[(size_t) s][(size_t) i];
                    auto& b = cl.drum[(size_t) (s + L)][(size_t) i];
                    b.vel.store (a.vel.load()); b.mte.store (a.mte.load()); b.sub.store (a.sub.load()); b.sta.store (a.sta.load());
                }
            }
            cl.settings.set (clipDefs, ClipP::StepLen, L * 2);
            popup ("STEP LENGTH", juce::String (L * 2));
        }));
        tools.items.push_back (actionItem ("EFFACER LE CLIP", [this, t, c]
        {
            track (t).clips[(size_t) c].clear();
            popup ("CLEAR", "CLIP " + two (c + 1));
        }));
        m->tabs.push_back (std::move (tools));

        openMenu (std::move (m), [this] { openClipEdit(); });
    }

    MenuTab MCR7Editor::mfxTab (std::function<MfxSlot&()> slot, bool global)
    {
        MenuTab tab;
        tab.name = "MFX";

        if (global)
            tab.items.push_back (pickerItem ("MULTI FX", 0, 1,
                                             [this] { return project.globalMfxOn.load() ? 1 : 0; },
                                             [this] (int v) { project.globalMfxOn.store (v == 1); },
                                             [] (int v) { return juce::String (v == 1 ? "ON" : "OFF"); }));

        tab.items.push_back (pickerItem ("MFX Type", 0, Mfx::NumTypes - 1,
                                         [slot] { return slot().type.load(); },
                                         [this, slot] (int v)
                                         {
                                             if (v == slot().type.load()) return;
                                             Mfx::setType (slot(), v);
                                             pendingReopen = true;   // les reglages changent avec le type
                                         },
                                         [] (int v) { return juce::String (Mfx::info (v).name); }));

        const auto& ti = Mfx::info (slot().type.load());
        for (int i = 0; i < ti.numParams; ++i)
        {
            juce::String label = ti.params[i].name;
            if (i == ti.prm) label << " [PRM]";
            if (i == ti.depth) label << " [DPT]";
            tab.items.push_back (dynItem (ti.params[i],
                                          [slot, i] { return slot().get (i); },
                                          [slot, i] (int v) { Mfx::setParam (slot(), i, v); },
                                          label));
        }
        return tab;
    }

    void MCR7Editor::openFxEdit()
    {
        auto m = std::make_unique<Menu>();
        m->title = "FX EDIT";
        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return project.globalMfx; }, true));
        m->tabs.push_back (pageFromDefs ("REVERB", project.global, globalDefs));
        m->tabs.push_back (pageFromDefs ("DELAY", project.global, globalDefs));
        openMenu (std::move (m), [this] { openFxEdit(); });
    }

    void MCR7Editor::openMotionMenu()
    {
        const int t = selTrack();
        auto& tr = track (t);
        const int c = tr.currentClip.load();
        auto m = std::make_unique<Menu>();
        m->title = "MOTION  TRACK " + juce::String (t + 1) + "  CLIP " + two (c + 1);

        MenuTab main;
        main.name = "MOTION";
        main.items.push_back (paramItem (tr.clips[(size_t) c].settings, clipDefs, ClipP::Motion, "Motion (lecture)"));
        main.items.push_back (infoItem ("Lignes", [this, t, c]
        {
            int n = 0;
            for (auto& l : track (t).clips[(size_t) c].motion) if (l.kind.load() != Motion::None) ++n;
            return juce::String (n) + " / " + juce::String (kMotionLanes);
        }));
        main.items.push_back (infoItem ("Enregistrer", [] { return juce::String ("REC + PLAY + C1-C4"); }));
        main.items.push_back (actionItem ("CLEAR (effacer MOTION du clip)", [this, t, c]
        {
            for (auto& l : track (t).clips[(size_t) c].motion) l.clear();
            popup ("MOTION", "EFFACE");
        }));
        m->tabs.push_back (std::move (main));

        // MOTION DESIGNER : dessine une courbe sur un des boutons C1-C4
        static const char* forms[] = { "SIN", "TRI", "SAW-UP", "SAW-DW", "SQR", "RND", "COS" };
        MenuTab dsg;
        dsg.name = "DESIGNER";
        MenuItem dest;
        dest.label = "Dest Knob";
        dest.value = [this]
        {
            const auto& b = knobBindings[(size_t) dsgDest];
            return "C" + juce::String (dsgDest + 1) + " " + (b.valid() ? b.name : juce::String ("-"));
        };
        dest.change = [this] (int d) { dsgDest = juce::jlimit (0, 3, dsgDest + d); };
        dsg.items.push_back (dest);
        MenuItem form;
        form.label = "Form Type";
        form.value = [this] { return juce::String (forms[dsgForm]); };
        form.change = [this] (int d) { dsgForm = juce::jlimit (0, 6, dsgForm + d); };
        dsg.items.push_back (form);
        MenuItem len;
        len.label = "Step Length";
        len.value = [this] { return juce::String (dsgLen); };
        len.change = [this] (int d) { dsgLen = juce::jlimit (1, kMaxSteps, dsgLen + d); };
        len.coarseStep = 4;
        dsg.items.push_back (len);
        MenuItem mn;
        mn.label = "Min Value (%)";
        mn.value = [this] { return juce::String (dsgMin * 100 / 127) + "%"; };
        mn.change = [this] (int d) { dsgMin = juce::jlimit (0, 127, dsgMin + d); };
        mn.coarseStep = 8;
        dsg.items.push_back (mn);
        MenuItem mx;
        mx.label = "Max Value (%)";
        mx.value = [this] { return juce::String (dsgMax * 100 / 127) + "%"; };
        mx.change = [this] (int d) { dsgMax = juce::jlimit (0, 127, dsgMax + d); };
        mx.coarseStep = 8;
        dsg.items.push_back (mx);
        dsg.items.push_back (actionItem ("GENERATE (ecrire la courbe)", [this] { generateMotion(); }));
        m->tabs.push_back (std::move (dsg));

        openMenu (std::move (m), [this] { openMotionMenu(); });
    }

    void MCR7Editor::generateMotion()
    {
        const auto& b = knobBindings[(size_t) dsgDest];
        if (! b.valid() || b.motionKind == Motion::None)
        {
            popup ("MOTION", "BOUTON NON ENREGISTRABLE");
            return;
        }
        const int t = selTrack();
        auto& clip = currentClip (t);
        auto* lane = clip.findOrCreateLane (b.motionKind, b.motionParam, b.motionUsesInst ? selInst() : 0);
        if (lane == nullptr)
        {
            popup ("MOTION", "8 LIGNES MAXIMUM");
            return;
        }

        const int L = clip.settings.get (ClipP::StepLen);
        juce::Random rng;
        for (int s = 0; s < L; ++s)
        {
            const float ph = (float) (s % dsgLen) / (float) dsgLen;
            float w = 0.0f;   // 0..1
            switch (dsgForm)
            {
                case 0: w = 0.5f + 0.5f * std::sin (ph * juce::MathConstants<float>::twoPi); break;
                case 1: w = 1.0f - std::abs (2.0f * ph - 1.0f); break;
                case 2: w = ph; break;
                case 3: w = 1.0f - ph; break;
                case 4: w = ph < 0.5f ? 1.0f : 0.0f; break;
                case 5: w = rng.nextFloat(); break;
                default: w = 0.5f + 0.5f * std::cos (ph * juce::MathConstants<float>::twoPi); break;
            }
            const float lo = (float) b.min + (float) (b.max - b.min) * (float) dsgMin / 127.0f;
            const float hi = (float) b.min + (float) (b.max - b.min) * (float) dsgMax / 127.0f;
            lane->v[(size_t) s].store ((int16_t) std::lround (lo + (hi - lo) * w));
        }
        clip.settings.set (clipDefs, ClipP::Motion, 1);
        popup ("MOTION DESIGNER", b.name + " : " + juce::String (L) + " PAS");
    }

    void MCR7Editor::openProjectMenu()
    {
        auto m = std::make_unique<Menu>();
        m->title = "PROJECT";
        MenuTab main;
        main.name = "PROJECT";
        main.items.push_back (actionItem ("LOAD...", [this] { loadProject(); }));
        main.items.push_back (actionItem ("WRITE (enregistrer)...", [this] { saveProjectAs(); }));
        main.items.push_back (actionItem ("NAME...", [this] { renameProject(); }));
        main.items.push_back (actionItem ("NEW (projet vide)", [this]
        {
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            project.reset();
            ++proc.projectGeneration;
            popup ("PROJECT", "NOUVEAU");
        }));
        main.items.push_back (paramItem (project.global, globalDefs, GlobalP::ProjLevel));
        m->tabs.push_back (std::move (main));
        m->tabs.push_back (pageFromDefs ("M.EQ", project.global, globalDefs));
        m->tabs.push_back (pageFromDefs ("M.COMP", project.global, globalDefs));

        MenuTab info;
        info.name = "INFO";
        info.items.push_back (infoItem ("RMC7", [] { return juce::String ("v") + versionString(); }));
        info.items.push_back (infoItem ("Editeur", [] { return juce::String ("ANKS Labs"); }));
        info.items.push_back (infoItem ("Pistes", [] { return juce::String (kNumTracks); }));
        m->tabs.push_back (std::move (info));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openTempo()
    {
        auto m = std::make_unique<Menu>();
        m->title = "TEMPO";
        MenuTab tab;
        tab.name = "TEMPO";
        auto bpm = paramItem (project.global, globalDefs, GlobalP::Bpm);
        bpm.coarseStep = 5;
        tab.items.push_back (bpm);
        tab.items.push_back (infoItem ("Source", [this]
        {
            return juce::String (proc.hasHostTransport() ? "tempo de l'hote" : "tempo du projet");
        }));
        tab.items.push_back (actionItem ("TAP (ou bouton TAP sous EXIT)", [this] { tapTempo(); }));
        m->tabs.push_back (std::move (tab));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openNoteSetting()
    {
        const int t = selTrack();
        auto& tr = track (t);
        auto m = std::make_unique<Menu>();
        m->title = "NOTE MODE SETTING  TRACK " + juce::String (t + 1);
        m->tabs.push_back (pageFromDefs ("NOTE", project.global, globalDefs));
        if (! isDrum (t))
        {
            m->tabs.push_back (pageFromDefs ("CHORD", tr.mix, trackDefs));
            m->tabs.push_back (pageFromDefs ("ARP", tr.mix, trackDefs));
        }
        openMenu (std::move (m), [this] { openNoteSetting(); });
    }

    void MCR7Editor::openStepRange()
    {
        const int t = selTrack();
        auto& tr = track (t);
        const int c = tr.queuedClip.load() >= 0 ? tr.queuedClip.load() : tr.currentClip.load();
        auto& clip = tr.clips[(size_t) c];
        auto m = std::make_unique<Menu>();
        m->title = "FIRST/LAST STEP  TRACK " + juce::String (t + 1) + "  CLIP " + two (c + 1);
        MenuTab tab;
        tab.name = "STEP";
        tab.items.push_back (paramItem (clip.settings, clipDefs, ClipP::FirstStep, "First Step"));
        tab.items.push_back (paramItem (clip.settings, clipDefs, ClipP::StepLen, "Last Step"));
        tab.items.push_back (actionItem ("TOUT LE CLIP (First = 1)", [this, t, c]
        {
            track (t).clips[(size_t) c].settings.set (clipDefs, ClipP::FirstStep, 1);
            popup ("FIRST STEP", "1");
        }));
        m->tabs.push_back (std::move (tab));
        openMenu (std::move (m), [this] { openStepRange(); });
    }

    void MCR7Editor::scatterPad (int pad)
    {
        if (pad == 15)
        {
            project.scatterOn.store (false);
            popup ("SCATTER", "OFF", 600);
        }
        else if (pad < kNumScatterTypes)
        {
            const bool same = project.global.get (GlobalP::ScatterType) == pad;
            if (same && project.scatterOn.load())
                project.scatterOn.store (false);
            else
            {
                project.global.set (globalDefs, GlobalP::ScatterType, pad);
                project.scatterOn.store (true);
            }
            popup ("SCATTER " + juce::String (pad + 1), juce::String (scatterTypeNames[pad])
                   + (project.scatterOn.load() ? "  ON" : "  OFF"), 700);
        }
        refreshButtons();
    }

    void MCR7Editor::openScatterEdit()
    {
        auto m = std::make_unique<Menu>();
        m->title = "SCATTER EDIT";
        MenuTab tab = pageFromDefs ("SCATTER", project.global, globalDefs);
        tab.items.insert (tab.items.begin(), pickerItem ("SCATTER", 0, 1,
                              [this] { return project.scatterOn.load() ? 1 : 0; },
                              [this] (int v) { project.scatterOn.store (v == 1); refreshButtons(); },
                              [] (int v) { return juce::String (v == 1 ? "ON" : "OFF"); }));
        m->tabs.push_back (std::move (tab));

        MenuTab sw;
        sw.name = "TRACK SW";
        for (int t = 0; t < kNumTracks; ++t)
            sw.items.push_back (paramItem (project.tracks[(size_t) t].mix, trackDefs, TrackP::ScatterSw,
                                           "Track " + juce::String (t + 1)));
        m->tabs.push_back (std::move (sw));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openRecSetting()
    {
        auto m = std::make_unique<Menu>();
        m->title = "RECORDING SETTING";
        m->tabs.push_back (pageFromDefs ("REC", project.global, globalDefs));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openCopyMenu()
    {
        auto m = std::make_unique<Menu>();
        m->title = "COPY";
        MenuTab tab;
        tab.name = "COPY";
        tab.items.push_back (actionItem ("CLIP ALL (vers un pad)", [this]
        {
            copyPending = true;
            copyTrack = selTrack();
            copyClip = track (copyTrack).currentClip.load();
            closeMenu();
            setPadMode (PadMode::Clip);
            popup ("COPY", "Choisis le pad de destination", 1500);
        }));
        m->tabs.push_back (std::move (tab));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openUtility()
    {
        auto m = std::make_unique<Menu>();
        m->title = "UTILITY";
        MenuTab tab;
        tab.name = "SYSTEM";
        tab.items.push_back (actionItem ("ALL NOTES OFF (panique)", [this]
        {
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            popup ("SYSTEM", "ALL NOTES OFF");
        }));
        tab.items.push_back (infoItem ("MIDI", [] { return juce::String ("vers la piste choisie"); }));
        tab.items.push_back (infoItem ("MIDI DRUM", [] { return juce::String ("C1 (36) = pad 1"); }));
        tab.items.push_back (infoItem ("Version", [] { return juce::String ("v") + versionString(); }));
        m->tabs.push_back (std::move (tab));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::syncClipSoundNames()
    {
        // les noms (texte) ne passent pas par le thread audio : on les echange ici quand le clip change
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& tr = track (t);
            const int c = tr.currentClip.load();
            int& shown = soundClipShown[(size_t) t];
            if (tr.mix.get (TrackP::SoundSrc) != Choices::SrcClip || shown < 0) { shown = c; continue; }
            if (shown == c) continue;
            auto& o = *tr.clips[(size_t) shown].sound;
            o.tone.name = tr.tone.name;
            o.kitName = tr.kitName;
            tr.tone.name = tr.clips[(size_t) c].sound->tone.name;
            tr.kitName = tr.clips[(size_t) c].sound->kitName;
            shown = c;
        }
    }

    // ===================================================================== LOOPER
    void MCR7Editor::openLooperEdit()
    {
        const int t = selTrack();
        auto& tr = track (t);
        const int c = tr.currentClip.load();
        auto& clip = tr.clips[(size_t) c];
        auto m = std::make_unique<Menu>();
        m->title = "LOOPER EDIT  TRACK " + juce::String (t + 1) + "  CLIP " + two (c + 1);

        MenuTab loop;
        loop.name = "LOOP";
        loop.items.push_back (paramItem (clip.settings, clipDefs, ClipP::LoopBars, "Loop Bars"));
        loop.items.push_back (paramItem (clip.settings, clipDefs, ClipP::LoopPlay, "Play Mode"));
        loop.items.push_back (paramItem (clip.settings, clipDefs, ClipP::LoopPitch, "Pitch"));
        loop.items.push_back (paramItem (tr.mix, trackDefs, TrackP::LoopSrc, "Rec Source"));
        loop.items.push_back (paramItem (tr.mix, trackDefs, TrackP::LoopRecMode, "Rec Mode"));
        loop.items.push_back (infoItem ("Boucle", [this, t, c]
        {
            auto* lp = track (t).clips[(size_t) c].loop.load();
            return lp != nullptr ? lp->name : juce::String ("(vide)");
        }));
        loop.items.push_back (actionItem ("ENREGISTRER (REC)", [this, t, c]
        {
            UiEvent e; e.kind = UiEvent::LoopRec; e.track = (int8_t) t; e.a = (int16_t) c;
            engine.push (e);
            popup ("LOOPER REC", engine.playing.load() ? "mesure suivante" : "lance PLAY", 1200);
        }));
        loop.items.push_back (actionItem ("CHARGER UN WAV", [this] { chooseLoopFile(); }));
        loop.items.push_back (actionItem ("EFFACER LA BOUCLE", [this, t, c]
        {
            track (t).clips[(size_t) c].loop.store (nullptr);
            popup ("LOOPER", "CLIP " + two (c + 1) + " EFFACE");
        }));
        loop.items.push_back (actionItem ("DOSSIER DES BOUCLES", [this] { userFolder ("Loops").revealToUser(); }));
        m->tabs.push_back (std::move (loop));

        // SLICE : la boucle coupee en 16 tranches sur les pads d'une piste batterie, avec le motif qui la rejoue
        MenuTab slice;
        slice.name = "SLICE";
        for (int dst = 0; dst < kNumTracks; ++dst)
            if (dst != t && Project::trackTypeAllowed (dst, Choices::TrackDrum))
                slice.items.push_back (actionItem ("DECOUPER > PISTE " + juce::String (dst + 1) + " (DRUM)",
                                                   [this, t, dst] { sliceLoop (t, dst); }));
        m->tabs.push_back (std::move (slice));

        m->tabs.push_back (pageFromDefs ("MIX", tr.mix, trackDefs));
        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return track (selTrack()).tone.mfx; }, false));
        openMenu (std::move (m), [this] { if (isLooper (selTrack())) openLooperEdit(); else closeMenu(); });
    }

    void MCR7Editor::openSamplerEdit()
    {
        const int t = selTrack();
        auto& tr = track (t);
        auto m = std::make_unique<Menu>();
        m->title = "SAMPLER EDIT  TRACK " + juce::String (t + 1);

        MenuTab smp = pageFromDefs ("SAMPLE", tr.smp, samplerDefs, "SAMPLE");
        smp.items.insert (smp.items.begin(), infoItem ("Sample", [this, t] { return track (t).smpName; }));
        smp.items.push_back (actionItem ("CHARGER UN SAMPLE", [this] { chooseSamplerFile(); }));
        smp.items.push_back (actionItem ("DOSSIER DES SAMPLES", [this] { userFolder ("Samples").revealToUser(); }));
        m->tabs.push_back (std::move (smp));
        m->tabs.push_back (pageFromDefs ("SOUND", tr.smp, samplerDefs, "SOUND"));
        m->tabs.push_back (pageFromDefs ("ENV", tr.smp, samplerDefs, "ENV"));
        m->tabs.push_back (pageFromDefs ("FILTER", tr.smp, samplerDefs, "FILTER"));
        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return track (selTrack()).tone.mfx; }, false));
        openMenu (std::move (m), [this] { openSoundEdit(); });
    }

    void MCR7Editor::chooseSamplerFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Sample pour la piste " + juce::String (t + 1), userFolder ("Samples"),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadSamplerSample (t, f, err)) { popup ("SAMPLER", track (t).smpName.substring (0, 14), 1300); refreshBrowser(); repaintScreens(); }
            else popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::chooseLoopFile()
    {
        const int t = selTrack();
        const int c = track (t).currentClip.load();
        chooser = std::make_unique<juce::FileChooser> ("Boucle pour le clip " + juce::String (c + 1), userFolder ("Loops"),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, c] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadLoop (t, c, f, err))
                popup ("LOOP CLIP " + two (c + 1), f.getFileNameWithoutExtension().toUpperCase().substring (0, 12)
                       + "  " + juce::String (track (t).clips[(size_t) c].settings.get (ClipP::LoopBars)) + " BAR", 1500);
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::sliceLoop (int t, int dst)
    {
        const int c = track (t).currentClip.load();
        const auto& clip = track (t).clips[(size_t) c];
        const auto* src = clip.loop.load();
        if (src == nullptr) { popup ("SLICE", "pas de boucle dans ce clip", 1200); return; }

        const int N = src->buffer.getNumSamples();
        const int chans = src->buffer.getNumChannels();
        const int bars = juce::jmax (1, clip.settings.get (ClipP::LoopBars));

        UiEvent panic; panic.kind = UiEvent::Panic; engine.push (panic);
        auto& d = track (dst);
        d.type.store (Choices::TrackDrum);
        d.kitName = "SLICES";

        auto folder = userFolder ("Loops").getChildFile ("Slices");
        folder.createDirectory();
        const auto base = juce::File::createLegalFileName (src->name).replaceCharacter (' ', '_')
                        + "_" + juce::Time::getCurrentTime().formatted ("%H%M%S");

        for (int i = 0; i < kDrumInsts; ++i)
        {
            const int a = (int) ((juce::int64) N * i / kDrumInsts);
            const int b = (int) ((juce::int64) N * (i + 1) / kDrumInsts);
            auto s = std::make_unique<SampleData>();
            s->buffer.setSize (chans, juce::jmax (1, b - a));
            for (int ch = 0; ch < chans; ++ch)
                s->buffer.copyFrom (ch, 0, src->buffer, ch, a, b - a);
            const int fin = juce::jmin (32, s->buffer.getNumSamples() / 4);
            const int fout = juce::jmin (128, s->buffer.getNumSamples() / 4);
            s->buffer.applyGainRamp (0, fin, 0.0f, 1.0f);
            s->buffer.applyGainRamp (s->buffer.getNumSamples() - fout, fout, 1.0f, 0.0f);
            s->sampleRate = src->sampleRate;
            s->name = "SLICE " + juce::String (i + 1).paddedLeft ('0', 2);
            auto f = folder.getChildFile (base + "_" + juce::String (i + 1).paddedLeft ('0', 2) + ".wav");
            if (writeWav (f, s->buffer, s->sampleRate)) s->path = f.getFullPathName();

            auto& in = d.insts[(size_t) i];
            in.reset();
            in.p.set (drumDefs, DrumP::MuteGrp, 1);   // chaque tranche coupe la precedente
            in.layers[0].sample.store (project.adoptLoop (std::move (s)));
        }

        // motif : la tranche i tombe a sa place d'origine
        auto& dc = d.clips[(size_t) d.currentClip.load()];
        dc.clear();
        const bool longLoop = bars > 8;
        dc.settings.set (clipDefs, ClipP::Scale, longLoop ? Choices::S8 : Choices::S16);
        const int stepsPerSlice = longLoop ? bars / 2 : bars;
        dc.settings.set (clipDefs, ClipP::StepLen, juce::jmin (kMaxSteps, kDrumInsts * stepsPerSlice));
        for (int i = 0; i < kDrumInsts; ++i)
        {
            const int step = i * stepsPerSlice;
            if (step < kMaxSteps) dc.drum[(size_t) step][(size_t) i].vel.store (100);
        }
        d.running.store (true);
        bindKnobs();
        popup ("SLICE > PISTE " + juce::String (dst + 1), "16 TRANCHES + MOTIF", 1600);
    }

    void MCR7Editor::exportLoop (int t, int c)
    {
        juce::ignoreUnused (t, c);
        userFolder ("Loops").revealToUser();
    }

    void MCR7Editor::finishLoopRecording()
    {
        const int t = engine.loopTrack.load();
        const int c = engine.loopClip.load();
        const int N = engine.loopLength();

        auto smp = std::make_unique<SampleData>();
        smp->buffer.setSize (2, juce::jmax (1, N));
        // l'enregistrement commence sur une mesure qui n'est pas forcement le debut de la boucle :
        // on le fait tourner pour que le sample 0 corresponde au debut du cycle
        const int offset = (int) std::lround (engine.loopStartPhase() * N) % juce::jmax (1, N);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* src = engine.loopChannel (ch);
            float* dst = smp->buffer.getWritePointer (ch);
            for (int k = 0; k < N; ++k) dst[(k + offset) % N] = src[k];
        }
        smp->sampleRate = engine.loopSampleRate();
        engine.loopState.store (MachineEngine::LoopIdle);   // le moteur peut reutiliser son tampon

        // chaque boucle est gardee en WAV (24 bits) dans Documents/RMC7/Loops
        const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
        const auto bars = track (t).clips[(size_t) c].settings.get (ClipP::LoopBars);
        const auto bpm = juce::String ((int) std::lround (engine.currentBpm.load()));
        auto base = juce::File::createLegalFileName (project.name).replaceCharacter (' ', '_');
        auto file = userFolder ("Loops").getChildFile (base + "_T" + juce::String (t + 1) + "_" + bpm + "BPM_"
                                                       + juce::String (bars) + "BAR_" + stamp + ".wav");
        const bool saved = writeWav (file, smp->buffer, smp->sampleRate);

        smp->name = "LOOP " + juce::Time::getCurrentTime().formatted ("%H%M%S");
        smp->path = saved ? file.getFullPathName() : juce::String();
        auto* sp = project.adoptLoop (std::move (smp));
        auto& tr = track (t);
        tr.clips[(size_t) c].loop.store (sp);
        if (! tr.running.load() || tr.currentClip.load() != c)
        {
            UiEvent e; e.kind = UiEvent::QueueClip; e.track = (int8_t) t; e.a = (int16_t) c;
            engine.push (e);
        }
        brBanksType = -1;   // la boucle apparait dans le navigateur
        popup ("LOOP ENREGISTREE", saved ? file.getFileName().substring (0, 28) : juce::String ("(non sauvee sur le disque)"), 1800);
    }

    // ===================================================================== SCENES
    void MCR7Editor::openSceneEdit()
    {
        auto m = std::make_unique<Menu>();
        m->title = "SCENE EDIT";
        m->tabs.push_back (pageFromDefs ("CHAIN", project.global, globalDefs));

        MenuTab sc;
        sc.name = "SCENES";
        for (int i = 0; i < kNumScenes; ++i)
        {
            ParamDef d { "", "Bars", "SCENES", 1, 64, 4, Fmt::Number };
            auto it = dynItem (d, [this, i] { return (int) project.scenes[(size_t) i].bars.load(); },
                                  [this, i] (int v) { project.scenes[(size_t) i].bars.store ((int8_t) v); },
                               "Scene " + juce::String (i + 1) + " Bars");
            auto inner = it.value;
            it.value = [this, i, inner]
            {
                return project.scenes[(size_t) i].used.load() ? inner() : juce::String ("(vide)");
            };
            sc.items.push_back (it);
        }
        m->tabs.push_back (std::move (sc));

        MenuTab act;
        act.name = "STORE";
        act.items.push_back (actionItem ("MEMORISER DANS LA SCENE ACTUELLE", [this]
        {
            const int cs = juce::jmax (0, project.currentScene.load());
            project.storeScene (cs);
            popup ("SCENE " + juce::String (cs + 1), "MEMORISEE");
        }));
        act.items.push_back (actionItem ("EFFACER TOUTES LES SCENES", [this]
        {
            for (auto& s2 : project.scenes) s2.clear();
            project.currentScene.store (-1);
            popup ("SCENES", "EFFACEES");
        }));
        m->tabs.push_back (std::move (act));
        openMenu (std::move (m), nullptr);
    }

    // ===================================================================== fichiers
    juce::File MCR7Editor::userFolder (const juce::String& sub) const
    {
        auto dir = rmc7Dir().getChildFile (sub);
        dir.createDirectory();
        return dir;
    }

    void MCR7Editor::chooseSample (int t, int inst, int layer)
    {
        chooser = std::make_unique<juce::FileChooser> ("Sample pour l'instrument " + juce::String (inst + 1) + ", couche " + juce::String (layer + 1),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, inst, layer] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadDrumSample (t, inst, f, err, layer))
                popup ("INST " + two (inst + 1) + " WAVE " + juce::String (layer + 1),
                                   f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::choosePcm (int t, int partial)
    {
        chooser = std::make_unique<juce::FileChooser> ("Sample PCM pour le partial " + juce::String (partial + 1),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, partial] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadPcmSample (t, partial, f, err))
                popup ("PARTIAL " + juce::String (partial + 1) + " PCM", f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::saveToneFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le son",
                                                       userFolder ("Tones").getChildFile (juce::File::createLegalFileName (track (t).tone.name) + ".mcr7tone"),
                                                       "*.mcr7tone");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, t] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("mcr7tone");
            track (t).tone.name = f.getFileNameWithoutExtension().toUpperCase().substring (0, 16);
            popup ("SAVE TONE", project.saveTone (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
            brBanksType = -1;   // le son apparait dans MES SONS
        });
    }

    void MCR7Editor::loadToneFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Charger un son", userFolder ("Tones"), "*.mcr7tone");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            popup ("LOAD TONE", project.loadTone (t, f) ? track (t).tone.name : "FICHIER ILLISIBLE", 1300);
        });
    }

    void MCR7Editor::saveKitFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le kit",
                                                       userFolder ("Kits").getChildFile (juce::File::createLegalFileName (track (t).kitName) + ".mcr7kit"),
                                                       "*.mcr7kit");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, t] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("mcr7kit");
            track (t).kitName = f.getFileNameWithoutExtension().toUpperCase().substring (0, 16);
            popup ("SAVE KIT", project.saveKit (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
            brBanksType = -1;   // le kit apparait dans MES KITS
        });
    }

    void MCR7Editor::loadKitFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Charger un kit", userFolder ("Kits"), "*.mcr7kit");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            popup ("LOAD KIT", project.loadKit (t, f) ? track (t).kitName : "FICHIER ILLISIBLE", 1300);
        });
    }

    void MCR7Editor::saveProjectAs()
    {
        auto dir = rmc7Dir();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le projet RMC7",
                                                       dir.getChildFile (juce::File::createLegalFileName (project.name) + ".rmc7"),
                                                       "*.rmc7");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("rmc7");
            const bool ok = project.saveToFile (f);
            if (ok) lastProjectFile = f;
            popup ("SAUVER", ok ? "ENREGISTRE : " + f.getFileName() : juce::String ("ECHEC"), 1300);
        });
    }

    void MCR7Editor::loadProject()
    {
        auto dir = rmc7Dir();
        chooser = std::make_unique<juce::FileChooser> ("Ouvrir un projet RMC7", dir, "*.rmc7;*.mcr7");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) loadProjectFile (f);
        });
    }

    void MCR7Editor::loadProjectFile (const juce::File& f)
    {
        UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
        if (project.loadFromFile (f))
        {
            ++proc.projectGeneration;
            popup ("LOAD", project.name, 1300);
        }
        else
            popup ("LOAD", "FICHIER ILLISIBLE", 1500);
    }

    void MCR7Editor::renameProject()
    {
        auto* w = new juce::AlertWindow ("NAME", "Nom du projet", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", project.name);
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto n = w->getTextEditorContents ("name").trim().toUpperCase().substring (0, 16);
                if (n.isNotEmpty()) project.name = n;
            }
        }), true);
    }

    // ===================================================================== glisser-deposer
    bool MCR7Editor::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (auto& f : files)
        {
            const auto ext = juce::File (f).getFileExtension().toLowerCase();
            if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg"
                || ext == ".mcr7" || ext == ".mcr7tone" || ext == ".mcr7kit")
                return true;
        }
        return false;
    }

    void MCR7Editor::filesDropped (const juce::StringArray& files, int x, int y)
    {
        if (files.isEmpty()) return;
        const juce::File first (files[0]);

        if (first.hasFileExtension ("mcr7"))
        {
            loadProjectFile (first);
            return;
        }

        const int t = selTrack();

        if (first.hasFileExtension ("mcr7tone"))
        {
            popup ("LOAD TONE", project.loadTone (t, first) ? track (t).tone.name : "ECHEC", 1300);
            return;
        }
        if (first.hasFileExtension ("mcr7kit"))
        {
            popup ("LOAD KIT", project.loadKit (t, first) ? track (t).kitName : "ECHEC", 1300);
            return;
        }

        if (isLooper (t))
        {
            juce::String err;
            const int c = track (t).currentClip.load();
            if (project.loadLoop (t, c, first, err))
                popup ("LOOP CLIP " + two (c + 1), first.getFileNameWithoutExtension().toUpperCase().substring (0, 12)
                       + "  " + juce::String (track (t).clips[(size_t) c].settings.get (ClipP::LoopBars)) + " BAR", 1500);
            else
                popup ("ERREUR", err, 1500);
            return;
        }

        if (isSampler (t))
        {
            juce::String err;
            if (project.loadSamplerSample (t, first, err)) { popup ("SAMPLER", track (t).smpName.substring (0, 14), 1300); refreshBrowser(); repaintScreens(); }
            else popup ("ERREUR", err, 1500);
            return;
        }

        if (! isDrum (t))
        {
            // piste TONE : le sample devient l'oscillateur PCM du partial choisi
            juce::String err;
            if (project.loadPcmSample (t, selPartial, first, err))
                popup ("PARTIAL " + juce::String (selPartial + 1) + " PCM", first.getFileNameWithoutExtension().toUpperCase().substring (0, 12), 1300);
            else
                popup ("ERREUR", err, 1500);
            return;
        }

        // position dans la facade (en tenant compte de l'echelle)
        const auto p = content.getLocalPoint (this, juce::Point<int> (x, y));
        int target = selInst();
        for (int i = 0; i < kNumPads; ++i)
            if (pads[(size_t) i]->getBounds().contains (p)) target = i;

        // plusieurs fichiers : remplis les pads suivants
        int loaded = 0;
        for (int i = 0; i < files.size() && target + i < kDrumInsts; ++i)
        {
            juce::String err;
            if (project.loadDrumSample (t, target + i, juce::File (files[i]), err)) ++loaded;
        }
        engine.selectedInst[(size_t) t].store (target);
        bindKnobs();
        popup ("INST " + two (target + 1), juce::String (loaded) + " sample(s) charge(s)", 1300);
    }

    // ===================================================================== v0.14 : l'atelier
    void MCR7Editor::launchClip (int t, int c)
    {
        auto& tr = track (t);
        UiEvent e;
        e.track = (int8_t) t;
        if (c == tr.currentClip.load() && tr.running.load() && tr.queuedClip.load() == -1)
            e.kind = UiEvent::ToggleTrack;   // re-clic sur le clip en cours : arret de la piste
        else { e.kind = UiEvent::QueueClip; e.a = (int16_t) c; }
        engine.push (e);
    }

    void MCR7Editor::toggleMute (int t)
    {
        UiEvent e; e.kind = UiEvent::ToggleTrack; e.track = (int8_t) t;
        engine.push (e);
    }

    void MCR7Editor::toggleSolo (int t)
    {
        bool othersStopped = track (t).running.load();
        for (int o = 0; o < kNumTracks; ++o) if (o != t && track (o).running.load()) othersStopped = false;
        for (int o = 0; o < kNumTracks; ++o)
        {
            const bool want = othersStopped ? true : (o == t);   // deuxieme clic : tout le monde rejoue
            if (track (o).running.load() != want) toggleMute (o);
        }
    }

    // ---------------------------------------------------------------- annuler / refaire
    void MCR7Editor::pushUndo (int t)
    {
        Undo u;
        u.track = t;
        u.clip = track (t).currentClip.load();
        u.data = std::make_unique<Clip>();
        u.data->copyFrom (track (t).clips[(size_t) u.clip]);
        undoStack.push_back (std::move (u));
        if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }

    void MCR7Editor::undo()
    {
        if (undoStack.empty()) { popup ("ANNULER", "rien a annuler", 700); return; }
        auto u = std::move (undoStack.back());
        undoStack.pop_back();
        Undo r;
        r.track = u.track; r.clip = u.clip;
        r.data = std::make_unique<Clip>();
        r.data->copyFrom (track (u.track).clips[(size_t) u.clip]);
        redoStack.push_back (std::move (r));
        track (u.track).clips[(size_t) u.clip].copyFrom (*u.data);
        popup ("ANNULER", "PISTE " + juce::String (u.track + 1) + "  CLIP " + two (u.clip + 1), 600);
        bindStepKnobs();
    }

    void MCR7Editor::redo()
    {
        if (redoStack.empty()) { popup ("REFAIRE", "rien a refaire", 700); return; }
        auto r = std::move (redoStack.back());
        redoStack.pop_back();
        Undo u;
        u.track = r.track; u.clip = r.clip;
        u.data = std::make_unique<Clip>();
        u.data->copyFrom (track (r.track).clips[(size_t) r.clip]);
        undoStack.push_back (std::move (u));
        track (r.track).clips[(size_t) r.clip].copyFrom (*r.data);
        popup ("REFAIRE", "PISTE " + juce::String (r.track + 1) + "  CLIP " + two (r.clip + 1), 600);
        bindStepKnobs();
    }

    // ---------------------------------------------------------------- LOCKS
    MotionLane* MCR7Editor::findLock (Clip& c, int kind, int param, int inst, bool create)
    {
        for (auto& l : c.motion)
            if (l.lock.load() && l.kind.load() == kind && l.param.load() == param && (kind != Motion::DrumInst || l.inst.load() == inst))
                return &l;
        if (! create) return nullptr;
        for (auto& l : c.motion)
            if (l.kind.load() == Motion::None)
            {
                l.clear();
                l.param.store (param);
                l.inst.store (inst);
                l.lock.store (true);
                l.kind.store (kind);
                return &l;
            }
        return nullptr;
    }

    int MCR7Editor::lockValue (int kind, int param, int inst)
    {
        if (gridStep < 0) return Motion::kEmpty;
        if (auto* l = findLock (currentClip (selTrack()), kind, param, inst, false))
            return l->v[(size_t) gridStep].load();
        return Motion::kEmpty;
    }

    void MCR7Editor::setLock (int kind, int param, int inst, int value)
    {
        if (gridStep < 0) return;
        if (auto* l = findLock (currentClip (selTrack()), kind, param, inst, true))
            l->v[(size_t) gridStep].store ((int16_t) value);
        else
            popup ("LOCKS", "plus de place (16 reglages par clip)", 1200);
    }

    void MCR7Editor::clearLock (MotionLane& lane, int step)
    {
        if (! juce::isPositiveAndBelow (step, kMaxSteps)) return;
        lane.v[(size_t) step].store (Motion::kEmpty);
        bool any = false;
        for (auto& x : lane.v) if (x.load() != Motion::kEmpty) any = true;
        if (! any && lane.lock.load()) lane.clear();
    }

    bool MCR7Editor::stepHasLock (const Clip& c, int step, int inst) const
    {
        for (auto& l : c.motion)
        {
            if (! l.lock.load() || l.kind.load() == Motion::None) continue;
            if (inst >= 0 && l.kind.load() == Motion::DrumInst && l.inst.load() != inst) continue;
            if (l.v[(size_t) step].load() != Motion::kEmpty) return true;
        }
        return false;
    }

    // ---------------------------------------------------------------- potards du pas choisi
    void MCR7Editor::bindStepKnobs()
    {
        for (auto& b : stepBindings) b = {};
        const int t = selTrack();
        if (gridStep >= clipLength (t)) gridStep = -1;
        if (gridStep < 0 || isLooper (t)) { refreshStepPanel(); return; }
        const int s = gridStep;
        auto pct = [] (int v) { return juce::String (v) + " %"; };
        auto num = [] (int v) { return juce::String (v); };
        auto sign = [] (int v) { return (v > 0 ? "+" : "") + juce::String (v); };
        auto rol = [] (int v) { return v <= 1 ? juce::String ("non") : "x" + juce::String (v); };
        auto cnd = [] (int v) { return Trig::condName (v); };

        if (isDrum (t))
        {
            const int inst = selInst();
            auto* cell = &currentClip (t).drum[(size_t) s][(size_t) inst];
            if (cell->vel.load() == 0) { refreshStepPanel(); return; }
            auto lockKnob = [this, t, inst] (int param, const juce::String& name, std::function<juce::String (int)> f)
            {
                StepKnob k;
                k.name = name; k.min = drumDefs[param].min; k.max = drumDefs[param].max; k.fmt = f;
                k.get = [this, t, inst, param]
                {
                    const int lv = lockValue (Motion::DrumInst, param, inst);
                    return lv != Motion::kEmpty ? lv : track (t).insts[(size_t) inst].p.get (param);
                };
                k.set = [this, inst, param] (int v) { setLock (Motion::DrumInst, param, inst, v); };
                return k;
            };
            stepBindings[0] = lockKnob (DrumP::Coarse, "PITCH", sign);
            stepBindings[1] = { "VELOCITE", 1, 127, [cell] { return (int) cell->vel.load(); }, [cell] (int v) { cell->vel.store ((uint8_t) v); }, num };
            stepBindings[2] = lockKnob (DrumP::AenvD, "DECAY", num);
            stepBindings[3] = { "PROBABILITE", 0, 100, [cell] { return 100 - (int) cell->mte.load(); }, [cell] (int v) { cell->mte.store ((uint8_t) (100 - v)); }, pct };
            stepBindings[4] = { "CONDITION", 0, Trig::kNumConds - 1, [cell] { return (int) cell->cond.load(); }, [cell] (int v) { cell->cond.store ((uint8_t) v); }, cnd };
            stepBindings[5] = { "DECALAGE", -50, 50, [cell] { return (int) cell->sta.load(); }, [cell] (int v) { cell->sta.store ((int8_t) v); }, sign };
            stepBindings[6] = { "ROULEMENT", 1, 4, [cell] { return (int) cell->sub.load(); }, [cell] (int v) { cell->sub.store ((uint8_t) v); }, rol };
            stepBindings[7] = lockKnob (DrumP::Level, "GAIN", num);
        }
        else
        {
            auto* st = &currentClip (t).tone[(size_t) s];
            if (st->isEmpty()) { refreshStepPanel(); return; }
            stepBindings[0] = { "NOTE", 0, 127, [st] { return st->firstNote(); },
                                [st] (int v)
                                {
                                    const int d = v - st->firstNote();
                                    for (auto& n : st->note) { const int x = n.load(); if (x >= 0) n.store ((int8_t) juce::jlimit (0, 127, x + d)); }
                                },
                                [] (int v) { return juce::MidiMessage::getMidiNoteName (v, true, true, 4); } };
            stepBindings[1] = { "VELOCITE", 1, 127, [st] { int v = 0; for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) v = juce::jmax (v, (int) st->vel[(size_t) n].load()); return juce::jmax (1, v); },
                                [st] (int v) { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) st->vel[(size_t) n].store ((uint8_t) v); }, num };
            stepBindings[2] = { "DUREE", 1, 64, [st] { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) return (int) st->len[(size_t) n].load(); return 4; },
                                [st] (int v) { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) st->len[(size_t) n].store ((uint8_t) v); },
                                [] (int v) { return juce::String ((double) v / 4.0, v % 4 == 0 ? 0 : 2) + (v <= 4 ? " pas" : " pas"); } };
            stepBindings[3] = { "PROBABILITE", 0, 100, [st] { return (int) st->prob.load(); }, [st] (int v) { st->prob.store ((uint8_t) v); }, pct };
            stepBindings[4] = { "CONDITION", 0, Trig::kNumConds - 1, [st] { return (int) st->cond.load(); }, [st] (int v) { st->cond.store ((uint8_t) v); }, cnd };
            stepBindings[5] = { "DECALAGE", -50, 50, [st] { return (int) st->sta.load(); }, [st] (int v) { st->sta.store ((int8_t) v); }, sign };
            stepBindings[6] = { "ROULEMENT", 1, 4, [st] { return (int) st->sub.load(); }, [st] (int v) { st->sub.store ((uint8_t) v); }, rol };
            stepBindings[7] = { "GLISSE", 0, 1, [st] { return (int) st->slide.load(); }, [st] (int v) { st->slide.store ((uint8_t) v); },
                                [] (int v) { return v ? juce::String ("oui") : juce::String ("non"); } };
        }
        for (int i = 0; i < 8; ++i)
        {
            auto& k = stepKnobs[(size_t) i];
            const auto& b = stepBindings[(size_t) i];
            if (b.valid()) k.slider.setRange (b.min, b.max, 1);
        }
        refreshStepPanel();
    }

    void MCR7Editor::refreshStepPanel()
    {
        static const char* drumNames[8] = { "PITCH", "VELOCITE", "DECAY", "PROBABILITE", "CONDITION", "DECALAGE", "ROULEMENT", "GAIN" };
        static const char* toneNames[8] = { "NOTE", "VELOCITE", "DUREE", "PROBABILITE", "CONDITION", "DECALAGE", "ROULEMENT", "GLISSE" };
        const bool drum = isDrum (selTrack());
        // le pas a ete efface entre-temps : on relie les potards
        if (gridStep >= 0 && ! isLooper (selTrack()))
        {
            const bool empty = drum ? currentClip (selTrack()).drum[(size_t) gridStep][(size_t) selInst()].vel.load() == 0
                                    : currentClip (selTrack()).tone[(size_t) gridStep].isEmpty();
            if (empty == stepBindings[1].valid()) { bindStepKnobs(); return; }
        }
        for (int i = 0; i < 8; ++i)
        {
            auto& k = stepKnobs[(size_t) i];
            const auto& b = stepBindings[(size_t) i];
            k.slider.setEnabled (b.valid());
            juce::String cap = b.valid() ? b.name : juce::String (drum ? drumNames[i] : toneNames[i]);
            juce::String val = b.valid() ? b.fmt (b.get()) : juce::String ("-");
            if (b.valid() && ! k.slider.isMouseButtonDown() && (int) k.slider.getValue() != b.get())
                k.slider.setValue (b.get(), juce::dontSendNotification);
            if (! b.valid() && k.slider.getValue() != k.slider.getMinimum())
                k.slider.setValue (k.slider.getMinimum(), juce::dontSendNotification);
            if (k.caption != cap || k.valueText != val) { k.caption = cap; k.valueText = val; k.repaint(); }
        }
    }

    void MCR7Editor::refreshHelp()
    {
        // ligne d'aide : ce que fait l'element sous la souris
        juce::String txt;
        if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
        {
            for (auto* p = c; p != nullptr && p != this; p = p->getParentComponent())
            {
                if (auto* tc = dynamic_cast<juce::TooltipClient*> (p)) txt = tc->getTooltip();
                if (txt.isEmpty()) txt = p->getHelpText();
                if (txt.isNotEmpty()) break;
            }
        }
        if (txt.isEmpty())
        {
            if (view == View::Files) txt = "FICHIERS : fleches haut/bas = son suivant (on l'ecoute), gauche/droite = banque, ENTER ou GARDER = garder le son.";
            else if (view == View::Menu) txt = "Clic sur un reglage puis < > pour le changer ; C1-C4 reglent les 4 reglages encadres. Onglet SEQUENCE = revenir.";
            else txt = "Espace = lecture   Ctrl+Z = annuler   Ctrl+C / Ctrl+V = copier / coller   Suppr = effacer   fleches = changer de pas";
        }
        if (helpLine.getText() != txt) helpLine.setText (txt, juce::dontSendNotification);
    }

    // ---------------------------------------------------------------- EDITION
    void MCR7Editor::editAction (int action)
    {
        const int t = selTrack();
        auto& clip = currentClip (t);
        const bool drum = isDrum (t);
        const int L = juce::jmax (1, clipLength (t));
        const int inst = selInst();
        static const char* names[8] = { "COPIER", "COLLER", "EFFACER", "VIDER LE CLIP", "DECALER", "DECALER", "INVERSER", "DOUBLER" };

        if (isLooper (t) && editScope != 3 && action != 0 && action != 1) { popup (names[action], "piste LOOPER : rien a faire", 900); return; }

        // ---- VIDER LE CLIP et DOUBLER ne dependent pas de la portee
        if (action == 3)
        {
            pushUndo (t);
            for (auto& s : clip.tone) s.clear();
            for (auto& row : clip.drum) for (auto& c : row) c.clear();
            for (auto& l : clip.motion) l.clear();
            popup ("VIDER", "CLIP " + two (track (t).currentClip.load() + 1), 800);
            bindStepKnobs();
            return;
        }
        if (action == 7)
        {
            if (L * 2 > kMaxSteps) { popup ("DOUBLER", "deja 128 pas au maximum", 900); return; }
            pushUndo (t);
            for (int s = 0; s < L; ++s)
            {
                auto& a = clip.tone[(size_t) s]; auto& b = clip.tone[(size_t) (s + L)];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    b.note[(size_t) n].store (a.note[(size_t) n].load()); b.vel[(size_t) n].store (a.vel[(size_t) n].load());
                    b.len[(size_t) n].store (a.len[(size_t) n].load());
                }
                b.sta.store (a.sta.load()); b.prob.store (a.prob.load()); b.cond.store (a.cond.load()); b.sub.store (a.sub.load()); b.slide.store (a.slide.load());
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& x = clip.drum[(size_t) s][(size_t) i]; auto& y = clip.drum[(size_t) (s + L)][(size_t) i];
                    y.vel.store (x.vel.load()); y.mte.store (x.mte.load()); y.sub.store (x.sub.load()); y.sta.store (x.sta.load()); y.cond.store (x.cond.load());
                }
                for (auto& l : clip.motion) l.v[(size_t) (s + L)].store (l.v[(size_t) s].load());
            }
            clip.settings.set (clipDefs, ClipP::StepLen, L * 2);
            popup ("DOUBLER", juce::String (L * 2) + " PAS", 800);
            return;
        }

        // ---- les autres selon la portee
        auto copyCell = [] (DrumCell& d, const DrumCell& s)
        { d.vel.store (s.vel.load()); d.mte.store (s.mte.load()); d.sub.store (s.sub.load()); d.sta.store (s.sta.load()); d.cond.store (s.cond.load()); };
        auto copyTone = [] (ToneStep& d, const ToneStep& s)
        {
            for (int n = 0; n < kNotesPerStep; ++n)
            { d.note[(size_t) n].store (s.note[(size_t) n].load()); d.vel[(size_t) n].store (s.vel[(size_t) n].load()); d.len[(size_t) n].store (s.len[(size_t) n].load()); }
            d.sta.store (s.sta.load()); d.prob.store (s.prob.load()); d.cond.store (s.cond.load()); d.sub.store (s.sub.load()); d.slide.store (s.slide.load());
        };
        // permutation des pas 0..L-1 : decalage ou inversion (une ligne, ou tout le clip)
        auto permute = [&] (std::function<int (int)> src, bool wholeClip)
        {
            Clip tmp;
            tmp.copyFrom (clip);
            for (int s = 0; s < L; ++s)
            {
                const int from = src (s);
                if (drum && ! wholeClip) { copyCell (clip.drum[(size_t) s][(size_t) inst], tmp.drum[(size_t) from][(size_t) inst]); continue; }
                copyTone (clip.tone[(size_t) s], tmp.tone[(size_t) from]);
                for (int i = 0; i < kDrumInsts; ++i) copyCell (clip.drum[(size_t) s][(size_t) i], tmp.drum[(size_t) from][(size_t) i]);
                for (size_t l = 0; l < clip.motion.size(); ++l) clip.motion[l].v[(size_t) s].store (tmp.motion[l].v[(size_t) from].load());
            }
        };

        const int scope = editScope;
        if (scope == 3)
        {
            // ---- SCENE
            const int sc = project.currentScene.load() >= 0 ? project.currentScene.load() : selScene;
            auto& scene = project.scenes[(size_t) juce::jlimit (0, kNumScenes - 1, sc)];
            if (action == 0)
            {
                for (int i = 0; i < kNumTracks; ++i) clipboard.scene[(size_t) i] = scene.clip[(size_t) i].load();
                clipboard.kind = 3;
                popup ("COPIER", "SCENE " + juce::String (sc + 1), 800);
            }
            else if (action == 1)
            {
                if (clipboard.kind != 3) { popup ("COLLER", "copie d'abord une scene", 900); return; }
                for (int i = 0; i < kNumTracks; ++i) scene.clip[(size_t) i].store (clipboard.scene[(size_t) i]);
                scene.used.store (true);
                popup ("COLLER", "SCENE " + juce::String (sc + 1), 800);
            }
            else if (action == 2) { scene.clear(); popup ("EFFACER", "SCENE " + juce::String (sc + 1), 800); }
            else popup (names[action], "pas pour une scene", 800);
            return;
        }

        if (scope == 0)
        {
            // ---- PAS
            if (gridStep < 0) { popup (names[action], "choisis d'abord un pas", 900); return; }
            const int s = gridStep;
            if (action == 0)
            {
                clipboard.kind = 0; clipboard.drum = drum;
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) i];
                    clipboard.col[(size_t) (i * 5)] = c.vel.load(); clipboard.col[(size_t) (i * 5 + 1)] = c.mte.load();
                    clipboard.col[(size_t) (i * 5 + 2)] = c.sub.load(); clipboard.col[(size_t) (i * 5 + 3)] = (uint8_t) c.sta.load();
                    clipboard.col[(size_t) (i * 5 + 4)] = c.cond.load();
                }
                auto& st = clip.tone[(size_t) s];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    clipboard.step[(size_t) (n * 3)] = st.note[(size_t) n].load(); clipboard.step[(size_t) (n * 3 + 1)] = st.vel[(size_t) n].load();
                    clipboard.step[(size_t) (n * 3 + 2)] = st.len[(size_t) n].load();
                }
                clipboard.step[12] = st.sta.load(); clipboard.step[13] = st.prob.load(); clipboard.step[14] = st.cond.load();
                clipboard.step[15] = st.sub.load(); clipboard.step[16] = st.slide.load();
                popup ("COPIER", "PAS " + juce::String (s + 1), 700);
                return;
            }
            pushUndo (t);
            if (action == 1)
            {
                if (clipboard.kind != 0) { popup ("COLLER", "copie d'abord un pas", 900); return; }
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) i];
                    c.vel.store (clipboard.col[(size_t) (i * 5)]); c.mte.store (clipboard.col[(size_t) (i * 5 + 1)]);
                    c.sub.store (juce::jmax<uint8_t> (1, clipboard.col[(size_t) (i * 5 + 2)])); c.sta.store ((int8_t) clipboard.col[(size_t) (i * 5 + 3)]);
                    c.cond.store (clipboard.col[(size_t) (i * 5 + 4)]);
                }
                auto& st = clip.tone[(size_t) s];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    st.note[(size_t) n].store ((int8_t) clipboard.step[(size_t) (n * 3)]); st.vel[(size_t) n].store ((uint8_t) clipboard.step[(size_t) (n * 3 + 1)]);
                    st.len[(size_t) n].store ((uint8_t) juce::jmax (1, clipboard.step[(size_t) (n * 3 + 2)]));
                }
                st.sta.store ((int8_t) clipboard.step[12]); st.prob.store ((uint8_t) clipboard.step[13]); st.cond.store ((uint8_t) clipboard.step[14]);
                st.sub.store ((uint8_t) juce::jmax (1, clipboard.step[15])); st.slide.store ((uint8_t) clipboard.step[16]);
                popup ("COLLER", "PAS " + juce::String (s + 1), 700);
            }
            else if (action == 2)
            {
                if (drum) for (auto& c : clip.drum[(size_t) s]) c.clear();
                else clip.tone[(size_t) s].clear();
                for (auto& l : clip.motion) if (l.lock.load()) clearLock (l, s);
                popup ("EFFACER", "PAS " + juce::String (s + 1), 600);
            }
            else if (action == 4 || action == 5)
            {
                // le pas change de place avec son voisin
                const int o = (s + (action == 4 ? -1 : 1) + L) % L;
                permute ([s, o] (int x) { return x == s ? o : x == o ? s : x; }, true);
                gridStep = o;
                popup ("DECALER", "PAS " + juce::String (s + 1) + " > " + juce::String (o + 1), 600);
            }
            else popup (names[action], "pas pour un seul pas", 800);
            bindStepKnobs();
            return;
        }

        // ---- LIGNE (instrument choisi ; tout le clip pour un synthe) ou PISTE (tout le clip)
        const bool whole = scope == 2 || ! drum;
        if (action == 0)
        {
            if (whole)
            {
                clipboard.kind = 2;
                clipboard.clip = std::make_unique<Clip>();
                clipboard.clip->copyFrom (clip);
                popup ("COPIER", "CLIP " + two (track (t).currentClip.load() + 1), 700);
            }
            else
            {
                clipboard.kind = 1;
                clipboard.row.assign ((size_t) kMaxSteps, {});
                for (int s = 0; s < kMaxSteps; ++s)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) inst];
                    clipboard.row[(size_t) s] = { c.vel.load(), c.mte.load(), c.sub.load(), c.sta.load(), c.cond.load() };
                }
                popup ("COPIER", "LIGNE PAD " + juce::String (inst + 1), 700);
            }
            return;
        }
        pushUndo (t);
        switch (action)
        {
            case 1:
                if (clipboard.kind == 2 && clipboard.clip != nullptr)
                {
                    // on garde le son du clip, on colle les pas
                    const int len = clipboard.clip->settings.get (ClipP::StepLen);
                    for (int s = 0; s < kMaxSteps; ++s)
                    {
                        copyTone (clip.tone[(size_t) s], clipboard.clip->tone[(size_t) s]);
                        for (int i = 0; i < kDrumInsts; ++i) copyCell (clip.drum[(size_t) s][(size_t) i], clipboard.clip->drum[(size_t) s][(size_t) i]);
                    }
                    for (size_t l = 0; l < clip.motion.size(); ++l)
                    {
                        auto& d = clip.motion[l]; const auto& sr = clipboard.clip->motion[l];
                        d.kind.store (sr.kind.load()); d.param.store (sr.param.load()); d.inst.store (sr.inst.load()); d.lock.store (sr.lock.load());
                        for (size_t k = 0; k < (size_t) kMaxSteps; ++k) d.v[k].store (sr.v[k].load());
                    }
                    clip.settings.set (clipDefs, ClipP::StepLen, len);
                    popup ("COLLER", "CLIP", 700);
                }
                else if (clipboard.kind == 1 && drum)
                {
                    for (int s = 0; s < kMaxSteps; ++s)
                    {
                        auto& c = clip.drum[(size_t) s][(size_t) inst];
                        const auto& r = clipboard.row[(size_t) s];
                        c.vel.store ((uint8_t) r[0]); c.mte.store ((uint8_t) r[1]); c.sub.store ((uint8_t) juce::jmax (1, r[2]));
                        c.sta.store ((int8_t) r[3]); c.cond.store ((uint8_t) r[4]);
                    }
                    popup ("COLLER", "LIGNE PAD " + juce::String (inst + 1), 700);
                }
                else popup ("COLLER", "rien a coller ici", 900);
                break;
            case 2:
                if (whole)
                {
                    for (auto& s : clip.tone) s.clear();
                    for (auto& row : clip.drum) for (auto& c : row) c.clear();
                    for (auto& l : clip.motion) if (l.lock.load()) l.clear();
                    popup ("EFFACER", "CLIP", 700);
                }
                else
                {
                    for (int s = 0; s < kMaxSteps; ++s) clip.drum[(size_t) s][(size_t) inst].clear();
                    popup ("EFFACER", "LIGNE PAD " + juce::String (inst + 1), 700);
                }
                break;
            case 4: permute ([L] (int x) { return (x + 1) % L; }, whole); popup ("DECALER", "< 1 PAS", 500); break;
            case 5: permute ([L] (int x) { return (x - 1 + L) % L; }, whole); popup ("DECALER", "1 PAS >", 500); break;
            case 6: permute ([L] (int x) { return L - 1 - x; }, whole); popup ("INVERSER", whole ? "CLIP" : "LIGNE", 600); break;
            default: break;
        }
        bindStepKnobs();
    }

    // ---------------------------------------------------------------- GENERER
    void MCR7Editor::showGenerateMenu()
    {
        juce::PopupMenu pm;
        const bool drum = isDrum (selTrack());
        pm.addSectionHeader (drum ? "GENERER sur la ligne choisie" : "GENERER sur le clip");
        juce::PopupMenu euc;
        for (int k : { 2, 3, 4, 5, 6, 7, 9, 11, 13 }) euc.addItem (100 + k, juce::String (k) + " coups repartis");
        pm.addSubMenu ("Rythme euclidien", euc);
        pm.addItem (2, "Hasard leger (25 %)");
        pm.addItem (3, "Hasard fort (50 %)");
        pm.addItem (4, "Accidents (bouger, retirer, ajouter quelques coups)");
        pm.addSeparator();
        pm.addItem (5, "Velocites au hasard");
        pm.addItem (6, "Probabilites au hasard");
        pm.addItem (7, "Roulements au hasard");
        pm.addItem (8, "Conditions au hasard (1:2, 3:4...)");
        pm.addItem (9, "Decalages au hasard (groove)");
        pm.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
        {
            if (r >= 100) generate (1, r - 100);
            else if (r > 0) generate (r, 0);
        });
    }

    void MCR7Editor::generate (int kind, int amount)
    {
        const int t = selTrack();
        if (isLooper (t)) return;
        auto& clip = currentClip (t);
        const bool drum = isDrum (t);
        const int L = juce::jmax (1, clipLength (t));
        const int inst = selInst();
        juce::Random rng;
        pushUndo (t);
        const int vel = project.global.get (GlobalP::PadVelo);

        // notes possibles pour un synthe : celles deja dans le clip, sinon une gamme sombre (phrygien) autour de la note choisie
        std::vector<int> pool;
        if (! drum)
        {
            for (int s = 0; s < L; ++s) for (auto& n : clip.tone[(size_t) s].note) if (n.load() >= 0) pool.push_back (n.load());
            if (pool.empty()) for (int d : { 0, 1, 3, 5, 7, 8, 10, 12 }) pool.push_back (juce::jlimit (0, 127, gridNote + d));
        }
        auto setHit = [&] (int s, bool on)
        {
            if (drum)
            {
                auto& c = clip.drum[(size_t) s][(size_t) inst];
                if (on) { if (c.vel.load() == 0) { c.clear(); c.vel.store ((uint8_t) vel); } }
                else c.clear();
            }
            else
            {
                auto& st = clip.tone[(size_t) s];
                if (on)
                {
                    if (st.isEmpty())
                    {
                        st.clear();
                        st.note[0].store ((int8_t) pool[(size_t) rng.nextInt ((int) pool.size())]);
                        st.vel[0].store ((uint8_t) vel);
                        st.len[0].store (4);
                    }
                }
                else st.clear();
            }
        };
        auto isHit = [&] (int s) { return drum ? clip.drum[(size_t) s][(size_t) inst].vel.load() > 0 : ! clip.tone[(size_t) s].isEmpty(); };

        switch (kind)
        {
            case 1:   // euclidien (Bjorklund simple) avec une rotation au hasard
            {
                const int k = juce::jlimit (1, L, amount);
                const int rot = rng.nextInt (L);
                for (int s = 0; s < L; ++s)
                {
                    const int i = (s + rot) % L;
                    setHit (s, (i * k) % L < k);
                }
                popup ("EUCLIDIEN", juce::String (k) + " / " + juce::String (L), 800);
                break;
            }
            case 2: case 3:
            {
                const int p = kind == 2 ? 25 : 50;
                for (int s = 0; s < L; ++s) setHit (s, rng.nextInt (100) < p);
                popup ("HASARD", juce::String (p) + " %", 700);
                break;
            }
            case 4:
            {
                for (int j = 0; j < juce::jmax (2, L / 6); ++j)
                {
                    const int s = rng.nextInt (L);
                    const int a = rng.nextInt (3);
                    if (a == 0) setHit (s, ! isHit (s));
                    else if (a == 1 && isHit (s))
                    {
                        const int o = (s + (rng.nextBool() ? 1 : -1) + L) % L;
                        if (! isHit (o)) { setHit (o, true); setHit (s, false); }
                    }
                    else setHit (s, true);
                }
                popup ("ACCIDENTS", "", 600);
                break;
            }
            default:
            {
                for (int s = 0; s < L; ++s)
                {
                    if (! isHit (s)) continue;
                    if (drum)
                    {
                        auto& c = clip.drum[(size_t) s][(size_t) inst];
                        if (kind == 5) c.vel.store ((uint8_t) juce::jlimit (20, 127, 60 + rng.nextInt (68)));
                        if (kind == 6) c.mte.store ((uint8_t) (rng.nextInt (3) == 0 ? 25 + rng.nextInt (50) : 0));
                        if (kind == 7) c.sub.store ((uint8_t) (rng.nextInt (5) == 0 ? 2 + rng.nextInt (3) : 1));
                        if (kind == 8) { static const int pick[] = { 0, 0, 0, 5, 6, 10, 12, 1, 3 }; c.cond.store ((uint8_t) pick[rng.nextInt (9)]); }
                        if (kind == 9) c.sta.store ((int8_t) (rng.nextInt (21) - 10));
                    }
                    else
                    {
                        auto& st = clip.tone[(size_t) s];
                        if (kind == 5) for (auto& v : st.vel) v.store ((uint8_t) juce::jlimit (20, 127, 60 + rng.nextInt (68)));
                        if (kind == 6) st.prob.store ((uint8_t) (rng.nextInt (3) == 0 ? 50 + rng.nextInt (40) : 100));
                        if (kind == 7) st.sub.store ((uint8_t) (rng.nextInt (5) == 0 ? 2 + rng.nextInt (3) : 1));
                        if (kind == 8) { static const int pick[] = { 0, 0, 0, 5, 6, 10, 12, 1, 3 }; st.cond.store ((uint8_t) pick[rng.nextInt (9)]); }
                        if (kind == 9) st.sta.store ((int8_t) (rng.nextInt (21) - 10));
                    }
                }
                popup ("GENERER", "fait (Ctrl+Z pour revenir)", 800);
                break;
            }
        }
        bindStepKnobs();
    }
}
