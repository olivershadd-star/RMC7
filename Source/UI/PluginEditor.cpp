#include "PluginEditor.h"
#include "Pages.h"
#include "Workspace.h"

#ifndef MCR7_VERSION_STRING
 #define MCR7_VERSION_STRING "dev"
#endif

namespace mcr7::ui
{
    const char* versionString() { return MCR7_VERSION_STRING; }

    namespace
    {
        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }
        const juce::Rectangle<int> kScreen { 240, 100, 1352, 568 };   // interieur du grand ecran
        const juce::Rectangle<int> kMsg { 868, 8, 236, 40 };
        const juce::Rectangle<int> kMeter { 722, 8, 138, 40 };
        const juce::Rectangle<int> kKnobRow { 8, 702, 1584, 96 };

        struct ActionName { const char* id; const char* name; };
        const ActionName actionNames[] = {
            { "act.play", "PLAY" }, { "act.stop", "STOP" }, { "act.rec", "REC" }, { "act.tap", "TAP" }, { "act.fill", "FILL" },
            { "act.tprev", "Piste precedente" }, { "act.tnext", "Piste suivante" }, { "act.kprev", "Page de potards precedente" },
            { "act.knext", "Page de potards suivante" }, { "act.gfx", "Effet general marche/arret" } };
    }

    // ===================================================================== construction
    MCR7Editor::MCR7Editor (MCR7Processor& p)
        : AudioProcessorEditor (p), proc (p), project (p.getProject()), engine (p.getEngine()), control (p.getControl())
    {
        setLookAndFeel (&lnf);
        addAndMakeVisible (content);
        buildTop();

        for (int t = 0; t < kNumTracks; ++t)
        {
            auto* s = strips.add (new TrackStrip (*this, t));
            s->setTooltip ("Clic = choisir la piste (touches 1 a 6)   S = seule   M = couper   clic droit = type de piste");
            content.addAndMakeVisible (s);
        }
        clipGrid = std::make_unique<ClipGrid> (*this);
        clipGrid->setTooltip ("Clic = lancer le clip (re-clic = arreter la piste)   clic droit = recopier, vider, controleur");
        sceneGrid = std::make_unique<SceneGrid> (*this);
        sceneGrid->setTooltip ("Clic sur une case vide = memoriser ce qui joue   clic sur une scene = la rappeler   clic droit = duree, effacer");
        content.addAndMakeVisible (*clipGrid);
        content.addAndMakeVisible (*sceneGrid);
        for (auto& s : { KSlot { { ParamRef::Glob, GlobalP::ChainSw }, "ENCHAINER" }, KSlot { { ParamRef::Glob, GlobalP::ChainStart }, "DE" }, KSlot { { ParamRef::Glob, GlobalP::ChainEnd }, "A" } })
            content.addAndMakeVisible (chainDials.add (new ParamDial (*this, s)));

        seqPage = std::make_unique<SequencePage> (*this);
        soundPage = std::make_unique<SoundPage> (*this);
        mixerPage = std::make_unique<MixerPage> (*this);
        filesPage = std::make_unique<FilesPage> (*this);
        controlPanel = std::make_unique<ControlPanel> (*this);
        for (juce::Component* c : { (juce::Component*) seqPage.get(), (juce::Component*) soundPage.get(), (juce::Component*) mixerPage.get(), (juce::Component*) filesPage.get(), (juce::Component*) controlPanel.get() })
            content.addChildComponent (c);

        for (int i = 0; i < 8; ++i)
        {
            auto* d = kDials.add (new ParamDial (*this, i));
            d->accent = Colours::accent;
            d->setTooltip ("Potard K" + juce::String (i + 1) + " : il suit le bloc sur lequel tu cliques, comme le potard " + juce::String (i + 1) + " de ton controleur. Clic droit = l'assigner.");
            content.addAndMakeVisible (d);
        }

        playBand = std::make_unique<PlayBand> (*this);
        playBand->setTooltip ("Joue avec la souris. REC allume a l'arret : chaque note s'ecrit sur le pas suivant.");
        content.addAndMakeVisible (*playBand);
        btnPlayMode.onClick = [this] { playBand->scatter = false; project.scatterOn.store (false); playBand->repaint(); };
        btnScatter.onClick = [this] { playBand->scatter = ! playBand->scatter; if (! playBand->scatter) project.scatterOn.store (false); playBand->repaint(); };
        auto octave = [this] (int d)
        {
            const int o = juce::jlimit (-4, 4, project.global.get (GlobalP::NoteOctave) + d);
            project.global.set (globalDefs, GlobalP::NoteOctave, o);
            popup ("OCTAVE", (o > 0 ? "+" : "") + juce::String (o), 600);
            playBand->repaint();
        };
        btnOctDown.onClick = [octave] { octave (-1); };
        btnOctUp.onClick = [octave] { octave (1); };
        btnPlayMode.setTooltip ("La bande joue la piste choisie.");
        btnScatter.setTooltip ("La bande devient les 10 effets SCATTER (coupures, repetitions, ralentis). Clic = marche / arret.");
        for (auto* b : { &btnPlayMode, &btnScatter, &btnOctDown, &btnOctUp }) content.addAndMakeVisible (*b);

        helpLine.setFont (panelFont (13.0f));
        helpLine.setColour (juce::Label::textColourId, Colours::textDim);
        helpLine.setInterceptsMouseClicks (false, false);
        content.addAndMakeVisible (helpLine);

        control.onUserEdit = [this] { commitAudition (true); };   // regler un son ecoute, c'est le garder
        layout();
        content.setSize (kW, kH);
        setResizable (true, true);
        applyWindowSize (kW);
        setWantsKeyboardFocus (true);
        for (int t = 0; t < kNumTracks; ++t) soundClipShown[(size_t) t] = track (t).currentClip.load();
        lastTrack = selTrack();
        lastGeneration = proc.projectGeneration.load();
        scanUserFiles();
        setView (View::Seq);
        startTimerHz (30);
    }

    MCR7Editor::~MCR7Editor()
    {
        stopTimer();
        playBand->release();
        cancelAllAuditions();
        control.onUserEdit = nullptr;
        control.lockStep.store (-1);
        control.cancelLearn();
        engine.fill.store (false);
        setLookAndFeel (nullptr);
    }

    void MCR7Editor::buildTop()
    {
        auto act = [this] (PanelButton& b, const juce::String& id, const juce::String& name, const juce::String& help)
        {
            b.actionId = id;
            b.onClick = [this, id] { control.action (id, true); refreshAll(); };
            b.onRight = [this, id, name] { showActionMenu (id, name); };
            b.setTooltip (help + "   (clic droit = controleur)");
        };
        btnStop.symbol = "stop"; btnPlay.symbol = "play"; btnRec.symbol = "rec";
        act (btnStop, "act.stop", "STOP", "Arreter. Deux fois = couper tout le son.");
        act (btnPlay, "act.play", "PLAY", "Lecture (barre d'espace).");
        act (btnRec, "act.rec", "REC", "Enregistrer les notes et les mouvements de potards. A l'arret : pas a pas. Piste LOOPER : enregistre une boucle.");
        act (btnTap, "act.tap", "TAP", "Tape le tempo.");
        btnPlay.ledColour = juce::Colour (0xff4fb37a);
        auto play = btnPlay.onClick;
        btnPlay.onClick = [this, play] { if (proc.hostIsPlaying()) popup ("LECTURE", "pilotee par Ableton", 1200); else play(); };
        btnUndo.onClick = [this] { undo(); };
        btnRedo.onClick = [this] { redo(); };
        btnUndo.setTooltip ("Annuler le dernier changement du sequenceur (Ctrl+Z).");
        btnRedo.setTooltip ("Refaire (Ctrl+Y).");
        btnOpen.onClick = [this] { loadProject(); };
        btnSave.onClick = [this] { saveProject(); };
        btnProject.onClick = [this] { showProjectMenu(); };
        btnControl.onClick = [this] { showControlPanel (! controlPanel->isVisible()); };
        btnOpen.setTooltip ("Ouvrir un projet .rmc7 (Ctrl+O).");
        btnSave.setTooltip ("Sauver le projet (Ctrl+S).");
        btnProject.setTooltip ("Nouveau, sauver sous, renommer.");
        btnControl.setTooltip ("Brancher un controleur MIDI : MPK Mini, MIDImix ou autre.");
        btnControl.ledColour = Colours::gold;
        for (auto* b : { &btnStop, &btnPlay, &btnRec, &btnTap, &btnUndo, &btnRedo, &btnOpen, &btnSave, &btnProject, &btnControl }) content.addAndMakeVisible (*b);
        bpmBox = std::make_unique<BpmBox> (*this);
        bpmBox->setTooltip ("Tempo : glisser haut/bas ou molette. Dans Ableton, c'est Ableton qui commande.");
        content.addAndMakeVisible (*bpmBox);

        static const char* names[] = { "SEQUENCE", "SON", "MIXER", "FICHIERS" };
        static const char* help[] = { "Programmer les pas et les notes (F1).", "Tous les reglages du son de la piste, sur une page (F2).", "Volumes, envois, compresseurs, effet general, master (F3).", "Banques de sons et tes fichiers (F4)." };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = tabs[(size_t) i];
            b.label = names[i];
            b.fontSize = 16.0f;
            b.setTooltip (help[i]);
            b.onClick = [this, i] { setView ((View) i); };
            content.addAndMakeVisible (b);
        }
    }

    void MCR7Editor::layout()
    {
        auto put = [] (juce::Component& c, int x, int y, int w, int h) { c.setBounds (x, y, w, h); };
        put (btnStop, 330, 8, 48, 40); put (btnPlay, 382, 8, 60, 40); put (btnRec, 446, 8, 48, 40);
        put (*bpmBox, 540, 8, 84, 40); put (btnTap, 628, 8, 52, 40);
        put (btnUndo, 1112, 8, 74, 40); put (btnRedo, 1188, 8, 74, 40);
        put (btnOpen, 1272, 8, 66, 40); put (btnSave, 1340, 8, 66, 40); put (btnProject, 1408, 8, 70, 40); put (btnControl, 1482, 8, 110, 40);
        for (int t = 0; t < kNumTracks; ++t) strips[t]->setBounds (8, 64 + t * 61, 224, 58);
        put (*clipGrid, 8, 432, 224, 84);
        put (*sceneGrid, 8, 518, 224, 84);
        for (int i = 0; i < 3; ++i) chainDials[i]->setBounds (i == 0 ? 8 : 108 + (i - 1) * 62, i == 0 ? 612 : 606, i == 0 ? 96 : 60, i == 0 ? 42 : 62);
        for (int i = 0; i < 4; ++i) put (tabs[(size_t) i], 240 + i * 160, 64, 156, 32);
        for (juce::Component* c : { (juce::Component*) seqPage.get(), (juce::Component*) soundPage.get(), (juce::Component*) mixerPage.get(), (juce::Component*) filesPage.get(), (juce::Component*) controlPanel.get() })
            c->setBounds (kScreen);
        for (int i = 0; i < 8; ++i) kDials[i]->setBounds (kKnobRow.getX() + i * 198, kKnobRow.getY(), 196, kKnobRow.getHeight());
        put (btnPlayMode, 8, 804, 92, 30); put (btnScatter, 8, 836, 92, 30);
        put (btnOctDown, 8, 868, 45, 60); put (btnOctUp, 55, 868, 45, 60);
        put (*playBand, 106, 804, 1022, 124);
        put (helpLine, 8, 932, 1400, 26);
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
        const double ratio = (double) kW / (double) kH;
        double w = juce::jmin ((double) preferredWidth, maxW, maxH * ratio);
        w = juce::jmax (w, kW * 0.4);
        if (auto* c = getConstrainer())
        {
            c->setFixedAspectRatio (ratio);
            c->setSizeLimits ((int) (kW * 0.4), (int) (kH * 0.4), (int) juce::jmax (w, maxW), (int) juce::jmax (w / ratio, maxH));
        }
        setSize ((int) w, (int) std::lround (w / ratio));
    }

    void MCR7Editor::resized()
    {
        content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
        content.setBounds (0, 0, kW, kH);
    }

    void MCR7Editor::paint (juce::Graphics& g) { g.fillAll (Colours::panel); }

    void MCR7Editor::paintTop (juce::Graphics& g)
    {
        g.fillAll (Colours::panel);
        g.setColour (Colours::bgDeep);
        g.fillRect (0, 0, kW, 56);
        g.setColour (Colours::panelEdge);
        g.drawHorizontalLine (56, 0.0f, (float) kW);
        {
            juce::Path logo;   // le "A" ANKS
            logo.startNewSubPath (30.0f, 12.0f); logo.lineTo (46.0f, 44.0f); logo.lineTo (38.0f, 44.0f);
            logo.lineTo (30.0f, 28.0f); logo.lineTo (22.0f, 44.0f); logo.lineTo (14.0f, 44.0f); logo.closeSubPath();
            g.setColour (Colours::accent);
            g.fillPath (logo);
        }
        g.setColour (Colours::text);
        g.setFont (panelFont (14.0f, true));
        g.drawText ("ANKS", 54, 11, 60, 18, juce::Justification::centredLeft);
        g.drawText ("LABS", 54, 28, 60, 18, juce::Justification::centredLeft);
        g.setColour (Colours::accent);
        g.fillRect (104.0f, 13.0f, 3.0f, 32.0f);
        g.setColour (Colours::text);
        g.setFont (panelFont (30.0f, true));
        g.drawText ("RMC7", 118, 9, 100, 40, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.5f));
        g.drawText ("GROOVEBOX", 222, 13, 100, 16, juce::Justification::centredLeft);
        g.drawText ("v" + juce::String (versionString()), 222, 28, 100, 16, juce::Justification::centredLeft);
        g.drawText ("BPM", 500, 8, 34, 40, juce::Justification::centredRight);
        {
            float lv = 0.0f;
            for (auto& m : engine.meter) lv = juce::jmax (lv, m.load());
            lv = juce::jlimit (0.0f, 1.0f, lv * 1.6f);
            auto m = kMeter.toFloat().withSizeKeepingCentre ((float) kMeter.getWidth(), 10.0f);
            g.setColour (Colours::panelEdge);
            g.fillRect (m);
            g.setColour (lv > 0.95f ? Colours::accent : Colours::gold);
            g.fillRect (m.withWidth (m.getWidth() * lv));
        }
        {
            // messages de la machine ; au repos : le projet et la scene
            const bool msg = juce::Time::getMillisecondCounterHiRes() < msgUntil;
            drawBox (g, kMsg.toFloat(), juce::Colour (0xff17161a), msg ? Colours::gold : Colours::buttonEdge);
            auto r = kMsg.reduced (10, 3);
            const int cs = project.currentScene.load();
            g.setColour (msg ? Colours::gold : Colours::textDim);
            g.setFont (panelFont (11.0f, true));
            g.drawFittedText (msg ? msgTitle : juce::String ("PROJET") + (cs >= 0 ? "   .   SCENE " + two (cs + 1) : juce::String()), r.removeFromTop (14), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (Colours::text);
            g.setFont (panelFont (15.0f, true));
            g.drawFittedText (msg ? msgValue : project.name, r, juce::Justification::centredLeft, 1, 0.55f);
        }
        if (control.lockStep.load() >= 0)
        {
            g.setColour (Colours::gold);
            g.drawRoundedRectangle (kKnobRow.expanded (2).toFloat(), 5.0f, 2.0f);
        }
        drawBox (g, juce::Rectangle<float> (1134.0f, 804.0f, 458.0f, 124.0f), Colours::panelLight, Colours::panelEdge, 4.0f);
    }

    // ===================================================================== etat
    void MCR7Editor::popup (const juce::String& title, const juce::String& value, int ms)
    {
        msgTitle = title;
        msgValue = value;
        msgUntil = juce::Time::getMillisecondCounterHiRes() + juce::jmax (700, ms);
        content.repaint (kMsg);
    }

    juce::String MCR7Editor::typeName (int t) const
    {
        switch (project.tracks[(size_t) t].type.load())
        {
            case Choices::TrackDrum:    return "DRUM";
            case Choices::TrackLooper:  return "LOOPER";
            case Choices::TrackSampler: return "SAMPLER";
            default:                    return "TONE";
        }
    }

    juce::String MCR7Editor::soundName (int t)
    {
        auto& tr = track (t);
        switch (tr.type.load())
        {
            case Choices::TrackDrum:    return tr.kitName;
            case Choices::TrackSampler: return tr.smpName;
            case Choices::TrackLooper:  { auto* l = currentClip (t).loop.load(); return l != nullptr ? l->name : juce::String ("PAS DE BOUCLE"); }
            default:                    return tr.tone.name;
        }
    }

    void MCR7Editor::setView (View v)
    {
        // quitter l'onglet sans GARDER : le son d'origine revient
        if (v != view) cancelAllAuditions();
        view = v;
        showControlPanel (false);
        // le MIXER met les potards sur la piste ; en le quittant ils reviennent au bloc de son d'avant
        const bool onMix = control.pageId == "mix" || control.pageId == "gfx" || control.pageId == "master";
        if (v == View::Mixer) { if (! onMix) { soundPageId = control.pageId; control.pageId = "mix"; } }
        else if (onMix) control.pageId = soundPageId;
        refreshAll();
    }

    void MCR7Editor::showControlPanel (bool on)
    {
        if (! on) control.cancelLearn();
        controlPanel->setVisible (on);
        seqPage->setVisible (! on && view == View::Seq);
        soundPage->setVisible (! on && view == View::Sound);
        mixerPage->setVisible (! on && view == View::Mixer);
        filesPage->setVisible (! on && view == View::Files);
        refreshAll();
    }

    void MCR7Editor::setKPage (const juce::String& id)
    {
        if (control.pageId == id) return;
        for (auto& p : control.pages())
            if (p.id == id) { control.pageId = id; content.repaint(); refreshAll(); return; }
    }

    void MCR7Editor::selectTrack (int t) { control.selectTrack (t); refreshAll(); }

    void MCR7Editor::setTrackType (int t, int nt)
    {
        nt = juce::jlimit (0, 3, nt);
        if (nt == track (t).type.load() || ! Project::trackTypeAllowed (t, nt)) return;
        cancelAllAuditions();
        UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
        track (t).type.store (nt);
        if (nt == Choices::TrackDrum && ! track (t).insts[0].hasSound()) project.loadDefaultKit (t);
        popup ("PISTE " + juce::String (t + 1), typeName (t), 1000);
        refreshAll();
    }

    void MCR7Editor::showTrackTypeMenu (int t)
    {
        juce::PopupMenu pm;
        pm.addSectionHeader ("PISTE " + juce::String (t + 1) + " : TYPE");
        static const char* names[] = { "TONE (synthe)", "DRUM (batterie)", "LOOPER (boucles)", "SAMPLER (un sample au clavier)" };
        const int cur = track (t).type.load();
        for (int ty : { (int) Choices::TrackTone, (int) Choices::TrackDrum, (int) Choices::TrackLooper, (int) Choices::TrackSampler })
            if (Project::trackTypeAllowed (t, ty)) pm.addItem (ty + 1, names[ty], true, ty == cur);
        if (t < 3) pm.addItem (99, t == 0 ? "(la piste 1 est toujours DRUM)" : "(les pistes 2 et 3 sont toujours TONE)", false, false);
        pm.addSeparator();
        const juce::String id = "act.track." + juce::String (t);
        pm.addItem (50, "Choisir cette piste avec le controleur...");
        pm.showMenuAsync ({}, [this, t, id] (int r)
        {
            if (r == 50) control.beginLearn (id);
            else if (r > 0) setTrackType (t, r - 1);
        });
    }

    // ===================================================================== menus du clic droit
    juce::String MCR7Editor::targetName (const juce::String& target)
    {
        if (target.startsWith ("k.")) return "Potard K" + juce::String (target.substring (2).getIntValue() + 1);
        for (auto& a : actionNames) if (target == a.id) return a.name;
        const int n = target.fromLastOccurrenceOf (".", false, false).getIntValue();
        if (target.startsWith ("act.track."))   return "Choisir la piste " + juce::String (n + 1);
        if (target.startsWith ("act.mute."))    return "MUTE piste " + juce::String (n + 1);
        if (target.startsWith ("act.solo."))    return "SOLO piste " + juce::String (n + 1);
        if (target.startsWith ("act.clip."))    return "Clip " + juce::String (n + 1) + " de la piste choisie";
        if (target.startsWith ("act.scene."))   return "Scene " + juce::String (n + 1);
        if (target.startsWith ("act.scatter.")) return "Scatter " + juce::String (scatterTypeNames[juce::jlimit (0, kNumScatterTypes - 1, n)]);
        const auto r = ControlSurface::fromId (target);
        juce::String where;
        switch (r.scope)
        {
            case ParamRef::Trk:   where = r.sub >= 0 ? "Piste " + juce::String (r.sub + 1) : juce::String ("Piste choisie"); break;
            case ParamRef::Tone:  where = "Son choisi"; break;
            case ParamRef::Part:  where = "Partiel choisi"; break;
            case ParamRef::Drum:  where = "Pad choisi"; break;
            case ParamRef::Layer: where = "Couche choisie"; break;
            case ParamRef::Smp:   where = "Sampler"; break;
            case ParamRef::Clp:   where = "Clip"; break;
            case ParamRef::Fx:    return "Effet de la piste : reglage " + juce::String (r.idx + 1);
            case ParamRef::FxType:return "Effet de la piste : type";
            case ParamRef::GFx:   return "Effet general : reglage " + juce::String (r.idx + 1);
            case ParamRef::GFxType: return "Effet general : type";
            case ParamRef::GFxOn: return "Effet general : marche";
            case ParamRef::Glob:  where = "General"; break;
            default: return target;
        }
        ParamDef d;
        return where + " : " + (control.describe (r, d) ? juce::String (d.name) : target);
    }

    void MCR7Editor::showActionMenu (const juce::String& id, const juce::String& name)
    {
        juce::PopupMenu pm;
        pm.addSectionHeader (name);
        auto* m = control.mappingFor (id);
        pm.addItem (1, "Assigner au controleur...");
        pm.addItem (2, m != nullptr ? "Oublier  (" + ControlSurface::describeSource (*m) + ")" : juce::String ("Oublier la commande"), m != nullptr);
        pm.showMenuAsync ({}, [this, id, name] (int r)
        {
            if (r == 1) { control.beginLearn (id); popup ("CONTROLEUR", "appuie sur la commande pour " + name, 6000); }
            else if (r == 2) control.forget (id);
        });
    }

    void MCR7Editor::showParamMenu (const ParamRef& r, const juce::String& name, const juce::String& target)
    {
        ParamDef d;
        const bool ok = control.describe (r, d);
        juce::PopupMenu pm;
        pm.addSectionHeader (ok ? name + "   " + control.text (r) : name);
        auto* m = control.mappingFor (target);
        const bool isK = target.startsWith ("k.");
        pm.addItem (1, isK ? "Assigner ce potard K au controleur..." : "Assigner au controleur...");
        if (m != nullptr)
        {
            pm.addItem (2, "Oublier  (" + ControlSurface::describeSource (*m) + ")");
            if (! m->note) pm.addItem (3, "Potard sans fin (relatif)", true, m->relative);
        }
        if (ok)
        {
            pm.addSeparator();
            pm.addItem (4, "Valeur d'origine  (" + control.format (r, d.def) + ")");
            int k, p, i;
            if (control.motionTarget (r, k, p, i))
            {
                juce::PopupMenu mv;
                static const char* shapes[] = { "Vague", "Triangle", "Montee", "Descente", "Carre", "Hasard" };
                static const char* lens[] = { "sur tout le clip", "sur 16 pas", "sur 8 pas", "sur 4 pas" };
                for (int s = 0; s < 6; ++s)
                {
                    juce::PopupMenu sub;
                    for (int l = 0; l < 4; ++l) sub.addItem (100 + s * 10 + l, lens[l]);
                    mv.addSubMenu (shapes[s], sub);
                }
                pm.addSubMenu ("Dessiner un mouvement", mv);
                pm.addItem (5, "Effacer le mouvement", control.hasMotion (r));
                if (control.lockStep.load() >= 0) pm.addItem (6, "Retirer le LOCK de ce pas", control.shown (r) != control.get (r));
            }
        }
        pm.showMenuAsync ({}, [this, r, name, target] (int x)
        {
            const int t = selTrack();
            if (x == 1) { control.beginLearn (target); popup ("CONTROLEUR", "bouge la commande pour " + name, 6000); }
            else if (x == 2) control.forget (target);
            else if (x == 3) { for (auto& mp : control.maps) if (mp.target == target) mp.relative = ! mp.relative; control.changed(); }
            else if (x == 4) control.reset (r);
            else if (x == 5) { pushUndo (t); control.motionClear (r); }
            else if (x == 6)
            {
                int k, p, i;
                pushUndo (t);
                if (control.motionTarget (r, k, p, i))
                    if (auto* l = ControlSurface::findLock (currentClip (t), k, p, i, false)) clearLock (*l, control.lockStep.load());
            }
            else if (x >= 100)
            {
                const int L = clipLength (t);
                const int lens[] = { L, 16, 8, 4 };
                pushUndo (t);
                const bool done = control.motionShape (r, (x - 100) / 10, juce::jmax (1, lens[(x - 100) % 10]));
                popup ("MOUVEMENT", done ? name + " : ecrit sur le clip" : juce::String ("plus de place : 16 par clip"), 1200);
            }
            refreshAll();
        });
    }

    void MCR7Editor::showProjectMenu()
    {
        juce::PopupMenu pm;
        pm.addSectionHeader (project.name);
        pm.addItem (1, "Nouveau projet");
        pm.addItem (2, "Ouvrir...");
        pm.addItem (3, "Sauver");
        pm.addItem (4, "Sauver sous...");
        pm.addItem (5, "Renommer...");
        pm.addSeparator();
        pm.addItem (6, "Ouvrir le dossier RMC7");
        pm.addItem (7, "Couper toutes les notes");
        pm.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&btnProject), [this] (int r)
        {
            if (r == 1) newProject();
            else if (r == 2) loadProject();
            else if (r == 3) saveProject();
            else if (r == 4) saveProjectAs();
            else if (r == 5) renameProject();
            else if (r == 6) MCR7Processor::workFolder().revealToUser();
            else if (r == 7) { UiEvent e; e.kind = UiEvent::Panic; engine.push (e); popup ("SON", "tout est coupe"); }
        });
    }

    void MCR7Editor::newProject()
    {
        juce::Component::SafePointer<MCR7Editor> safe (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Nouveau projet",
                                            "Le projet actuel sera efface de la machine (le fichier deja sauve reste sur le disque).", "Nouveau", "Annuler", this,
                                            juce::ModalCallbackFunction::create ([safe] (int r)
        {
            if (r == 0 || safe == nullptr) return;
            UiEvent e; e.kind = UiEvent::Panic; safe->engine.push (e);
            safe->project.reset();
            safe->lastProjectFile = juce::File();
            ++safe->proc.projectGeneration;
        }));
    }

    void MCR7Editor::saveProject()
    {
        if (lastProjectFile.existsAsFile())
            popup ("SAUVER", project.saveToFile (lastProjectFile) ? lastProjectFile.getFileName() : juce::String ("ECHEC"), 1300);
        else saveProjectAs();
    }

    // ===================================================================== jeu
    void MCR7Editor::playNote (int note, int vel, bool on)
    {
        UiEvent e;
        e.kind = on ? UiEvent::NoteOn : UiEvent::NoteOff;
        e.track = (int8_t) selTrack();
        e.a = (int16_t) note;
        e.b = (int16_t) vel;
        engine.push (e);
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

    bool MCR7Editor::keyPressed (const juce::KeyPress& k)
    {
        const int code = k.getKeyCode();
        const auto mods = k.getModifiers();
        if (k == juce::KeyPress::spaceKey) { btnPlay.onClick(); return true; }
        if (k == juce::KeyPress::escapeKey)
        {
            if (control.learning()) control.cancelLearn();
            else if (controlPanel->isVisible()) showControlPanel (false);
            else if (lockMode) toggleLocks();
            else cancelAllAuditions();
            return true;
        }
        if (mods.isCommandDown())
        {
            if (code == 'Z' || code == 'z') { if (mods.isShiftDown()) redo(); else undo(); return true; }
            if (code == 'Y' || code == 'y') { redo(); return true; }
            if (code == 'C' || code == 'c') { editAction (0); return true; }
            if (code == 'V' || code == 'v') { editAction (1); return true; }
            if (code == 'S' || code == 's') { saveProject(); return true; }
            if (code == 'O' || code == 'o') { loadProject(); return true; }
            return false;
        }
        if (code >= '1' && code < '1' + kNumTracks) { selectTrack (code - '1'); return true; }
        for (int i = 0; i < 4; ++i) if (code == juce::KeyPress::F1Key + i) { setView ((View) i); return true; }
        if (code == juce::KeyPress::returnKey) { commitAudition(); return true; }
        const int dx = code == juce::KeyPress::leftKey ? -1 : code == juce::KeyPress::rightKey ? 1 : 0;
        const int dy = code == juce::KeyPress::upKey ? -1 : code == juce::KeyPress::downKey ? 1 : 0;

        if (view == View::Seq)
        {
            const int t = selTrack();
            if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { editAction (2); return true; }
            if (isLooper (t) || (dx == 0 && dy == 0)) return false;
            const int L = juce::jmax (1, clipLength (t));
            if (dx != 0) { gridStep = gridStep < 0 ? 0 : (gridStep + dx + L) % L; page = gridStep / kStepsPerPage; }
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
            refreshAll();
            return true;
        }
        if (view == View::Sound || view == View::Files)
        {
            // haut/bas = son precedent / suivant (on l'ecoute), gauche/droite = banque
            if (dy != 0) { browserStep (1, dy); return true; }
            if (dx != 0 && view == View::Files) { browserStep (0, dx); return true; }
            if (code == juce::KeyPress::pageUpKey)   { browserStep (2, -1); return true; }
            if (code == juce::KeyPress::pageDownKey) { browserStep (2, 1);  return true; }
        }
        return false;
    }

    // ===================================================================== mise a jour
    void MCR7Editor::buildPlayDials()
    {
        const int type = track (selTrack()).type.load();
        const int kind = type == Choices::TrackTone || type == Choices::TrackSampler ? 1 : 2;
        if (kind == playDialsType) return;
        playDialsType = kind;
        playDials.clear();
        using R = ParamRef;
        std::vector<KSlot> s;
        if (kind == 1)
            s = { { { R::Trk, TrackP::ArpSw }, "ARPEGE" }, { { R::Trk, TrackP::ArpStyle }, "SENS" }, { { R::Trk, TrackP::ArpRate }, "VITESSE" }, { { R::Trk, TrackP::ArpOct }, "OCTAVES" }, { { R::Trk, TrackP::ArpGate }, "DUREE" },
                  { { R::Glob, GlobalP::PadVelo }, "VELOCITE" }, { { R::Trk, TrackP::ChordSw }, "ACCORD" }, { { R::Trk, TrackP::ChordType }, "TYPE" }, { { R::Trk, TrackP::ChordInv }, "RENVERS." }, { { R::Glob, GlobalP::NoteTranspose }, "TRANSPOSE" },
                  { { R::Glob, GlobalP::InputQtz }, "QUANTIZE" }, { { R::Glob, GlobalP::ScatterDepth }, "SCATTER" } };
        else
            s = { { { R::Glob, GlobalP::PadVelo }, "VELOCITE" }, { { R::Glob, GlobalP::InputQtz }, "QUANTIZE" }, { { R::Glob, GlobalP::ScatterDepth }, "SCATTER" } };
        const int cols = kind == 1 ? 6 : 3, w = 448 / 6;
        for (int i = 0; i < (int) s.size(); ++i)
        {
            auto* d = playDials.add (new ParamDial (*this, s[(size_t) i]));
            d->accent = Colours::gold;
            d->setTooltip ("Glisser haut/bas ou molette = regler   clic droit = controleur");
            d->setBounds (kind == 1 ? juce::Rectangle<int> (1139 + (i % cols) * w, 806 + (i / cols) * 60, w - 2, 60)
                                    : juce::Rectangle<int> (1139 + i * 100, 826, 96, 76));
            content.addAndMakeVisible (d);
        }
    }

    void MCR7Editor::updateChips()
    {
        auto pages = control.pages();
        bool same = pages.size() == chipPages.size();
        for (size_t i = 0; same && i < pages.size(); ++i) same = pages[i].id == chipPages[i].id && pages[i].title == chipPages[i].title;
        bool found = false;
        for (auto& p : pages) found = found || p.id == control.pageId;
        if (! found) control.pageId = pages.front().id;
        if (! same)
        {
            chips.clear();
            const int w = juce::jmin (150, 1584 / (int) pages.size());
            for (size_t i = 0; i < pages.size(); ++i)
            {
                auto* b = chips.add (new PanelButton (pages[i].title));
                b->fontSize = 12.0f;
                b->setTooltip ("Les 8 potards reglent : " + pages[i].title + ". Cliquer sur un bloc de l'ecran fait pareil.");
                const auto id = pages[i].id;
                b->onClick = [this, id] { setKPage (id); };
                b->setBounds (8 + (int) i * w, 674, w - 4, 24);
                content.addAndMakeVisible (b);
            }
        }
        for (size_t i = 0; i < pages.size(); ++i) chips[(int) i]->setState (pages[i].id == control.pageId);
        KPage cur = pages.front();
        for (auto& p : pages) if (p.id == control.pageId) cur = p;
        for (int k = 0; k < 8; ++k)
        {
            ParamDef d;
            kSlots[(size_t) k] = k < (int) cur.slots.size() && control.describe (cur.slots[(size_t) k].ref, d) ? cur.slots[(size_t) k] : KSlot {};
        }
        chipPages = std::move (pages);
    }

    void MCR7Editor::refreshAll()
    {
        const int t = selTrack();
        if (t != lastTrack)
        {
            // autre piste : le son ecoute sans etre garde revient a l'original
            playBand->release();
            cancelAllAuditions();
            lastTrack = t;
            gridStep = -1;
            page = 0;
        }
        page = juce::jlimit (0, numPages (t) - 1, page);
        const int before = control.lockStep.load();
        const int ls = lockMode && gridStep >= 0 && ! isLooper (t) ? gridStep : -1;
        control.lockStep.store (ls);
        if ((ls >= 0) != (before >= 0)) content.repaint (kKnobRow.expanded (6));

        bindStepKnobs();
        updateChips();
        buildPlayDials();
        if (seqPage->isVisible()) seqPage->refresh();
        if (soundPage->isVisible()) soundPage->refresh();
        if (mixerPage->isVisible()) mixerPage->refresh();
        if (filesPage->isVisible()) filesPage->refresh();
        if (controlPanel->isVisible()) controlPanel->refresh();
        for (auto* d : kDials) d->refresh();
        for (auto* d : chainDials) d->refresh();
        for (auto* d : playDials) d->refresh();

        const bool cp = controlPanel->isVisible();
        for (int i = 0; i < 4; ++i) tabs[(size_t) i].setState (! cp && (int) view == i);
        const int ls2 = engine.loopState.load();
        btnRec.setState (engine.recArmed.load() || ls2 == MachineEngine::LoopArmed || ls2 == MachineEngine::LoopRecording, ls2 == MachineEngine::LoopArmed);
        btnPlay.setState (engine.playing.load());
        btnScatter.setState (playBand->scatter || project.scatterOn.load(), project.scatterOn.load());
        btnPlayMode.setState (! playBand->scatter);
        btnControl.setState (cp || control.learning(), control.learning());
        for (auto* b : { &btnStop, &btnPlay, &btnRec, &btnTap })
        {
            const bool mp = control.mappingFor (b->actionId) != nullptr, ln = control.learnTarget == b->actionId;
            if (mp != b->mapped || ln || ln != b->learning) { b->mapped = mp; b->learning = ln; b->repaint(); }
        }
    }

    void MCR7Editor::timerCallback()
    {
        if (proc.projectGeneration.load() != lastGeneration)
        {
            lastGeneration = proc.projectGeneration.load();
            for (auto& a : audition) a = {};
            undoStack.clear();
            redoStack.clear();
            for (int t = 0; t < kNumTracks; ++t) soundClipShown[(size_t) t] = track (t).currentClip.load();
            brBanksType = -1;
            gridStep = -1;
            page = 0;
        }
        if (++blinkCounter >= 8) { blinkCounter = 0; PanelButton::blinkPhase = ! PanelButton::blinkPhase; }
        if (engine.loopState.load() == MachineEngine::LoopDone) finishLoopRecording();
        syncClipSoundNames();
        refreshAll();
        refreshHelp();
        for (auto* s : strips) s->repaint();
        clipGrid->repaint();
        sceneGrid->repaint();
        bpmBox->repaint();
        playBand->repaint();
        content.repaint (kMsg);
        content.repaint (kMeter);
    }

    void MCR7Editor::refreshHelp()
    {
        // ligne d'aide : ce que fait l'element sous la souris
        juce::String txt;
        if (control.learnTarget.isNotEmpty()) txt = "CONTROLEUR : bouge ou appuie sur la commande pour " + targetName (control.learnTarget) + "   (Echap = annuler)";
        else if (control.learnK >= 0) txt = "CONTROLEUR : tourne le potard K" + juce::String (control.learnK + 1) + "   (Echap = annuler)";
        else if (auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
            for (auto* p = c; p != nullptr && p != this; p = p->getParentComponent())
            {
                if (auto* tc = dynamic_cast<juce::TooltipClient*> (p)) txt = tc->getTooltip();
                if (txt.isNotEmpty()) break;
            }
        if (txt.isEmpty()) txt = "Espace = lecture   1-6 = piste   F1-F4 = onglets   Ctrl+Z = annuler   clic droit sur un potard = controleur, mouvement";
        if (helpLine.getText() != txt) helpLine.setText (txt, juce::dontSendNotification);
    }
}
