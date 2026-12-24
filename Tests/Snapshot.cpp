// Captures d'ecran de l'interface (test de developpement, sous Xvfb)
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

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

static std::vector<ui::Pad*> findPads (juce::Component& root)
{
    std::vector<ui::Pad*> v;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        for (auto* ch : c.getChildren())
        {
            if (auto* p = dynamic_cast<ui::Pad*> (ch)) v.push_back (p);
            walk (*ch);
        }
    };
    walk (root);
    return v;
}

static ui::Display* findDisplay (juce::Component& root)
{
    for (auto* c : root.getChildren())
    {
        if (auto* d = dynamic_cast<ui::Display*> (c)) return d;
        if (auto* r = findDisplay (*c)) return r;
    }
    return nullptr;
}

static void click (juce::Component& ed, const juce::String& label)
{
    if (auto* b = findButton (ed, label)) b->onClick ({});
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

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    MCR7Processor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    auto& pj = proc.getProject();
    auto* scr = findDisplay (*ed);

    auto pads = findPads (*ed);
    std::printf ("pads=%d\n", (int) pads.size());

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

    // ---- MIXER, FICHIERS, SON, menus
    scr->onNavClicked (2);
    snap (*ed, "5_mixer");
    scr->onNavClicked (4);
    snap (*ed, "6_fichiers");
    {
        // ecoute : le son change tout de suite, changer de page sans ENTER remet l'original, 2e clic garde
        auto& tone = pj.tracks[1].tone;
        const juce::String before = tone.name;
        scr->onBankClicked (1);
        scr->onItemClicked (2);
        const juce::String heard = tone.name;
        scr->onNavClicked (0);
        const juce::String back = tone.name;
        scr->onNavClicked (4);
        scr->onItemClicked (4);
        scr->onItemClicked (4);
        const juce::String kept = tone.name;
        scr->onNavClicked (0);
        const bool okA = heard != before && back == before && kept != before && tone.name == kept;
        std::printf ("ecoute : entendu %s, retour %s, garde %s -> %s\n", heard.toRawUTF8(), back.toRawUTF8(), kept.toRawUTF8(), okA ? "OK" : "ECHEC");
    }
    scr->onNavClicked (1);
    snap (*ed, "7_son_tone");
    key (*ed, '1');
    scr->onNavClicked (1);
    snap (*ed, "8_son_kit");
    scr->onNavClicked (8);
    snap (*ed, "9_effets");
    scr->onNavClicked (3);
    snap (*ed, "10_scenes");
    scr->onNavClicked (11);
    snap (*ed, "11_projet");
    scr->onNavClicked (0);

    // ---- EDITION : copier la ligne du kick, decaler, annuler
    {
        key (*ed, 'C', juce::ModifierKeys::commandModifier);
        auto& c = pj.tracks[0].clips[0];
        const int before0 = c.drum[0][8].vel.load();
        if (auto* b = findButton (*ed, "DECALER >")) b->onClick ({});
        const int after1 = c.drum[1][8].vel.load();
        key (*ed, 'Z', juce::ModifierKeys::commandModifier);
        const int back0 = c.drum[0][8].vel.load();
        std::printf ("edition : decaler pas1=%d -> pas2=%d, annuler -> pas1=%d : %s\n", before0, after1, back0,
                     (before0 > 0 && after1 == before0 && back0 == before0) ? "OK" : "ECHEC");
    }
    if (auto* b = findButton (*ed, "SCENES")) b->onClick ({});
    snap (*ed, "12_pads_scenes");
    ed.reset();
    return 0;
}
