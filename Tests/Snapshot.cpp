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

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    MCR7Processor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);

    auto pads = findPads (*ed);
    std::printf ("pads=%d\n", (int) pads.size());

    snap (*ed, "1_home");
    const juce::String before = proc.getProject().tracks[1].tone.name;
    findDisplay (*ed)->onTrackClicked (1);
    findDisplay (*ed)->onBankClicked (1);
    findDisplay (*ed)->onItemClicked (2);
    snap (*ed, "1b_browser");
    {
        // ecoute : le son change tout de suite, sortir sans ENTER remet l'original, ENTER garde
        auto& tone = proc.getProject().tracks[1].tone;
        const juce::String heard = tone.name;
        findDisplay (*ed)->onTrackClicked (0);                // on quitte : retour au son d'origine
        const juce::String back = proc.getProject().tracks[1].tone.name;
        findDisplay (*ed)->onTrackClicked (1);
        findDisplay (*ed)->onItemClicked (4);
        findDisplay (*ed)->onItemClicked (4);                 // 2e clic = garder
        const juce::String kept = tone.name;
        findDisplay (*ed)->onNavClicked (5);                  // on change de page
        const bool okA = heard != before && back == before && kept != before && tone.name == kept;
        std::printf ("ecoute : entendu %s, retour %s, garde %s -> %s\n", heard.toRawUTF8(), back.toRawUTF8(), kept.toRawUTF8(),
                     okA ? "OK" : "ECHEC");
        findDisplay (*ed)->onNavClicked (0);
    }
    findDisplay (*ed)->onTrackClicked (0);

    // SEQ sur la batterie : kick sur 1 5 9 13
    click (*ed, "SEQ");
    for (int s : { 0, 4, 8, 12 }) pads[(size_t) s]->onPress (s, {});
    // render audio un peu pour avancer
    juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    UiEvent play; play.kind = UiEvent::Play; proc.getEngine().push (play);
    for (int i = 0; i < 40; ++i) proc.processBlock (buf, midi);
    snap (*ed, "2_seq_drum");

    // SHIFT + SOUND : KIT EDIT
    click (*ed, "SHIFT"); click (*ed, "SOUND");
    findDisplay (*ed)->onTabClicked (1);
    snap (*ed, "3_kit_edit");
    click (*ed, "EXIT");

    // piste 2 (TONE), SHIFT + SOUND : TONE EDIT
    click (*ed, "2");
    click (*ed, "SHIFT"); click (*ed, "SOUND");
    findDisplay (*ed)->onTabClicked (3);
    snap (*ed, "4_tone_edit");
    findDisplay (*ed)->onTabClicked (18);
    snap (*ed, "4b_library");
    findDisplay (*ed)->onTabClicked (4);
    snap (*ed, "4c_fm");
    click (*ed, "EXIT");

    // NOTE mode sur la piste 2
    click (*ed, "NOTE");
    click (*ed, "FILTER");
    snap (*ed, "5_note_tone");

    // SEQ + STEP EDIT
    click (*ed, "SEQ");
    pads[2]->onPress (2, {});
    click (*ed, "SHIFT"); pads[2]->onPress (2, {});
    snap (*ed, "6_step_edit");
    click (*ed, "EXIT");

    // CLIP
    click (*ed, "CLIP");
    snap (*ed, "7_clip");
    click (*ed, "MULTI FX");
    click (*ed, "SHIFT"); click (*ed, "MULTI FX");
    snap (*ed, "8_fx_edit");
    click (*ed, "EXIT");
    click (*ed, "FX");
    click (*ed, "SHIFT"); click (*ed, "MOD");
    findDisplay (*ed)->onTabClicked (1);
    snap (*ed, "9_motion");
    click (*ed, "EXIT");

    // SCATTER
    click (*ed, "SCATTER");
    pads[4]->onPress (4, {});
    snap (*ed, "10_scatter");
    click (*ed, "SCATTER");

    // NOTE SETTING : CHORD + ARP
    click (*ed, "SHIFT"); click (*ed, "NOTE");
    findDisplay (*ed)->onTabClicked (2);
    snap (*ed, "11_note_arp");
    click (*ed, "EXIT");

    // SCENES : CLIP deux fois, memorise la scene 1
    click (*ed, "SEQ"); click (*ed, "CLIP"); click (*ed, "CLIP");
    click (*ed, "SHIFT"); pads[0]->onPress (0, {});
    snap (*ed, "12_scene");

    // LOOPER sur la piste 4
    proc.getProject().tracks[3].type.store (mcr7::Choices::TrackLooper);
    click (*ed, "4");
    click (*ed, "SHIFT"); click (*ed, "SOUND");
    snap (*ed, "13_looper");
    click (*ed, "EXIT");

    // SLICE : une boucle de bruit rythme, decoupee vers la piste 2
    {
        auto smp = std::make_unique<mcr7::SampleData>();
        smp->buffer.setSize (2, 96000);
        for (int i = 0; i < 96000; ++i) for (int ch = 0; ch < 2; ++ch)
            smp->buffer.setSample (ch, i, (i % 6000) < 600 ? 0.5f * (float) std::sin (i * 0.05) : 0.0f);
        smp->sampleRate = 48000.0;
        smp->name = "TESTLOOP";
        auto& pj = proc.getProject();
        pj.tracks[3].clips[0].loop.store (pj.adoptLoop (std::move (smp)));
        pj.tracks[3].clips[0].settings.set (mcr7::clipDefs, mcr7::ClipP::LoopBars, 1);
        click (*ed, "SHIFT"); click (*ed, "SOUND");
        findDisplay (*ed)->onTabClicked (1);
        findDisplay (*ed)->onRowClicked (0);
        findDisplay (*ed)->onRowClicked (0);   // deuxieme clic = ENTER
        std::printf ("slice : piste 1 type=%d kit=%s sample1=%s step0=%d step15=%d\n",
                     pj.tracks[0].type.load(), pj.tracks[0].kitName.toRawUTF8(),
                     pj.tracks[0].insts[1].firstSample() != nullptr ? pj.tracks[0].insts[1].firstSample()->name.toRawUTF8() : "-",
                     (int) pj.tracks[0].clips[0].drum[0][0].vel.load(), (int) pj.tracks[0].clips[0].drum[15][15].vel.load());
        snap (*ed, "14_slice");
        click (*ed, "EXIT");
    }

    // PROJECT : MASTER EQ
    click (*ed, "PROJECT");
    findDisplay (*ed)->onTabClicked (2);
    snap (*ed, "15_master");
    click (*ed, "EXIT");

    click (*ed, "ECRAN 2");
    click (*ed, "SHIFT"); click (*ed, "SOUND");
    snap (*ed, "16_ecran2");
    click (*ed, "EXIT");
    click (*ed, "ECRAN 2");
    ed.reset();
    return 0;
}
