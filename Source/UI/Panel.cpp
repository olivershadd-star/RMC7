#include "Panel.h"

namespace mcr7::ui
{
    bool PanelButton::blinkPhase = false;

    // ================================================================== Pad
    void Pad::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);

        // corps du pad
        const auto base = Colours::padOff;
        const auto fill = base.interpolatedWith (colour, juce::jlimit (0.0f, 1.0f, brightness));
        g.setColour (fill.brighter (down ? 0.25f : 0.0f));
        g.fillRoundedRectangle (r, 7.0f);

        // halo quand le pad est allume
        if (brightness > 0.6f)
        {
            g.setColour (colour.withAlpha (0.35f));
            g.drawRoundedRectangle (r.expanded (1.0f), 8.0f, 2.0f);
        }

        g.setColour (outline ? juce::Colours::white : Colours::panelEdge);
        g.drawRoundedRectangle (r, 7.0f, outline ? 2.5f : 1.0f);

        // textes
        const bool darkText = brightness > 0.55f;
        g.setColour (darkText ? juce::Colours::black.withAlpha (0.8f) : Colours::textDim);
        g.setFont (panelFont (11.0f));
        g.drawText (juce::String (padIndex + 1), r.reduced (7.0f, 5.0f), juce::Justification::topLeft);

        if (label.isNotEmpty())
        {
            g.setColour (darkText ? juce::Colours::black : Colours::text);
            g.setFont (panelFont (13.0f, true));
            g.drawFittedText (label, r.reduced (6.0f).toNearestInt(), juce::Justification::centred, 2);
        }
        if (subLabel.isNotEmpty())
        {
            g.setColour (darkText ? juce::Colours::black.withAlpha (0.7f) : Colours::textDim);
            g.setFont (panelFont (10.5f));
            g.drawText (subLabel, r.reduced (7.0f, 6.0f), juce::Justification::bottomRight);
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
        auto r = getLocalBounds().toFloat();
        const float labelH = big ? 0.0f : 14.0f;
        auto body = r.withTrimmedTop (labelH).reduced (1.0f);

        // nom du bouton (au-dessus) + fonction SHIFT
        if (! big)
        {
            g.setFont (panelFont (10.5f, true));
            g.setColour (Colours::text);
            auto top = r.removeFromTop (labelH);
            if (shiftLabel.isNotEmpty())
            {
                g.drawText (label, top.removeFromLeft (top.getWidth() * 0.5f), juce::Justification::centredLeft);
                g.setColour (Colours::accent.withAlpha (0.85f));
                g.setFont (panelFont (9.5f));
                g.drawText (shiftLabel, top, juce::Justification::centredRight);
            }
            else
                g.drawText (label, top, juce::Justification::centredLeft);
        }

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3e4349), body.getX(), body.getY(),
                                                 juce::Colour (0xff2a2d31), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 4.0f);
        g.setColour (down ? Colours::accent : Colours::panelEdge);
        g.drawRoundedRectangle (body, 4.0f, 1.0f);

        // LED
        const bool on = lit && (! blink || blinkPhase);
        const auto led = body.withSizeKeepingCentre (body.getWidth() * 0.55f, 3.0f).withY (body.getY() + 4.0f);
        g.setColour (on ? ledColour : Colours::panelEdge);
        g.fillRoundedRectangle (led, 1.5f);
        if (on)
        {
            g.setColour (ledColour.withAlpha (0.25f));
            g.fillRoundedRectangle (led.expanded (2.0f, 2.0f), 3.0f);
        }

        if (big)
        {
            g.setColour (Colours::text);
            g.setFont (panelFont (13.0f, true));
            g.drawText (label, body.withTrimmedTop (6.0f), juce::Justification::centred);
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
        down = false;
        repaint();
    }

    // ================================================================== ValueDial
    void ValueDial::paint (juce::Graphics& g)
    {
        const auto r = getLocalBounds().toFloat().reduced (4.0f);
        const auto c = r.getCentre();
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

        g.setColour (Colours::panelEdge);
        g.fillEllipse (r);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff555b63), c.x, c.y - rad,
                                                 juce::Colour (0xff1f2225), c.x, c.y + rad, false));
        g.fillEllipse (r.reduced (3.0f));

        // crans
        g.setColour (juce::Colour (0xff2a2d31));
        for (int i = 0; i < 24; ++i)
        {
            const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 24.0f;
            const juce::Point<float> p1 (c.x + std::sin (a) * rad * 0.72f, c.y - std::cos (a) * rad * 0.72f);
            const juce::Point<float> p2 (c.x + std::sin (a) * rad * 0.88f, c.y - std::cos (a) * rad * 0.88f);
            g.drawLine ({ p1, p2 }, 2.0f);
        }

        g.setColour (Colours::accent);
        const juce::Point<float> dot (c.x + std::sin (angle) * rad * 0.5f, c.y - std::cos (angle) * rad * 0.5f);
        g.fillEllipse (dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f);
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

        const float stepPx = 6.0f;
        while (std::abs (accum) >= stepPx)
        {
            const int d = accum > 0 ? 1 : -1;
            accum -= (float) d * stepPx;
            angle += (float) d * 0.2f;
            if (onTurn) onTurn (d, e.mods.isShiftDown() || std::abs (dy) > 12);
        }
        repaint();
    }

    void ValueDial::mouseUp (const juce::MouseEvent&)
    {
        if (! dragged && onEnter)
            onEnter();
    }

    void ValueDial::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        wheelAccum += (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f) * 8.0f;
        while (std::abs (wheelAccum) >= 1.0f)
        {
            const int d = wheelAccum > 0 ? 1 : -1;
            wheelAccum -= (float) d;
            angle += (float) d * 0.2f;
            if (onTurn) onTurn (d, e.mods.isShiftDown());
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
        slider.setBounds (getLocalBounds().withTrimmedBottom (16));
    }

    void Knob::paint (juce::Graphics& g)
    {
        g.setColour (Colours::text);
        g.setFont (panelFont (10.5f, true));
        g.drawText (caption, getLocalBounds().removeFromBottom (16), juce::Justification::centred);
    }
}
