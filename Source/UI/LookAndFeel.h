#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Apparence ANKS Labs (v0.14) : l'habit de PROTEON et MODULAR.

namespace mcr7::ui
{
    // Habit commun des machines ANKS Labs (PROTEON, MODULAR, RMC7) :
    // fond noir, rouge pour ce qui est actif, ambre pour les niveaux, textes creme.
    namespace Colours
    {
        const juce::Colour bgDeep      { 0xff0b0b0d };   // barres du haut et du bas
        const juce::Colour panel       { 0xff0f0f12 };   // fond de la facade
        const juce::Colour panelLight  { 0xff141317 };   // fond des blocs
        const juce::Colour panelEdge   { 0xff26232a };   // bords des blocs
        const juce::Colour buttonOff   { 0xff1c1b20 };   // boutons
        const juce::Colour buttonEdge  { 0xff2e2b33 };
        const juce::Colour text        { 0xffded6c7 };   // creme
        const juce::Colour textDim     { 0xffa59992 };
        const juce::Colour textFaint   { 0xff6d6670 };
        const juce::Colour accent      { 0xffe33d49 };   // rouge ANKS
        const juce::Colour gold        { 0xffd7b75d };   // ambre (niveaux, velocites, pas choisi)
        const juce::Colour warn        { 0xffe33d49 };
        const juce::Colour screenBg    { 0xff141317 };
        const juce::Colour screenText  { 0xffded6c7 };
        const juce::Colour screenDim   { 0xffa59992 };
        const juce::Colour padOff      { 0xff1c1b20 };

        juce::Colour track (int index);
    }

    juce::Font screenFont (float height, bool bold = false);
    juce::Font panelFont (float height, bool bold = false);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();

        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider&) override;

        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    };
}
