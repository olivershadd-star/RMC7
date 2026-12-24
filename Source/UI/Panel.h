#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "LookAndFeel.h"

// Elements de facade, dessines comme sur le MC-101 :
// pads blancs numerotes avec leur inscription, boutons caoutchouc retroeclaires
// avec la fonction SHIFT ecrite dessous, potentiometres noirs.

namespace mcr7::ui
{
    // ------------------------------------------------------------------ Pad
    class Pad : public juce::Component
    {
    public:
        explicit Pad (int index) : padIndex (index) {}

        juce::Colour colour { Colours::accent };
        float brightness = 0.0f;   // 0 = blanc eteint, 1 = allume dans la couleur
        bool outline = false;      // cadre (pas en cours de lecture, curseur)
        juce::String printed;      // inscription imprimee sous le pad (OCT-, C#, ...)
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

    // ------------------------------------------------------------------ Bouton retroeclaire
    class PanelButton : public juce::Component
    {
    public:
        PanelButton (juce::String text, juce::String shiftText = {})
            : label (std::move (text)), shiftLabel (std::move (shiftText)) { ledColour = Colours::accent; }

        bool lit = false;
        bool blink = false;
        juce::Colour ledColour { juce::Colour (0xffff8a3a) };
        juce::String label, shiftLabel;
        juce::String symbol;     // dessin a la place du texte : "play", "rec", "<", ">"

        std::function<void (const juce::ModifierKeys&)> onClick;
        std::function<void()> onSubClick;   // (ancien petit bouton SHIFT, plus dessine)
        std::function<void()> onRelease;    // bouton relache (FILL)
        float fontSize = 12.5f;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        static bool blinkPhase;
        static constexpr int kShiftH = 16;   // hauteur du petit bouton sous le bouton

    private:
        bool down = false, subDown = false;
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

    // ------------------------------------------------------------------ Potentiometre
    class Knob : public juce::Component
    {
    public:
        Knob();
        juce::Slider slider;
        juce::String caption;
        juce::String valueText;    // valeur ecrite sous le potard
        bool showValue = false;    // reserve la place de la valeur
        bool captionAbove = false;
        void resized() override;
        void paint (juce::Graphics&) override;
    };
}
