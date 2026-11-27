#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Apparence ANKS Labs : facade anthracite, ecran clair sur fond noir,
// une couleur par piste.

namespace mcr7::ui
{
    namespace Colours
    {
        const juce::Colour panel       { 0xff1d1f22 };
        const juce::Colour panelLight  { 0xff2a2d31 };
        const juce::Colour panelEdge   { 0xff0f1012 };
        const juce::Colour text        { 0xffd8dade };
        const juce::Colour textDim     { 0xff8a8f96 };
        const juce::Colour accent      { 0xff35d0c0 };   // turquoise ANKS
        const juce::Colour warn        { 0xffff5a4e };
        const juce::Colour screenBg    { 0xff060807 };
        const juce::Colour screenText  { 0xffcff7ee };
        const juce::Colour screenDim   { 0xff5d7f78 };
        const juce::Colour buttonOff   { 0xff34383d };
        const juce::Colour padOff      { 0xff2b2e33 };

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

        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    };
}
