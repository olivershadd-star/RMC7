// Captures d'ecran de l'interface (test de developpement, sous Xvfb)
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include "UI/Pages.h"

using namespace mcr7;

static ui::PanelButton* findButton (juce::Component& root, const juce::String& label)
{
    for (auto* c : root.getChildren())
    {
        if (auto* b = dynamic_cast<ui::PanelButton*> (c))
            if (b->label == label) return b;
        if (auto* r = findButton (*c, label)) return r;
    }
    return nullptr;
}

static void click (juce::Component& ed, const juce::String& label)
{
    if (auto* b = findButton (ed, label)) b->onClick();
    else std::printf ("bouton introuvable : %s\n", label.toRawUTF8());
}

static void snap (juce::AudioProcessorEditor& ed, const juce::String& name)
{
    // laisse passer quelques rafraichissements
    for (int i = 0; i < 6; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    ed.setSize (1460, (int) std::lround (1460.0 * ed.getHeight() / ed.getWidth()));
    auto img = ed.createComponentSnapshot (ed.getLocalBounds());
    juce::File f ("/tmp/snap_" + name + ".png");
    f.deleteFile();
    juce::FileOutputStream out (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);
    std::printf ("capture %s\n", f.getFullPathName().toRawUTF8());
}

static void key (juce::Component& ed, int code, juce::ModifierKeys m = {})
{
    ed.keyPressed (juce::KeyPress (code, m, 0));
}

// envoie un vrai geste de souris au composant (appui, glisse, relache)
static void gesture (juce::Component& c, juce::Point<float> a, juce::Point<float> b, bool right = false)
{
    juce::Component::SafePointer<juce::Component> safe (&c);
    const juce::ModifierKeys down (right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
    const auto src = juce::Desktop::getInstance().getMainMouseSource();
    const auto now = juce::Time::getCurrentTime();
    auto ev = [&] (juce::Point<float> p, juce::ModifierKeys m, bool dragged)
    { return juce::MouseEvent (src, p, m, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, a, now, 1, dragged); };
    juce::ModifierKeys::currentModifiers = down;
    c.mouseDown (ev (a, down, false));
    for (int i = 1; i <= 4 && safe != nullptr; ++i) c.mouseDrag (ev (a + (b - a) * ((float) i / 4.0f), down, true));
    juce::ModifierKeys::currentModifiers = {};
    if (safe != nullptr) c.mouseUp (ev (b, down, true));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    MCR7Processor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    auto& pj = proc.getProject();
    auto& ct = proc.getControl();
    auto* me = dynamic_cast<ui::MCR7Editor*> (ed.get());
    using V = ui::MCR7Editor::View;

    // ---- piste 1 : un rythme
    {
        auto& c = pj.tracks[0].clips[0];
        for (int s : { 0, 4, 8, 12 }) c.drum[(size_t) s][8].vel.store (118);
        for (int s : { 4, 12 }) c.drum[(size_t) s][9].vel.store (100);
        for (int s = 2; s < 16; s += 4) c.drum[(size_t) s][2].vel.store (80);
        c.drum[14][2].vel.store (70); c.drum[14][2].sub.store (3);
        c.drum[6][8].vel.store (90); c.drum[6][8].mte.store (50);
        c.drum[15][9].vel.store (80); c.drum[15][9].cond.store (1);
        for (int s : { 0, 3, 6, 10, 13 }) c.drum[(size_t) s][0].vel.store (100);
    }
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    UiEvent play; play.kind = UiEvent::Play; proc.getEngine().push (play);
    for (int i = 0; i < 60; ++i) proc.processBlock (buf, midi);
    snap (*ed, "1_sequence_drum");

    // ---- un pas choisi (fleches), puis un LOCK
    key (*ed, juce::KeyPress::rightKey);
    for (int i = 0; i < 6; ++i) key (*ed, juce::KeyPress::rightKey);   // pas 7
    for (int i = 0; i < 8; ++i) key (*ed, juce::KeyPress::downKey);    // pad 9 (kick)
    snap (*ed, "2_pas_choisi");
    {
        // LOCK du Drive du kick sur le pas 7 (le moteur doit le prendre, puis revenir)
        auto& lane = pj.tracks[0].clips[0].motion[0];
        lane.clear(); lane.param.store (DrumP::Drive); lane.inst.store (8); lane.lock.store (true); lane.kind.store (Motion::DrumInst);
        lane.v[6].store (90);
        snap (*ed, "3_lock");
    }

    // ---- piste 2 : piano roll
    key (*ed, '2');
    {
        auto& c = pj.tracks[1].clips[0];
        const int notes[] = { 48, 48, 51, 48, 55, 48, 53, 51 };
        for (int i = 0; i < 8; ++i)
        {
            auto& st = c.tone[(size_t) (i * 2)];
            st.clear();
            st.note[0].store ((int8_t) notes[i]);
            st.vel[0].store ((uint8_t) (80 + i * 5));
            st.len[0].store ((uint8_t) (i == 4 ? 12 : 4));
        }
        c.tone[6].prob.store (60);
        c.tone[10].sub.store (3);
        c.tone[14].slide.store (1);
    }
    for (int i = 0; i < 60; ++i) proc.processBlock (buf, midi);
    key (*ed, juce::KeyPress::rightKey);
    snap (*ed, "4_sequence_tone");

    // ---- SON d'un synthe, page par page
    me->setView (V::Sound);
    snap (*ed, "5_son_synthe");
    me->setKPage ("filter");
    ct.lfoTab.store (2); ct.voiceTab.store (3);
    pj.tracks[1].tone.setP (0, PartialP::OscType, Choices::OscWT);
    for (int i = 0; i < 16; ++i) pj.tracks[1].tone.setP (0, PartialP::S1V0 + i, (i * 37) % 100 - 50);
    snap (*ed, "6_son_synthe_filtre");
    ct.lfoTab.store (0); ct.voiceTab.store (0);
    key (*ed, '1');
    snap (*ed, "7_son_batterie");
    me->setTrackType (3, Choices::TrackSampler);
    key (*ed, '4');
    snap (*ed, "8_son_sampler");
    me->setTrackType (3, Choices::TrackLooper);
    snap (*ed, "9_son_looper");
    key (*ed, '2');
    me->setView (V::Mixer);
    snap (*ed, "10_mixer");
    me->setView (V::Files);
    snap (*ed, "11_fichiers");
    {
        // ecoute : le son change tout de suite, changer de page sans GARDER remet l'original, 2e clic garde
        auto& tone = pj.tracks[1].tone;
        const juce::String before = tone.name;
        me->browserLoad (1, 2);
        const juce::String heard = tone.name;
        me->setView (V::Seq);
        const juce::String back = tone.name;
        me->setView (V::Files);
        me->browserLoad (1, 4);
        const juce::String kept = tone.name;
        snap (*ed, "12_ecoute");
        me->commitAudition();
        me->setView (V::Seq);
        const bool okA = heard != before && back == before && kept != before && tone.name == kept;
        // regler un potard pendant l'ecoute = garder le son
        me->browserLoad (2, 1);
        const juce::String h2 = tone.name;
        ct.setUser ({ ParamRef::Tone, ToneP::CutoffOfs }, 12);
        me->setView (V::Mixer);
        const bool okB = tone.name == h2;
        std::printf ("ecoute : %s, reglage pendant l'ecoute : %s\n", okA ? "OK" : "ECHEC", okB ? "OK" : "ECHEC");
    }

    // ---- CONTROLEUR : apprentissage de K1-K8, reprise sans saut, relatif, LOCK du pas
    {
        ct.file = juce::File ("/tmp/controleur_test.xml");
        ct.forgetAll();
        auto cc = [&] (int num, int val, int chan = 1)
        { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::controllerEvent (chan, num, val), 0); proc.processBlock (buf, m); ct.pump(); };
        me->showControlPanel (true);
        ct.beginLearnK();
        for (int k = 0; k < 8; ++k) { cc (70 + k, 60); cc (70 + k, 62); cc (70 + k, 64); if (k == 2) snap (*ed, "13_apprentissage"); }
        const bool okL = ct.maps.size() == 8 && ! ct.learning() && ct.mappingFor ("k.7") != nullptr && ct.mappingFor ("k.7")->num == 77;
        snap (*ed, "14_controleur");
        me->setView (V::Sound);
        me->setKPage ("filter");
        auto& tn = pj.tracks[1].tone;
        ct.selPartial.store (0);
        tn.setP (0, PartialP::Cutoff, 900);
        cc (70, 10); cc (70, 12);                                   // potard en bas, reglage en haut : ne saute pas
        const bool okP1 = tn.getP (0, PartialP::Cutoff) == 900 && ct.kGhost[0] >= 0.0f;
        snap (*ed, "15_reprise");
        cc (70, 60); cc (70, 100); cc (70, 118);                    // il passe sur la valeur : il prend la main
        const int got = tn.getP (0, PartialP::Cutoff);
        const bool okP2 = got > 930 && ct.kGhost[0] < 0.0f;
        me->setKPage ("aenv");
        const int a0 = tn.getP (0, PartialP::AenvT1);
        cc (70, 119);                                               // autre page : de nouveau pas de saut
        const bool okP3 = tn.getP (0, PartialP::AenvT1) == a0;
        for (auto& m : ct.maps) if (m.target == "k.1") m.relative = true;
        me->setKPage ("filter");
        tn.setP (0, PartialP::Reso, 500);
        cc (71, 1); cc (71, 3); cc (71, 127);
        const bool okR = tn.getP (0, PartialP::Reso) > 500 && tn.getP (0, PartialP::Reso) < 560;
        // une commande sur un bouton, une autre sur un reglage fixe du MIXER
        ct.beginLearn ("act.mute.0"); cc (20, 127);
        ct.beginLearn ("trk.2.level"); cc (21, 5);
        pj.tracks[2].mix.set (trackDefs, TrackP::Level, 60);
        cc (21, 40); cc (21, 90);
        const bool okM = pj.tracks[2].mix.get (TrackP::Level) > 80;
        // LOCK : le potard n'agit que sur le pas choisi
        me->setView (V::Seq);
        me->gridStep = 4;
        me->toggleLocks();
        me->setKPage ("filter");
        const int base = tn.getP (0, PartialP::Cutoff);
        ct.setUser ({ ParamRef::Part, PartialP::Cutoff }, 200);
        const bool okK = tn.getP (0, PartialP::Cutoff) == base && ct.shown ({ ParamRef::Part, PartialP::Cutoff }) == 200;
        snap (*ed, "16_locks");
        me->toggleLocks();
        const bool okK2 = ct.shown ({ ParamRef::Part, PartialP::Cutoff }) == base;
        // un LOCK qui joue ne fait pas lacher le potard, et le geste n'est pas perdu
        bool okG = true;
        {
            tn.setP (0, PartialP::Cutoff, 500);
            for (int v = 55; v < 70; ++v) cc (70, v);
            for (int n = 0; n < 200; ++n) { cc (70, 70 + (n % 20)); if (ct.kGhost[0] >= 0.0f) okG = false; }
            cc (70, 100);
            for (int n = 0; n < 40; ++n) proc.processBlock (buf, midi);
            okG = okG && std::abs (ct.get ({ ParamRef::Part, PartialP::Cutoff }) - 806) < 4;
            std::printf ("potard pendant un LOCK : %s\n", okG ? "OK" : "ECHEC");
        }
        // les assignations se relisent
        ct.load();
        const bool okF = ct.maps.size() == 10;
        std::printf ("controleur : apprentissage %d, pas de saut %d, reprise %d (%d), changement de page %d, relatif %d, mixer %d, lock %d %d, fichier %d : %s\n",
                     okL, okP1, okP2, got, okP3, okR, okM, okK, okK2, okF, okL && okP1 && okP2 && okP3 && okR && okM && okK && okK2 && okF ? "OK" : "ECHEC");
        ct.loadProfileMidiMix();
        int bad = 0;
        for (auto& m : ct.maps) if (! m.target.startsWith ("act.") && ! m.target.startsWith ("k."))
        { ParamDef d; if (! ct.describe (ControlSurface::fromId (m.target), d) && ! m.target.startsWith ("gfx.")) { ++bad; std::printf ("cible inconnue %s\n", m.target.toRawUTF8()); } }
        std::printf ("profil MIDImix : %d commandes, %d inconnues : %s\n", (int) ct.maps.size(), bad, bad == 0 ? "OK" : "ECHEC");
        me->showControlPanel (true);
        snap (*ed, "17_midimix");
        me->showControlPanel (false);
        ct.forgetAll();
    }

    // ---- toutes les pages de potards ont des reglages valables, sur tous les types de piste
    {
        int empty = 0, total = 0;
        for (int ty : { (int) Choices::TrackTone, (int) Choices::TrackDrum, (int) Choices::TrackSampler, (int) Choices::TrackLooper })
        {
            me->selectTrack (ty == Choices::TrackDrum ? 0 : ty == Choices::TrackTone ? 1 : 3);
            if (ty != Choices::TrackDrum && ty != Choices::TrackTone) me->setTrackType (3, ty);
            for (auto& pg : ct.pages())
                for (auto& s : pg.slots) { ParamDef d; ++total; if (! ct.describe (s.ref, d)) { ++empty; std::printf ("page %s : %s invalide\n", pg.id.toRawUTF8(), s.label.toRawUTF8()); }
                                           else if (ControlSurface::fromId (ct.toId (s.ref)) != s.ref) { ++empty; std::printf ("identifiant : %s\n", ct.toId (s.ref).toRawUTF8()); } }
        }
        std::printf ("pages de potards : %d reglages, %d faux : %s\n", total, empty, empty == 0 ? "OK" : "ECHEC");
    }

    // ---- EDITION : copier la ligne du kick, decaler, annuler
    {
        me->selectTrack (0);
        me->setView (V::Seq);
        me->engine.selectedInst[0].store (8);
        auto& c = pj.tracks[0].clips[0];
        const int before0 = c.drum[0][8].vel.load();
        me->editScope = 1;
        me->editAction (5);
        const int after1 = c.drum[1][8].vel.load();
        key (*ed, 'Z', juce::ModifierKeys::commandModifier);
        const int back0 = c.drum[0][8].vel.load();
        std::printf ("edition : %s\n", (before0 > 0 && after1 == before0 && back0 == before0) ? "OK" : "ECHEC");
        // ecriture pas a pas : REC a l'arret
        UiEvent st; st.kind = UiEvent::Stop; proc.getEngine().push (st);
        for (int i = 0; i < 4; ++i) proc.processBlock (buf, midi);
        me->selectTrack (2);
        proc.getEngine().recArmed.store (true);
        me->gridStep = 0;
        me->stepEnter (40, 100); me->stepEnter (43, 100);
        const auto& tc = pj.tracks[2].clips[0];
        std::printf ("pas a pas : %s\n", tc.tone[0].note[0].load() == 40 && tc.tone[1].note[0].load() == 43 && me->gridStep == 2 ? "OK" : "ECHEC");
        proc.getEngine().recArmed.store (false);
    }
    // ---- SOURIS : un potard tire vers le haut monte, une enveloppe se dessine
    {
        me->selectTrack (1);
        me->setView (V::Sound);
        std::vector<juce::Component*> all;
        std::function<void (juce::Component&)> walk = [&] (juce::Component& c) { for (auto* ch : c.getChildren()) if (ch->isVisible()) { all.push_back (ch); walk (*ch); } };
        walk (*ed);
        auto& tn = pj.tracks[1].tone;
        const int before = tn.getP (0, PartialP::AenvT1) + tn.getP (0, PartialP::AenvT2) + tn.getP (0, PartialP::AenvL2);
        int graphs = 0;
        for (auto* c : all) if (auto* eg = dynamic_cast<ui::EnvGraph*> (c)) { ++graphs; gesture (*eg, { 12.0f, 12.0f }, { 60.0f, 60.0f }); }
        const bool okE = graphs == 3 && before != tn.getP (0, PartialP::AenvT1) + tn.getP (0, PartialP::AenvT2) + tn.getP (0, PartialP::AenvL2);
        me->setKPage ("filter");
        tn.setP (0, PartialP::Cutoff, 300);
        int kd = 0;
        for (auto* c : all) if (auto* d = dynamic_cast<ui::ParamDial*> (c)) if (d->look == ui::Dial::Look::Big && kd++ == 0) gesture (*d, { 40.0f, 60.0f }, { 40.0f, 10.0f });
        const bool okD = tn.getP (0, PartialP::Cutoff) > 500;
        std::printf ("souris : enveloppe %d, potard %d : %s\n", okE, okD, okE && okD ? "OK" : "ECHEC");
    }
    click (*ed, "SCATTER");
    snap (*ed, "18_scatter");
    // ---- clics au hasard partout : rien ne doit planter (sans les boutons qui ouvrent une fenetre de fichiers)
    {
        juce::Random rng (11);
        int n = 0;
        for (int i = 0; i < 6000; ++i)
        {
            if (i % 60 == 0) { me->setView ((V) rng.nextInt (4)); if (rng.nextInt (6) == 0) me->showControlPanel (true); }
            if (i % 150 == 0) me->setTrackType (3 + rng.nextInt (3), rng.nextInt (4));
            const juce::Point<int> p (rng.nextInt (ed->getWidth()), rng.nextInt (ed->getHeight()));
            auto* c = ed->getComponentAt (p);
            if (c == nullptr || c == ed.get()) continue;
            if (auto* b = dynamic_cast<ui::PanelButton*> (c))
            {
                bool skip = false;
                for (auto* w : { "OUVRIR", "CHARGER", "SAUVER", "ENREGISTRER", "DOSSIER", "PROJET", "GENERER" }) skip = skip || b->label.contains (w);
                if (skip) continue;
            }
            const auto lp = c->getLocalPoint (ed.get(), p).toFloat();
            gesture (*c, lp, lp + juce::Point<float> ((float) (rng.nextInt (80) - 40), (float) (rng.nextBool() ? 14 + rng.nextInt (30) : -14 - rng.nextInt (30))));   // assez loin pour ne pas ouvrir de liste (pas de gestionnaire de fenetres ici)
            ++n;
            for (int k = 0; k < 2; ++k) { juce::MidiBuffer m; if (rng.nextInt (3) == 0) m.addEvent (juce::MidiMessage::controllerEvent (1, rng.nextInt (70), rng.nextInt (128)), 0); proc.processBlock (buf, m); }
            if (i % 5 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (3);
            if (i % 40 == 0) { ct.pump(); me->refreshAll(); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.25f); }
        }
        std::printf ("clics au hasard : %d gestes, OK\n", n);
    }
    ed.reset();
    return 0;
}
