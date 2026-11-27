#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "LookAndFeel.h"

// Elements de facade : pads, boutons a LED, bouton VALUE (encodeur), potentiometres.

namespace mcr7::ui
{
    // ------------------------------------------------------------------ Pad
    class Pad : public juce::Component
    {
    public:
        explicit Pad (int index) : padIndex (index) {}

        juce::Colour colour { Colours::padOff };
        float brightness = 0.0f;   // 0 = eteint, 1 = allume
        bool outline = false;      // cadre (lecture en cours)
        juce::String label, subLabel;

        std::function<void (int, const juce::ModifierKeys&)> onPress;
        std::function<void (int)> onRelease;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int padIndex;
        bool down = false;
    };

    // ------------------------------------------------------------------ Bouton a LED
    class PanelButton : public juce::Component
    {
    public:
        PanelButton (juce::String text, juce::String shiftText = {})
            : label (std::move (text)), shiftLabel (std::move (shiftText)) {}

        bool lit = false;
        bool blink = false;
        juce::Colour ledColour { Colours::accent };
        bool big = false;
        juce::String label, shiftLabel;

        std::function<void (const juce::ModifierKeys&)> onClick;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        static bool blinkPhase;

    private:
        bool down = false;
    };

    // ------------------------------------------------------------------ Bouton VALUE (encodeur sans fin)
    class ValueDial : public juce::Component
    {
    public:
        std::function<void (int delta, bool fast)> onTurn;
        std::function<void()> onEnter;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        float angle = 0.0f;
        int lastY = 0;
        float accum = 0.0f;
        bool dragged = false;
        float wheelAccum = 0.0f;
    };

    // ------------------------------------------------------------------ Potentiometre avec nom
    class Knob : public juce::Component
    {
    public:
        Knob();
        juce::Slider slider;
        juce::String caption;
        void resized() override;
        void paint (juce::Graphics&) override;
    };
}
