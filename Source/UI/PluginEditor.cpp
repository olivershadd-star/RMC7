#include "PluginEditor.h"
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

        mainScreen.navSel = 0;
        mainScreen.nav = { "SONS", "EDIT SON", "CLIP", "PISTE", "NOTE/ARP", "EFFETS", "SCATTER", "SCENES", "REC", "PROJET" };
        scanUserFiles();
        heldNotes.fill (-1);
        layoutPanel();
    }

    void MCR7Editor::layoutPanel()
    {
        const int sh = PanelButton::kShiftH + 2;
        detailScreen.setVisible (false);
        btnDetail.setVisible (false);
        valueDial.setVisible (false);

        const int py = 0;        // haut de la facade
        const int lo = py + 180; // la partie basse (faders, pads...) descend sous le grand ecran

        // ---- en haut a gauche : VOLUME, MULTI FX, FX PRM, FX DEPTH (taille d'origine)
        volumeKnob.setBounds (40, py + 44, 96, 112);
        btnMfx.setBounds (160, py + 72, 110, 34 + sh);
        fxPrm.setBounds (40, py + 196, 96, 112);
        fxDepth.setBounds (160, py + 196, 96, 112);

        // ---- le grand ecran
        mainScreen.setBounds (298, py + 34, 976, 330);

        // ---- a droite : VALUE devient + / - / ENTER
        // croix de navigation
        btnUp.setBounds    (1325, py + 62, 40, 32);
        btnLeft.setBounds  (1285, py + 96, 40, 32);
        btnRight.setBounds (1365, py + 96, 40, 32);
        btnDown.setBounds  (1325, py + 130, 40, 32);
        btnEnter.setBounds (1292, py + 168, 106, 28);
        btnExit.setBounds (1292, py + 214, 106, 38 + sh);
        btnTempo.setBounds (1292, py + 280, 106, 38 + sh);

        // ---- colonne de gauche
        btnShift.setBounds (36, lo + 196, 108, 40);
        btnProject.setBounds (156, lo + 196, 108, 40 + sh);
        btnTrackEdit.setBounds (128, lo + 270, 52, 18);
        // 6 pistes : 2 rangees de 3
        for (int t = 0; t < kNumTracks; ++t)
            trackSel[(size_t) t]->setBounds (46 + (t % 3) * 74, lo + 292 + (t / 3) * 48, 68, 42);
        btnMeasEdit.setBounds (128, lo + 408, 52, 18);
        btnMeasPrev.setBounds (46, lo + 430, 100, 40);
        btnMeasNext.setBounds (158, lo + 430, 100, 40);
        btnPlay.setBounds (46, lo + 506, 100, 52);
        btnRec.setBounds (158, lo + 506, 100, 52 + sh);

        // ---- faders
        // ---- faders : 6 colonnes de 80
        for (int t = 0; t < kNumTracks; ++t)
            faders[(size_t) t].setBounds (kFaderX + t * kFaderW + kFaderW / 2 - 28, lo + 220, 56, 152);

        // ---- CONTROL (boutons un peu plus petits pour laisser la place aux 6 pistes)
        PanelButton* banks[] = { &btnSound, &btnEnv, &btnFilter, &btnMod, &btnFx };
        for (int i = 0; i < 4; ++i)
            cKnobs[(size_t) i].setBounds (kCtrlX + 10 + i * 118, lo + 222, 84, 96);
        for (int i = 0; i < 5; ++i)
            banks[i]->setBounds (kCtrlX + i * 94, lo + 322, 86, i == 1 ? 34 : 34 + sh);

        // ---- colonne de droite (PAD)
        btnClip.setBounds (1292, lo + 336, 106, 34 + sh);
        btnSeq.setBounds (1292, lo + 390, 106, 34 + sh);
        btnNote.setBounds (1292, lo + 444, 106, 34 + sh);
        btnScatter.setBounds (1292, lo + 498, 106, 34 + sh);

        // ---- pads : 2 rangees de 8
        const int px = 300, step = 121, ps = 113;
        for (int i = 0; i < kNumPads; ++i)
            pads[(size_t) i]->setBounds (px + (i % 8) * step, lo + (i < 8 ? 390 : 492), ps, 96);
    }

    void MCR7Editor::paint (juce::Graphics& g)
    {
        g.fillAll (juce::Colour (0xff141516));

        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (content.getTransform());

        // ---- facade
        const float py = 0.0f;
        const float lo = 180.0f;
        auto face = juce::Rectangle<float> (8.0f, py + 4.0f, (float) kW - 16.0f, (float) kPanelH - 12.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (face.translated (0.0f, 4.0f), 14.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26282b), 0.0f, face.getY(),
                                                 juce::Colour (0xff1b1c1e), 0.0f, face.getBottom(), false));
        g.fillRoundedRectangle (face, 14.0f);

        const auto print = juce::Colour (0xffd9dadc);
        const auto printDim = juce::Colour (0xffa3a5a9);

        // marque
        g.setColour (print);
        g.setFont (panelFont (22.0f, true));
        g.drawText ("ANKS Labs", 40, (int) py + 8, 220, 28, juce::Justification::centredLeft);
        g.setFont (panelFont (12.0f, true));
        g.drawText ("GROOVEBOX", 1286, (int) py + 6, 120, 16, juce::Justification::centredLeft);
        g.setFont (panelFont (22.0f, true));
        g.drawText ("MCR7", 1286, (int) py + 20, 80, 26, juce::Justification::centredLeft);
        g.setFont (panelFont (10.0f, true));
        g.setColour (printDim);
        g.drawText ("v" + juce::String (versionString()), 1366, (int) py + 26, 50, 18, juce::Justification::centredLeft);
        g.setColour (print);
        g.setFont (panelFont (12.0f, true));
        g.drawText ("CURSOR", 1292, (int) py + 46, 106, 16, juce::Justification::centred);

        // titres de groupes
        auto groupTitle = [&] (const juce::String& text, int x, int y, int w)
        {
            g.setColour (print);
            g.setFont (panelFont (13.0f, true));
            g.drawText (text, x, y, w, 16, juce::Justification::centred);
            g.drawLine ((float) x, (float) y + 8.0f, (float) x + (float) w / 2.0f - 50.0f, (float) y + 8.0f, 1.2f);
            g.drawLine ((float) x + (float) w / 2.0f + 50.0f, (float) y + 8.0f, (float) (x + w), (float) y + 8.0f, 1.2f);
            g.drawLine ((float) x, (float) y + 8.0f, (float) x, (float) y + 16.0f, 1.2f);
            g.drawLine ((float) (x + w), (float) y + 8.0f, (float) (x + w), (float) y + 16.0f, 1.2f);
        };
        groupTitle ("TRACK SEL", 40, (int) lo + 252, 228);
        groupTitle ("MEASURE", 40, (int) lo + 390, 228);

        // LED de mesure (4)
        const int pages = numPages (selTrack());
        for (int i = 0; i < 4; ++i)
        {
            const bool on = (padMode == PadMode::Seq && i == page) || (padMode != PadMode::Seq && i < pages && engine.playing.load()
                            && (int) std::floor (engine.position.load() / 4.0) % juce::jmax (1, pages) == i);
            g.setColour (on ? juce::Colour (0xffff4136) : juce::Colour (0xff3a3b3d));
            g.fillEllipse (92.0f + (float) i * 40.0f, lo + 484.0f, 9.0f, 9.0f);
        }

        // en-tetes des pistes 1-4 et CONTROL
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto b = juce::Rectangle<float> ((float) (kFaderX + t * kFaderW + 5), lo + 196.0f, (float) kFaderW - 10.0f, 18.0f);
            g.setColour (juce::Colour (0xffc9cacc));
            g.fillRect (b);
            g.setColour (juce::Colours::black);
            g.setFont (panelFont (13.0f, true));
            g.drawText (juce::String (t + 1), b, juce::Justification::centred);
        }
        {
            auto b = juce::Rectangle<float> ((float) kCtrlX, lo + 196.0f, 1262.0f - (float) kCtrlX, 18.0f);
            g.setColour (juce::Colour (0xffc9cacc));
            g.fillRect (b);
            g.setColour (juce::Colours::black);
            g.drawText ("CONTROL", b, juce::Justification::centred);
        }

        // cadre de la zone des pads
        g.setColour (print);
        g.drawLine (290.0f, lo + 196.0f, 290.0f, lo + 588.0f, 1.5f);
        g.drawLine (1270.0f, lo + 196.0f, 1270.0f, lo + 588.0f, 1.5f);
        const float sep = (float) (kFaderX + kNumTracks * kFaderW + 3);
        g.drawLine (sep, lo + 196.0f, sep, lo + 376.0f, 1.0f);
        for (int t = 1; t < kNumTracks; ++t)
            g.drawLine ((float) (kFaderX + t * kFaderW), lo + 218.0f, (float) (kFaderX + t * kFaderW), lo + 372.0f, 0.6f);

        // groupe PAD (crochet)
        g.setFont (panelFont (13.0f, true));
        g.drawText ("PAD", 1292, (int) (lo + 314), 106, 16, juce::Justification::centred);
        g.drawLine (1286.0f, lo + 322.0f, 1318.0f, lo + 322.0f, 1.2f);
        g.drawLine (1372.0f, lo + 322.0f, 1408.0f, lo + 322.0f, 1.2f);
        g.drawLine (1408.0f, lo + 322.0f, 1408.0f, lo + 552.0f, 1.2f);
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
        // ecran SONS : haut/bas = son precedent/suivant (on l'ecoute), gauche/droite = banque
        if (dy != 0) browserStep (1, dy);
        else         browserStep (0, dx);
    }

    void MCR7Editor::browserStep (int what, int delta)
    {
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
        bi.empty = type == Choices::TrackLooper ? "Aucune boucle dans Documents/MCR7/Loops.\nEnregistre une boucle (REC) ou glisse un WAV sur la machine."
                 : type == Choices::TrackSampler ? "Aucun sample dans Documents/MCR7/Samples.\nGlisse un WAV sur la machine ou mets tes WAV dans ce dossier."
                                                : "Rien a choisir";
    }

    void MCR7Editor::navigate (int tab)
    {
        const int t = selTrack();
        if (tab != 0) cancelAllAuditions();   // on quitte la page SONS sans ENTER : retour au son d'origine
        if (tab == 0) { closeMenu(); navSel = 0; refreshBrowser(); repaintScreens(); return; }
        switch (tab)
        {
            case 1: openSoundEdit(); break;
            case 2: if (padMode == PadMode::Scene) openSceneEdit(); else openClipEdit(); break;
            case 3: openTrackSetting (t); break;
            case 4: openNoteSetting(); break;
            case 5: openFxEdit(); break;
            case 6: openScatterEdit(); break;
            case 7: openSceneEdit(); break;
            case 8: openRecSetting(); break;
            case 9: openProjectMenu(); break;
            default: break;
        }
        navSel = tab;
        repaintScreens();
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
                stepSel = (stepSel == step) ? -1 : step;
                bindKnobs();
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
            if (! b.valid()) continue;

            if (k.slider.getMinimum() != b.min || k.slider.getMaximum() != b.max)
                k.slider.setRange (b.min, b.max, 1);
            if (! k.slider.isMouseButtonDown() && (int) k.slider.getValue() != b.get())
                k.slider.setValue (b.get(), juce::dontSendNotification);

            const auto col = stepSel >= 0 ? Colours::warn : Colours::track (selTrack());
            k.slider.setColour (juce::Slider::rotarySliderFillColourId, col);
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
        repaintScreens();
        {
            const float sc = (float) getWidth() / (float) kW;   // LED de mesure
            repaint ((int) (80 * sc), (int) ((180 + 474) * sc), (int) (180 * sc), (int) (30 * sc));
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
        btnClip.lit = padMode == PadMode::Clip || padMode == PadMode::Scene;
        btnClip.blink = padMode == PadMode::Scene;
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
            static const T map[] = { { "TONE EDIT", 1 }, { "KIT EDIT", 1 }, { "LOOPER EDIT", 1 }, { "CLIP EDIT", 2 },
                                     { "FIRST/LAST", 2 }, { "TRACK SETTING", 3 }, { "NOTE MODE", 4 }, { "FX EDIT", 5 },
                                     { "SCATTER", 6 }, { "SCENE", 7 }, { "RECORDING", 8 }, { "PROJECT", 9 }, { "TEMPO", 9 } };
            navSel = -1;
            for (auto& e : map) if (menu->title.startsWith (e.prefix)) navSel = e.tab;
        }
        mainScreen.menu = detailScreen.menu = menu.get();
        refreshChips();
        bindKnobs();
        repaintScreens();
    }

    void MCR7Editor::closeMenu()
    {
        navSel = 0;
        menu.reset();
        menuReopen = nullptr;
        mainScreen.menu = detailScreen.menu = nullptr;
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
        info.items.push_back (infoItem ("MCR7", [] { return juce::String ("v") + versionString(); }));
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

        // chaque boucle est gardee en WAV (24 bits) dans Documents/MCR7/Loops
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
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MCR7").getChildFile (sub);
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
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MCR7");
        dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le projet MCR7",
                                                       dir.getChildFile (juce::File::createLegalFileName (project.name) + ".mcr7"),
                                                       "*.mcr7");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("mcr7");
            popup ("WRITE", project.saveToFile (f) ? "ENREGISTRE" : "ECHEC", 1300);
        });
    }

    void MCR7Editor::loadProject()
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("MCR7");
        chooser = std::make_unique<juce::FileChooser> ("Ouvrir un projet MCR7", dir, "*.mcr7");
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
}
