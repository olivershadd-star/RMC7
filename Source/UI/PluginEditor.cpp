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

        const char* trackTypeName (int type) { return type == Choices::TrackDrum ? "DRUM" : "TONE"; }

        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }
    }

    // ===================================================================== construction
    MCR7Editor::MCR7Editor (MCR7Processor& p)
        : AudioProcessorEditor (p), proc (p), project (p.getProject()), engine (p.getEngine())
    {
        setLookAndFeel (&lnf);
        addAndMakeVisible (content);
        content.setSize (kW, kH);
        buildPanel();

        setResizable (true, true);
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio ((double) kW / (double) kH);
            c->setSizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
        }
        setSize (kW, kH);
        setWantsKeyboardFocus (true);

        bindKnobs();
        startTimerHz (30);
    }

    MCR7Editor::~MCR7Editor()
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void MCR7Editor::buildPanel()
    {
        content.addAndMakeVisible (display);
        display.onTabClicked = [this] (int t) { if (menu) { menu->setTab (t); display.repaint(); } };
        display.onRowClicked = [this] (int r)
        {
            if (! menu) return;
            if (menu->row == r) { onValueEnter(); return; }   // deuxieme clic = ENTER
            menu->row = r;
            display.repaint();
        };
        display.onWheel = [this] (int d) { if (menu) { menu->moveRow (-d); display.repaint(); } };

        content.addAndMakeVisible (valueDial);
        valueDial.onTurn  = [this] (int d, bool fast) { onValueTurn (d, fast); };
        valueDial.onEnter = [this] { onValueEnter(); };

        for (auto* b : { &btnExit, &btnShift, &btnSound, &btnFilter, &btnMod, &btnFx, &btnMfx,
                         &btnMeasPrev, &btnMeasNext, &btnProject, &btnTempo, &btnRec, &btnPlay,
                         &btnClip, &btnSeq, &btnNote, &btnScatter })
            content.addAndMakeVisible (*b);

        btnPlay.big = true;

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
        bankButton (btnSound,  Bank::Sound,  [this] { if (isDrum (selTrack())) openKitEdit(); else openToneEdit(); });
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
            display.showPopup ("MULTI FX", juce::String (Mfx::info (gt).name) + (on ? "  ON" : "  OFF"), 900);
            refreshButtons();
        };

        btnMeasPrev.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openClipEdit(); return; }
            page = juce::jmax (0, page - 1);
            display.showPopup ("MEASURE", juce::String (page + 1) + " / " + juce::String (numPages (selTrack())), 700);
        };
        btnMeasNext.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m)) { openClipEdit(); return; }
            page = juce::jmin (numPages (selTrack()) - 1, page + 1);
            display.showPopup ("MEASURE", juce::String (page + 1) + " / " + juce::String (numPages (selTrack())), 700);
        };

        btnProject.onClick = [this] (const juce::ModifierKeys& m)
        {
            if (consumeShift (m))
            {
                clearLatch = ! clearLatch;
                if (clearLatch) display.showPopup ("CLEAR", "Appuie sur un pad", 1500);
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
            engine.recArmed.store (! engine.recArmed.load());
            refreshButtons();
        };
        btnPlay.onClick = [this] (const juce::ModifierKeys&)
        {
            if (proc.hostIsPlaying())
            {
                display.showPopup ("TRANSPORT", "Pilote par l'hote");
                return;
            }
            UiEvent e; e.kind = UiEvent::TogglePlay;
            engine.push (e);
        };

        btnClip.onClick    = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) openClipEdit(); else setPadMode (PadMode::Clip); };
        btnSeq.onClick     = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) comingSoon ("FIRST/LAST STEP", "v0.3"); else setPadMode (PadMode::Seq); };
        btnNote.onClick    = [this] (const juce::ModifierKeys& m) { if (consumeShift (m)) openNoteSetting(); else setPadMode (PadMode::Note); };
        btnScatter.onClick = [this] (const juce::ModifierKeys& m) { juce::ignoreUnused (consumeShift (m)); comingSoon ("SCATTER", "v0.3"); };

        // C1-C4
        for (int i = 0; i < 4; ++i)
        {
            auto& k = cKnobs[(size_t) i];
            k.caption = "C" + juce::String (i + 1);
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
                    display.showPopup (b.name, b.format (b.get()), 900);
                }
            };
        }

        // FX PRM / FX DEPTH : les deux parametres principaux du MULTI FX global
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
                display.showPopup (juce::String (ti.name) + " : " + ti.params[idx].name,
                                   formatParam (ti.params[idx], slot.get (idx)), 900);
            };
            content.addAndMakeVisible (k);
        };
        setupFxKnob (fxPrm, "FX PRM", false);
        setupFxKnob (fxDepth, "FX DEPTH", true);

        // faders + TRACK SEL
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
                display.showPopup ("TRACK " + juce::String (t + 1) + " LEVEL", juce::String (track (t).mix.get (TrackP::Level)), 700);
            };
            content.addAndMakeVisible (f);

            auto b = std::make_unique<PanelButton> ("TRACK " + juce::String (t + 1), "SET");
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

        // pads
        for (int i = 0; i < kNumPads; ++i)
        {
            auto pad = std::make_unique<Pad> (i);
            pad->onPress   = [this] (int idx, const juce::ModifierKeys& m) { onPadPress (idx, m); };
            pad->onRelease = [this] (int idx) { onPadRelease (idx); };
            content.addAndMakeVisible (*pad);
            pads[(size_t) i] = std::move (pad);
        }

        heldNotes.fill (-1);
        layoutPanel();
    }

    void MCR7Editor::layoutPanel()
    {
        display.setBounds (20, 54, 420, 200);
        valueDial.setBounds (466, 60, 84, 84);
        btnExit.setBounds (462, 164, 92, 36);
        btnShift.setBounds (462, 212, 92, 36);

        const int kx = 20, kw = 105;
        for (int i = 0; i < 4; ++i)
            cKnobs[(size_t) i].setBounds (kx + i * kw + 18, 272, 70, 82);

        PanelButton* banks[] = { &btnSound, &btnFilter, &btnMod, &btnFx };
        for (int i = 0; i < 4; ++i)
            banks[i]->setBounds (kx + i * kw + 8, 362, 90, 36);

        fxPrm.setBounds (452, 272, 58, 70);
        fxDepth.setBounds (512, 272, 58, 70);
        btnMfx.setBounds (462, 362, 92, 36);

        for (int t = 0; t < kNumTracks; ++t)
        {
            faders[(size_t) t].setBounds (kx + t * kw + 33, 414, 40, 150);
            trackSel[(size_t) t]->setBounds (kx + t * kw + 8, 576, 90, 40);
        }

        btnMeasPrev.setBounds (452, 420, 54, 36);
        btnMeasNext.setBounds (512, 420, 54, 36);
        btnProject.setBounds (452, 468, 114, 36);
        btnTempo.setBounds (452, 516, 114, 36);
        btnRec.setBounds (452, 576, 54, 40);
        btnPlay.setBounds (512, 576, 60, 40);

        const int px = 610, py = 104, ps = 112;
        PanelButton* modes[] = { &btnClip, &btnSeq, &btnNote, &btnScatter };
        for (int i = 0; i < 4; ++i)
            modes[i]->setBounds (px + i * ps + 6, 54, ps - 12, 38);

        for (int i = 0; i < kNumPads; ++i)
            pads[(size_t) i]->setBounds (px + (i % 4) * ps, py + (i / 4) * ps, ps - 8, ps - 8);
    }

    void MCR7Editor::paint (juce::Graphics& g)
    {
        g.fillAll (Colours::panel);

        // la facade est dessinee dans "content" ; ici seulement le fond
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (content.getTransform());

        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 8.0f, (float) kW - 16.0f, (float) kH - 16.0f), 10.0f);
        g.setColour (Colours::panel);
        g.fillRoundedRectangle (juce::Rectangle<float> (596.0f, 46.0f, 4.0f * 112.0f + 6.0f, 4.0f * 112.0f + 64.0f), 8.0f);

        g.setColour (Colours::text);
        g.setFont (panelFont (22.0f, true));
        g.drawText ("MCR7", 22, 14, 120, 30, juce::Justification::centredLeft);
        g.setColour (Colours::accent);
        g.setFont (panelFont (12.0f, true));
        g.drawText ("ANKS Labs", 100, 20, 120, 20, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f));
        g.drawText ("GROOVEBOX 4 TRACKS  v" + juce::String (versionString()), 180, 20, 260, 20, juce::Justification::centredLeft);

        g.setColour (Colours::textDim);
        g.setFont (panelFont (10.0f));
        g.drawText ("VALUE", 462, 44, 92, 14, juce::Justification::centred);
        g.drawText ("SHIFT puis bouton = fonction en couleur", 610, 560, 440, 14, juce::Justification::centredLeft);

        // separations
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (264, 20.0f, 580.0f);
        g.drawHorizontalLine (406, 20.0f, 580.0f);
    }

    void MCR7Editor::resized()
    {
        const float scale = (float) getWidth() / (float) kW;
        content.setTransform (juce::AffineTransform::scale (scale));
        content.setBounds (0, 0, kW, kH);
        repaint();
    }

    // ===================================================================== etat
    int MCR7Editor::selTrack() const { return juce::jlimit (0, kNumTracks - 1, engine.selectedTrack.load()); }
    bool MCR7Editor::isDrum (int t) const { return project.tracks[(size_t) t].type.load() == Choices::TrackDrum; }
    int MCR7Editor::selInst() const { return juce::jlimit (0, kDrumInsts - 1, engine.selectedInst[(size_t) selTrack()].load()); }

    bool MCR7Editor::consumeShift (const juce::ModifierKeys& mods)
    {
        const bool s = shiftLatched || mods.isShiftDown();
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
        const char* names[] = { "SOUND", "FILTER", "MOD", "FX" };
        juce::String txt;
        for (auto& kb : knobBindings) txt << (kb.valid() ? kb.name : "-") << "  ";
        display.showPopup (names[(int) b], txt.trim(), 900);
    }

    int MCR7Editor::padToNote (int pad) const
    {
        const int row = 3 - pad / 4, col = pad % 4;
        const int oct = project.global.get (GlobalP::NoteOctave);
        const int trans = project.global.get (GlobalP::NoteTranspose);
        return juce::jlimit (0, 127, 48 + 12 * oct + trans + row * 4 + col);
    }

    // ===================================================================== pads
    void MCR7Editor::onPadPress (int pad, const juce::ModifierKeys& mods)
    {
        const int t = selTrack();
        auto& tr = track (t);
        const bool shift = consumeShift (mods);
        const int velo = project.global.get (GlobalP::PadVelo);

        if (padMode == PadMode::Clip)
        {
            if (copyPending)
            {
                tr.clips[(size_t) pad].copyFrom (project.tracks[(size_t) copyTrack].clips[(size_t) copyClip]);
                copyPending = false;
                display.showPopup ("COPY", "CLIP " + two (copyClip + 1) + " > " + two (pad + 1));
                return;
            }
            if (clearLatch)
            {
                tr.clips[(size_t) pad].clear();
                clearLatch = false;
                refreshButtons();
                display.showPopup ("CLEAR", "CLIP " + two (pad + 1));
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

        // NOTE
        UiEvent e;
        e.kind = UiEvent::NoteOn;
        e.track = (int8_t) t;
        e.b = (int16_t) velo;
        if (isDrum (t))
        {
            e.a = (int16_t) pad;
            engine.selectedInst[(size_t) t].store (pad);
            bindKnobs();
        }
        else
            e.a = (int16_t) padToNote (pad);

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
        if (menu)
        {
            if (shiftLatched || juce::ModifierKeys::getCurrentModifiers().isShiftDown())
            {
                menu->moveRow (-delta);
            }
            else if (auto* it = menu->selected())
            {
                if (it->change) it->change (delta * (fast ? it->coarseStep : 1));
                else menu->moveRow (-delta);   // sur une action : deplace le curseur
            }
            display.repaint();
            return;
        }

        const int t = selTrack();
        if (isDrum (t) && padMode != PadMode::Clip)
        {
            const int inst = juce::jlimit (0, kDrumInsts - 1, selInst() + delta);
            engine.selectedInst[(size_t) t].store (inst);
            bindKnobs();
            auto* s = track (t).insts[(size_t) inst].firstSample();
            display.showPopup ("INST " + two (inst + 1), s != nullptr ? s->name : "(vide)", 800);
            return;
        }

        // sinon : tempo
        project.global.set (globalDefs, GlobalP::Bpm, project.global.get (GlobalP::Bpm) + delta * (fast ? 5 : 1));
        display.showPopup ("TEMPO", juce::String (project.global.get (GlobalP::Bpm)) + " BPM", 700);
    }

    void MCR7Editor::onValueEnter()
    {
        if (menu)
            if (auto* it = menu->selected())
                if (it->action)
                {
                    auto fn = it->action;   // l'action peut fermer le menu
                    fn();
                    display.repaint();
                }
    }

    void MCR7Editor::exitPressed (bool shift)
    {
        if (shift) { tapTempo(); return; }

        if (menu) { closeMenu(); return; }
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
        display.showPopup ("TAP TEMPO", juce::String (project.global.get (GlobalP::Bpm)) + " BPM", 800);
    }

    bool MCR7Editor::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::spaceKey)   { btnPlay.onClick ({}); return true; }
        if (k == juce::KeyPress::escapeKey)  { exitPressed (false); return true; }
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

    MCR7Editor::KnobBinding MCR7Editor::makeMfxKnob (bool depth)
    {
        KnobBinding b;
        const int t = selTrack();
        const bool drum = isDrum (t);
        MfxSlot& slot = drum ? track (t).kitMfx : track (t).tone.mfx;
        const auto& ti = Mfx::info (slot.type.load());
        const int idx = depth ? ti.depth : ti.prm;
        if (idx < 0)
        {
            // MFX en THRU : le bouton choisit le type d'effet
            if (depth) return {};
            b.name = "MFX TYPE";
            b.min = 0; b.max = Mfx::NumTypes - 1;
            b.get = [&slot] { return slot.type.load(); };
            b.set = [this, &slot] (int v) { Mfx::setType (slot, v); pendingReopen = true; };
            b.format = [] (int v) { return juce::String (Mfx::info (v).name); };
            return b;
        }
        const auto& pd = ti.params[idx];
        b.name = juce::String ("MFX ") + pd.name;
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

        if (! isDrum (t))
        {
            switch (bank)
            {
                case Bank::Sound:
                    knobBindings = { makeToneKnob (ToneP::AttackOfs, "ATTACK"), makeToneKnob (ToneP::DecayOfs, "DECAY"),
                                     makeToneKnob (ToneP::ReleaseOfs, "RELEASE"), makeToneKnob (ToneP::Coarse, "PITCH") };
                    break;
                case Bank::Filter:
                    knobBindings = { makeToneKnob (ToneP::CutoffOfs, "CUTOFF"), makeToneKnob (ToneP::ResoOfs, "RESO"),
                                     makeToneKnob (ToneP::FenvDepthOfs, "ENV DEPTH"), makeToneKnob (ToneP::Xmod12, "XMOD 1-2") };
                    break;
                case Bank::Mod:
                    knobBindings = { makeToneKnob (ToneP::LfoRateOfs, "LFO RATE"), makeToneKnob (ToneP::LfoPitchOfs, "PITCH DPT"),
                                     makeToneKnob (ToneP::LfoFilterOfs, "FILTER DPT"), makeToneKnob (ToneP::LfoAmpOfs, "AMP DPT") };
                    break;
                case Bank::Fx:
                    knobBindings = { makeMfxKnob (false), makeMfxKnob (true),
                                     makeMixKnob (TrackP::RevSend, "REV SEND"), makeMixKnob (TrackP::DlySend, "DLY SEND") };
                    break;
            }
        }
        else
        {
            switch (bank)
            {
                case Bank::Sound:
                    knobBindings = { makeDrumKnob (DrumP::Coarse, "PITCH"), makeDrumKnob (DrumP::AenvA, "ATTACK"),
                                     makeDrumKnob (DrumP::AenvD, "DECAY"), makeDrumKnob (DrumP::Level, "INST LEVEL") };
                    break;
                case Bank::Filter:
                    knobBindings = { makeDrumKnob (DrumP::Cutoff, "CUTOFF"), makeDrumKnob (DrumP::Reso, "RESO"),
                                     makeDrumKnob (DrumP::FenvDepth, "ENV DEPTH"), makeDrumKnob (DrumP::FltType, "FLT TYPE") };
                    break;
                case Bank::Mod:
                    knobBindings = { makeDrumKnob (DrumP::PenvDepth, "PENV DEPTH"), makeDrumKnob (DrumP::PenvD, "PENV DECAY"),
                                     makeDrumKnob (DrumP::Pan, "INST PAN"), makeDrumKnob (DrumP::MuteGrp, "MUTE GRP") };
                    break;
                case Bank::Fx:
                    knobBindings = { makeMfxKnob (false), makeMfxKnob (true),
                                     makeMixKnob (TrackP::RevSend, "REV SEND"), makeMixKnob (TrackP::DlySend, "DLY SEND") };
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

        page = juce::jlimit (0, numPages (selTrack()) - 1, page);
        refreshKnobs();
        refreshPads();
        refreshHome();
        refreshButtons();
        display.repaint();
    }

    void MCR7Editor::refreshButtons()
    {
        btnShift.lit = shiftLatched;
        btnMfx.lit = project.globalMfxOn.load();
        btnMfx.repaint();
        btnSound.lit  = bank == Bank::Sound  && stepSel < 0;
        btnFilter.lit = bank == Bank::Filter && stepSel < 0;
        btnMod.lit    = bank == Bank::Mod    && stepSel < 0;
        btnFx.lit     = bank == Bank::Fx     && stepSel < 0;
        btnClip.lit = padMode == PadMode::Clip;
        btnSeq.lit  = padMode == PadMode::Seq;
        btnNote.lit = padMode == PadMode::Note;
        btnRec.lit  = engine.recArmed.load();
        btnRec.ledColour = Colours::warn;
        btnRec.blink = engine.recArmed.load() && ! engine.playing.load();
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

        for (auto* b : { &btnShift, &btnSound, &btnFilter, &btnMod, &btnFx, &btnClip, &btnSeq, &btnNote,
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
                    p.label = noteName (n);
                    p.brightness = (n % 12 == 0) ? 0.5f : 0.16f;
                }
                if (padHeld[(size_t) i]) p.brightness = 1.0f;
            }
        }

        for (auto& p : pads) p->repaint();
    }

    void MCR7Editor::refreshHome()
    {
        auto& h = display.home;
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

            if (isDrum (t))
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
        auto& se = display.stepEdit;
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
    }

    // ===================================================================== menus
    void MCR7Editor::openMenu (std::unique_ptr<Menu> m, std::function<void()> reopen)
    {
        // en rouvrant le meme menu (changement de piste), on garde l'onglet et la ligne
        if (menu && m && menu->title.upToFirstOccurrenceOf (" ", false, false) == m->title.upToFirstOccurrenceOf (" ", false, false))
        {
            m->tab = juce::jlimit (0, (int) m->tabs.size() - 1, menu->tab);
            m->row = menu->row;
        }
        menu = std::move (m);
        menuReopen = std::move (reopen);
        display.menu = menu.get();
        display.repaint();
    }

    void MCR7Editor::closeMenu()
    {
        menu.reset();
        menuReopen = nullptr;
        display.menu = nullptr;
        display.repaint();
    }

    void MCR7Editor::comingSoon (const juce::String& what, const juce::String& version)
    {
        display.showPopup (what, "arrive en " + version, 1400);
    }

    void MCR7Editor::openToneEdit()
    {
        const int t = selTrack();
        auto& tone = track (t).tone;
        auto m = std::make_unique<Menu>();
        m->title = "TONE EDIT  TRACK " + juce::String (t + 1);

        // reglages communs
        for (auto* pg : { "SOUND", "STRUCT", "UNISON" })
            m->tabs.push_back (pageFromDefs (pg, tone.common, toneDefs));

        // pages d'un partial : la premiere ligne choisit le partial, les suivantes suivent ce choix
        auto partialPage = [this] (const juce::String& page)
        {
            MenuTab tab;
            tab.name = page;

            MenuItem pick;
            pick.label = "PARTIAL";
            pick.value = [this]
            {
                auto& tn = track (selTrack()).tone;
                juce::String txt = juce::String (selPartial + 1) + "   [";
                for (int p = 0; p < kNumPartials; ++p)
                    txt << (tn.getP (p, PartialP::Switch) == 1 ? juce::String (p + 1) : juce::String ("-"));
                return txt + "]";
            };
            pick.change = [this] (int d) { selPartial = juce::jlimit (0, kNumPartials - 1, selPartial + d); };
            tab.items.push_back (pick);

            for (int i = 0; i < PartialP::Count; ++i)
            {
                if (page != partialDefs[i].page) continue;
                MenuItem it;
                it.label = partialDefs[i].name;
                it.value = [this, i] { return formatParam (partialDefs[i], track (selTrack()).tone.getP (selPartial, i)); };
                it.change = [this, i] (int d)
                {
                    auto& tn = track (selTrack()).tone;
                    tn.setP (selPartial, i, tn.getP (selPartial, i) + d);
                };
                const int range = partialDefs[i].max - partialDefs[i].min;
                it.coarseStep = range > 300 ? 16 : (range > 60 ? 4 : 1);
                tab.items.push_back (it);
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
                    display.showPopup ("PARTIAL " + juce::String (selPartial + 1), "COPIE");
                }));
            }
            return tab;
        };

        for (auto* pg : { "OSC", "PITCH", "FILTER", "FENV", "AMP", "AENV", "LFO1", "LFO2", "STEP1", "STEP2", "EQ", "RANGE" })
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
        for (int i = 0; i < numTonePresets(); ++i)
        {
            const juce::String label = juce::String (tonePresetCategory (i)).paddedRight (' ', 5) + " " + tonePresetName (i);
            lib.items.push_back (actionItem (label, [this, i]
            {
                applyTonePreset (track (selTrack()).tone, i);
                display.showPopup ("TONE", tonePresetName (i));
            }));
        }
        m->tabs.push_back (std::move (lib));

        openMenu (std::move (m), [this] { if (isDrum (selTrack())) openKitEdit(); else openToneEdit(); });
    }

    void MCR7Editor::openKitEdit()
    {
        const int t = selTrack();
        auto m = std::make_unique<Menu>();
        m->title = "KIT EDIT  TRACK " + juce::String (t + 1);

        auto instPicker = [this]
        {
            MenuItem pick;
            pick.label = "INST";
            pick.value = [this]
            {
                auto* s = track (selTrack()).insts[(size_t) selInst()].firstSample();
                return two (selInst() + 1) + "  " + (s != nullptr ? s->name : juce::String ("(vide)"));
            };
            pick.change = [this] (int d)
            {
                engine.selectedInst[(size_t) selTrack()].store (juce::jlimit (0, kDrumInsts - 1, selInst() + d));
                bindKnobs();
            };
            return pick;
        };

        // pages de l'instrument choisi (relues a chaque affichage)
        auto instPage = [this, instPicker] (const juce::String& page)
        {
            MenuTab tab;
            tab.name = page;
            tab.items.push_back (instPicker());
            for (int i = 0; i < DrumP::Count; ++i)
            {
                if (page != drumDefs[i].page) continue;
                MenuItem it;
                it.label = drumDefs[i].name;
                it.value = [this, i] { return formatParam (drumDefs[i], track (selTrack()).insts[(size_t) selInst()].p.get (i)); };
                it.change = [this, i] (int d)
                {
                    auto& p = track (selTrack()).insts[(size_t) selInst()].p;
                    p.set (drumDefs, i, p.get (i) + d);
                };
                it.coarseStep = (drumDefs[i].max - drumDefs[i].min) > 300 ? 16 : 1;
                tab.items.push_back (it);
            }
            return tab;
        };

        m->tabs.push_back (instPage ("INST"));

        // couches (WMT 1-3)
        MenuTab wave;
        wave.name = "WAVE";
        wave.items.push_back (instPicker());
        MenuItem lpick;
        lpick.label = "WAVE (couche)";
        lpick.value = [this] { return juce::String (selLayer + 1) + " / 3"; };
        lpick.change = [this] (int d) { selLayer = juce::jlimit (0, kNumLayers - 1, selLayer + d); };
        wave.items.push_back (lpick);
        wave.items.push_back (infoItem ("Sample", [this]
        {
            auto* s = track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].sample.load();
            return s != nullptr ? s->name : juce::String ("(vide)");
        }));
        wave.items.push_back (actionItem ("LOAD SAMPLE...", [this] { chooseSample (selTrack(), selInst(), selLayer); }));
        wave.items.push_back (actionItem ("CLEAR SAMPLE", [this]
        {
            project.clearDrumSample (selTrack(), selInst(), selLayer);
            display.showPopup ("WAVE " + juce::String (selLayer + 1), "VIDE");
        }));
        for (int i = 0; i < LayerP::Count; ++i)
        {
            MenuItem it;
            it.label = layerDefs[i].name;
            it.value = [this, i] { return formatParam (layerDefs[i], track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].p.get (i)); };
            it.change = [this, i] (int d)
            {
                auto& p = track (selTrack()).insts[(size_t) selInst()].layers[(size_t) selLayer].p;
                p.set (layerDefs, i, p.get (i) + d);
            };
            it.coarseStep = (layerDefs[i].max - layerDefs[i].min) > 300 ? 16 : 1;
            wave.items.push_back (it);
        }
        m->tabs.push_back (std::move (wave));

        for (auto* pg : { "PENV", "FILTER", "FENV", "AENV" })
            m->tabs.push_back (instPage (pg));
        m->tabs.push_back (mfxTab ([this]() -> MfxSlot& { return track (selTrack()).kitMfx; }, false));

        MenuTab kit;
        kit.name = "KIT";
        kit.items.push_back (infoItem ("Kit", [this] { return track (selTrack()).kitName; }));
        kit.items.push_back (actionItem ("SAVE KIT...", [this] { saveKitFile(); }));
        kit.items.push_back (actionItem ("LOAD KIT...", [this] { loadKitFile(); }));
        kit.items.push_back (actionItem ("KIT ANKS (sons de synthese)", [this, t]
        {
            project.loadDefaultKit (t);
            display.showPopup ("KIT", "KIT ANKS");
        }));
        kit.items.push_back (actionItem ("VIDER LE KIT", [this, t]
        {
            for (int i = 0; i < kDrumInsts; ++i) project.clearDrumSample (t, i);
            display.showPopup ("KIT", "VIDE");
        }));
        kit.items.push_back (actionItem ("COPIER L'INST VERS TOUS LES PADS", [this, t]
        {
            const auto& src = track (t).insts[(size_t) selInst()].p;
            for (int i = 0; i < kDrumInsts; ++i)
                if (i != selInst()) track (t).insts[(size_t) i].p.copyFrom (src);
            display.showPopup ("KIT", "REGLAGES COPIES");
        }));
        kit.items.push_back (infoItem ("Astuce", [] { return juce::String ("glisse un WAV sur un pad"); }));
        m->tabs.push_back (std::move (kit));

        openMenu (std::move (m), [this] { if (isDrum (selTrack())) openKitEdit(); else openToneEdit(); });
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
            const int nt = juce::jlimit (0, 1, track (t).type.load() + d);
            if (nt == track (t).type.load()) return;
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            track (t).type.store (nt);
            if (nt == Choices::TrackDrum && ! track (t).insts[0].hasSound())
                project.loadDefaultKit (t);
            bindKnobs();
        };
        gen.items.push_back (type);
        gen.items.push_back (infoItem ("Sound Src", [] { return juce::String ("TRACK"); }));
        m->tabs.push_back (std::move (gen));

        m->tabs.push_back (pageFromDefs ("MIX", tr.mix, trackDefs));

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
            if (L * 2 > kMaxSteps) { display.showPopup ("CLIP", "128 PAS MAXIMUM"); return; }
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
            display.showPopup ("STEP LENGTH", juce::String (L * 2));
        }));
        tools.items.push_back (actionItem ("EFFACER LE CLIP", [this, t, c]
        {
            track (t).clips[(size_t) c].clear();
            display.showPopup ("CLEAR", "CLIP " + two (c + 1));
        }));
        m->tabs.push_back (std::move (tools));

        openMenu (std::move (m), [this] { openClipEdit(); });
    }

    MenuTab MCR7Editor::mfxTab (std::function<MfxSlot&()> slot, bool global)
    {
        MenuTab tab;
        tab.name = "MFX";

        if (global)
        {
            MenuItem sw;
            sw.label = "MULTI FX";
            sw.value = [this] { return juce::String (project.globalMfxOn.load() ? "ON" : "OFF"); };
            sw.change = [this] (int d) { project.globalMfxOn.store (d > 0); };
            tab.items.push_back (sw);
        }

        MenuItem type;
        type.label = "MFX Type";
        type.value = [slot] { return juce::String (Mfx::info (slot().type.load()).name); };
        type.change = [this, slot] (int d)
        {
            auto& s = slot();
            Mfx::setType (s, juce::jlimit (0, Mfx::NumTypes - 1, s.type.load() + d));
            pendingReopen = true;   // les parametres changent avec le type
        };
        tab.items.push_back (type);

        const int t = slot().type.load();
        const auto& ti = Mfx::info (t);
        for (int i = 0; i < ti.numParams; ++i)
        {
            MenuItem it;
            juce::String label = ti.params[i].name;
            if (i == ti.prm) label << "  [PRM]";
            if (i == ti.depth) label << "  [DPT]";
            it.label = label;
            it.value = [slot, i] { auto& s = slot(); return formatParam (Mfx::info (s.type.load()).params[i], s.get (i)); };
            it.change = [slot, i] (int d) { auto& s = slot(); Mfx::setParam (s, i, s.get (i) + d); };
            const int range = ti.params[i].max - ti.params[i].min;
            it.coarseStep = range > 300 ? 16 : (range > 60 ? 4 : 1);
            tab.items.push_back (it);
        }
        if (! global)
            tab.items.push_back (infoItem ("C1 / C2 (FX)", [] { return juce::String ("PRM / DEPTH"); }));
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
            display.showPopup ("MOTION", "EFFACE");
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
            display.showPopup ("MOTION", "BOUTON NON ENREGISTRABLE");
            return;
        }
        const int t = selTrack();
        auto& clip = currentClip (t);
        auto* lane = clip.findOrCreateLane (b.motionKind, b.motionParam, b.motionUsesInst ? selInst() : 0);
        if (lane == nullptr)
        {
            display.showPopup ("MOTION", "8 LIGNES MAXIMUM");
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
        display.showPopup ("MOTION DESIGNER", b.name + " : " + juce::String (L) + " PAS");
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
            display.showPopup ("PROJECT", "NOUVEAU");
        }));
        main.items.push_back (paramItem (project.global, globalDefs, GlobalP::ProjLevel));
        m->tabs.push_back (std::move (main));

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
        tab.items.push_back (actionItem ("TAP (ou SHIFT + EXIT)", [this] { tapTempo(); }));
        m->tabs.push_back (std::move (tab));
        openMenu (std::move (m), nullptr);
    }

    void MCR7Editor::openNoteSetting()
    {
        auto m = std::make_unique<Menu>();
        m->title = "NOTE MODE SETTING";
        m->tabs.push_back (pageFromDefs ("NOTE", project.global, globalDefs));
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
            display.showPopup ("COPY", "Choisis le pad de destination", 1500);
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
            display.showPopup ("SYSTEM", "ALL NOTES OFF");
        }));
        tab.items.push_back (infoItem ("MIDI", [] { return juce::String ("vers la piste choisie"); }));
        tab.items.push_back (infoItem ("MIDI DRUM", [] { return juce::String ("C1 (36) = pad 1"); }));
        tab.items.push_back (infoItem ("Version", [] { return juce::String ("v") + versionString(); }));
        m->tabs.push_back (std::move (tab));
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
                display.showPopup ("INST " + two (inst + 1) + " WAVE " + juce::String (layer + 1),
                                   f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                display.showPopup ("ERREUR", err, 1600);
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
                display.showPopup ("PARTIAL " + juce::String (partial + 1) + " PCM", f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                display.showPopup ("ERREUR", err, 1600);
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
            display.showPopup ("SAVE TONE", project.saveTone (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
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
            display.showPopup ("LOAD TONE", project.loadTone (t, f) ? track (t).tone.name : "FICHIER ILLISIBLE", 1300);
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
            display.showPopup ("SAVE KIT", project.saveKit (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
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
            display.showPopup ("LOAD KIT", project.loadKit (t, f) ? track (t).kitName : "FICHIER ILLISIBLE", 1300);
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
            display.showPopup ("WRITE", project.saveToFile (f) ? "ENREGISTRE" : "ECHEC", 1300);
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
            display.showPopup ("LOAD", project.name, 1300);
        }
        else
            display.showPopup ("LOAD", "FICHIER ILLISIBLE", 1500);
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
            display.showPopup ("LOAD TONE", project.loadTone (t, first) ? track (t).tone.name : "ECHEC", 1300);
            return;
        }
        if (first.hasFileExtension ("mcr7kit"))
        {
            display.showPopup ("LOAD KIT", project.loadKit (t, first) ? track (t).kitName : "ECHEC", 1300);
            return;
        }

        if (! isDrum (t))
        {
            // piste TONE : le sample devient l'oscillateur PCM du partial choisi
            juce::String err;
            if (project.loadPcmSample (t, selPartial, first, err))
                display.showPopup ("PARTIAL " + juce::String (selPartial + 1) + " PCM", first.getFileNameWithoutExtension().toUpperCase().substring (0, 12), 1300);
            else
                display.showPopup ("ERREUR", err, 1500);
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
        display.showPopup ("INST " + two (target + 1), juce::String (loaded) + " sample(s) charge(s)", 1300);
    }
}
