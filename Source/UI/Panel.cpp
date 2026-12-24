#include "Panel.h"

namespace mcr7::ui
{
    bool PanelButton::blinkPhase = false;

    // ================================================================== Pad
    void Pad::paint (juce::Graphics& g)
    {
        // pad sombre ; allume, il prend la couleur (rouge, couleur de piste...)
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const float b = juce::jlimit (0.0f, 1.0f, brightness);
        auto fill = Colours::buttonOff.interpolatedWith (colour, b);
        if (down) fill = fill.brighter (0.15f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (outline ? Colours::gold : Colours::buttonEdge);
        g.drawRoundedRectangle (r.reduced (outline ? 1.0f : 0.5f), 3.0f, outline ? 2.0f : 1.0f);

        const auto ink = b > 0.55f ? juce::Colours::white : Colours::text;
        const auto inkDim = b > 0.55f ? juce::Colours::white.withAlpha (0.8f) : Colours::textDim;
        g.setColour (inkDim);
        g.setFont (panelFont (11.0f, true));
        g.drawText (juce::String (padIndex + 1), r.reduced (7.0f, 5.0f), juce::Justification::topRight);

        if (printed.isNotEmpty())
        {
            g.setColour (inkDim);
            g.setFont (panelFont (11.0f, true));
            g.drawText (printed, r.reduced (7.0f, 5.0f), juce::Justification::bottomLeft);
        }
        if (label.isNotEmpty())
        {
            g.setColour (ink);
            g.setFont (panelFont (13.0f, true));
            g.drawFittedText (label, r.reduced (6.0f, 18.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
        }
        if (subLabel.isNotEmpty())
        {
            g.setColour (inkDim);
            g.setFont (panelFont (10.5f));
            g.drawText (subLabel, r.reduced (7.0f, 5.0f), juce::Justification::topLeft);
        }
    }

    void Pad::mouseDown (const juce::MouseEvent& e)
    {
        down = true;
        repaint();
        if (onPress) onPress (padIndex, e.mods);
    }

    void Pad::mouseUp (const juce::MouseEvent&)
    {
        down = false;
        repaint();
        if (onRelease) onRelease (padIndex);
    }

    // ================================================================== PanelButton
    void PanelButton::paint (juce::Graphics& g)
    {
        // bouton plat facon PROTEON : sombre, rouge quand il est actif
        auto body = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = lit && (! blink || blinkPhase);
        auto fill = on ? ledColour : Colours::buttonOff;
        if (down) fill = fill.brighter (0.18f);
        if (! isEnabled()) fill = fill.darker (0.3f);
        g.setColour (fill);
        g.fillRoundedRectangle (body, 3.0f);
        if (! on)
        {
            g.setColour (Colours::buttonEdge);
            g.drawRoundedRectangle (body.reduced (0.5f), 3.0f, 1.0f);
        }

        const auto textCol = ! isEnabled() ? Colours::textFaint
                           : on ? (ledColour.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff111111) : juce::Colours::white)
                                : Colours::text;
        g.setColour (textCol);
        const auto c = body.getCentre();
        if (symbol == "play")
        {
            juce::Path p;
            p.addTriangle (c.x - 6.0f, c.y - 8.0f, c.x - 6.0f, c.y + 8.0f, c.x + 8.0f, c.y);
            g.fillPath (p);
        }
        else if (symbol == "stop")
            g.fillRect (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
        else if (symbol == "rec")
        {
            g.setColour (on ? juce::Colours::white : Colours::accent);
            g.fillEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
        }
        else if (symbol == "up" || symbol == "down" || symbol == "left" || symbol == "right")
        {
            juce::Path p;
            const float s = 6.0f;
            if (symbol == "up")         p.addTriangle (c.x - s, c.y + s * 0.6f, c.x + s, c.y + s * 0.6f, c.x, c.y - s * 0.8f);
            else if (symbol == "down")  p.addTriangle (c.x - s, c.y - s * 0.6f, c.x + s, c.y - s * 0.6f, c.x, c.y + s * 0.8f);
            else if (symbol == "left")  p.addTriangle (c.x + s * 0.6f, c.y - s, c.x + s * 0.6f, c.y + s, c.x - s * 0.8f, c.y);
            else                        p.addTriangle (c.x - s * 0.6f, c.y - s, c.x - s * 0.6f, c.y + s, c.x + s * 0.8f, c.y);
            g.fillPath (p);
        }
        else
        {
            g.setFont (panelFont (fontSize, true));
            g.drawFittedText (label, body.reduced (4.0f, 1.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
        }
    }

    void PanelButton::mouseDown (const juce::MouseEvent& e)
    {
        down = true;
        repaint();
        if (onClick) onClick (e.mods);
    }

    void PanelButton::mouseUp (const juce::MouseEvent&)
    {
        down = subDown = false;
        repaint();
        if (onRelease) onRelease();
    }

    // ================================================================== ValueDial
    void ValueDial::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        const auto c = r.getCentre();
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (r.translated (0.0f, 3.0f));
        g.setColour (juce::Colour (0xff111213));
        g.fillEllipse (r);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3c40), c.x, c.y - rad,
                                                 juce::Colour (0xff141516), c.x, c.y + rad, false));
        g.fillEllipse (r.reduced (rad * 0.12f));

        // stries du bouton
        g.setColour (juce::Colour (0xff0b0b0c));
        for (int i = 0; i < 30; ++i)
        {
            const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 30.0f;
            g.drawLine (c.x + std::sin (a) * rad * 0.9f, c.y - std::cos (a) * rad * 0.9f,
                        c.x + std::sin (a) * rad * 0.99f, c.y - std::cos (a) * rad * 0.99f, 2.0f);
        }
        g.setColour (juce::Colour (0xff4a4c50));
        g.fillEllipse (c.x + std::sin (angle) * rad * 0.55f - 4.0f, c.y - std::cos (angle) * rad * 0.55f - 4.0f, 8.0f, 8.0f);
    }

    void ValueDial::mouseDown (const juce::MouseEvent& e)
    {
        lastY = e.getPosition().y;
        accum = 0.0f;
        dragged = false;
    }

    void ValueDial::mouseDrag (const juce::MouseEvent& e)
    {
        const int dy = lastY - e.getPosition().y;
        lastY = e.getPosition().y;
        accum += (float) dy;
        if (std::abs (e.getDistanceFromDragStart()) > 3) dragged = true;

        const float stepPx = 7.0f;
        while (std::abs (accum) >= stepPx)
        {
            const int d = accum > 0 ? 1 : -1;
            accum -= (float) d * stepPx;
            angle += (float) d * 0.2f;
            if (onTurn) onTurn (d, std::abs (dy) > 12);
        }
        repaint();
    }

    void ValueDial::mouseUp (const juce::MouseEvent&)
    {
        if (! dragged && onEnter)
            onEnter();
    }

    void ValueDial::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        wheelAccum += (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f) * 8.0f;
        while (std::abs (wheelAccum) >= 1.0f)
        {
            const int d = wheelAccum > 0 ? 1 : -1;
            wheelAccum -= (float) d;
            angle += (float) d * 0.2f;
            if (onTurn) onTurn (d, false);
        }
        repaint();
    }

    // ================================================================== Knob
    Knob::Knob()
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setColour (juce::Slider::rotarySliderFillColourId, Colours::accent);
        slider.setMouseDragSensitivity (220);
        slider.setVelocityBasedMode (false);
        addAndMakeVisible (slider);
    }

    void Knob::resized()
    {
        auto r = getLocalBounds();
        if (caption.isNotEmpty())
        {
            if (captionAbove) r.removeFromTop (16);
            else              r.removeFromBottom (16);
        }
        if (valueText.isNotEmpty() || showValue) r.removeFromBottom (16);
        slider.setBounds (r);
    }

    void Knob::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();
        if (caption.isNotEmpty())
        {
            g.setColour (Colours::textDim);
            g.setFont (panelFont (11.0f, true));
            g.drawFittedText (caption, captionAbove ? r.removeFromTop (16) : r.removeFromBottom (16), juce::Justification::centred, 1, 0.6f);
        }
        if (valueText.isNotEmpty())
        {
            g.setColour (slider.isEnabled() ? Colours::text : Colours::textFaint);
            g.setFont (panelFont (12.5f, true));
            g.drawFittedText (valueText, r.removeFromBottom (16), juce::Justification::centred, 1, 0.6f);
        }
    }
}
