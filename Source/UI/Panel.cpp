#include "Panel.h"

namespace mcr7::ui
{
    bool PanelButton::blinkPhase = false;

    // ================================================================== Pad
    void Pad::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const auto white = juce::Colour (0xffe9e9e4);
        const float b = juce::jlimit (0.0f, 1.0f, brightness);
        auto fill = white.interpolatedWith (colour, b);
        if (down) fill = fill.darker (0.12f);

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 5.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 5.0f);
        if (b > 0.6f)
        {
            g.setColour (colour.withAlpha (0.45f));
            g.drawRoundedRectangle (r.expanded (1.5f), 6.0f, 2.5f);
        }
        if (outline)
        {
            g.setColour (juce::Colour (0xff1a1a1a));
            g.drawRoundedRectangle (r.reduced (2.0f), 4.0f, 2.5f);
        }

        const auto print = juce::Colour (0xff1a1a1a);
        // numero en haut a droite
        g.setColour (print);
        g.setFont (panelFont (13.0f, true));
        g.drawText (juce::String (padIndex + 1), r.reduced (8.0f, 5.0f), juce::Justification::topRight);

        // inscription imprimee en bas a gauche (dans un cadre pour les dieses, comme sur la machine)
        if (printed.isNotEmpty())
        {
            g.setFont (panelFont (13.0f, true));
            auto pr = r.reduced (8.0f, 7.0f);
            const bool boxed = printed.contains ("#");
            if (boxed)
            {
                const float tw = (float) printed.length() * 8.0f + 6.0f;
                auto box = juce::Rectangle<float> (pr.getX(), pr.getBottom() - 16.0f, tw, 16.0f);
                g.setColour (print);
                g.fillRoundedRectangle (box, 2.0f);
                g.setColour (fill);
                g.drawText (printed, box, juce::Justification::centred);
            }
            else
            {
                g.setColour (print);
                g.drawText (printed, pr, juce::Justification::bottomLeft);
            }
        }

        // information dynamique (note du pas, clip, instrument)
        if (label.isNotEmpty())
        {
            g.setColour (print.withAlpha (0.85f));
            g.setFont (panelFont (12.0f, true));
            g.drawFittedText (label, r.reduced (6.0f, 20.0f).toNearestInt(), juce::Justification::centred, 2);
        }
        if (subLabel.isNotEmpty())
        {
            g.setColour (print.withAlpha (0.7f));
            g.setFont (panelFont (10.5f));
            g.drawText (subLabel, r.reduced (8.0f, 6.0f), juce::Justification::topLeft);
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
        auto body = shiftLabel.isNotEmpty() ? r.withTrimmedBottom ((float) kShiftH + 2.0f) : r;
        body = body.reduced (2.0f);

        const bool on = lit && (! blink || blinkPhase);
        // ombre + caoutchouc
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (body.translated (0.0f, 2.0f), 5.0f);
        const auto rubber = juce::Colour (0xff2b2c2e);
        auto fill = on ? rubber.interpolatedWith (ledColour, 0.55f) : rubber;
        if (down) fill = fill.brighter (0.15f);
        g.setGradientFill (juce::ColourGradient (fill.brighter (0.12f), body.getX(), body.getY(),
                                                 fill.darker (0.2f), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 5.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (body, 5.0f, 1.0f);
        if (on)
        {
            g.setColour (ledColour.withAlpha (0.35f));
            g.drawRoundedRectangle (body.expanded (1.0f), 6.0f, 2.0f);
        }

        // inscription sur le bouton (ou symbole)
        const auto textCol = on ? juce::Colours::white : juce::Colour (0xff8d8f93);
        g.setColour (textCol);
        if (symbol == "play")
        {
            juce::Path p;
            const auto c = body.getCentre();
            p.addTriangle (c.x - 6.0f, c.y - 8.0f, c.x - 6.0f, c.y + 8.0f, c.x + 8.0f, c.y);
            g.fillPath (p);
        }
        else if (symbol == "up" || symbol == "down" || symbol == "left" || symbol == "right")
        {
            // fleches de navigation
            juce::Path p;
            const auto c = body.getCentre();
            const float s = 7.0f;
            if (symbol == "up")         p.addTriangle (c.x - s, c.y + s * 0.6f, c.x + s, c.y + s * 0.6f, c.x, c.y - s * 0.8f);
            else if (symbol == "down")  p.addTriangle (c.x - s, c.y - s * 0.6f, c.x + s, c.y - s * 0.6f, c.x, c.y + s * 0.8f);
            else if (symbol == "left")  p.addTriangle (c.x + s * 0.6f, c.y - s, c.x + s * 0.6f, c.y + s, c.x - s * 0.8f, c.y);
            else                        p.addTriangle (c.x - s * 0.6f, c.y - s, c.x - s * 0.6f, c.y + s, c.x + s * 0.8f, c.y);
            g.fillPath (p);
        }
        else if (symbol == "rec")
        {
            const auto c = body.getCentre();
            g.setColour (on ? juce::Colours::white : juce::Colour (0xff3f7cff));
            g.fillEllipse (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f);
        }
        else
        {
            g.setFont (panelFont (label.length() > 7 ? 10.5f : 12.0f, true));
            g.drawFittedText (label, body.reduced (3.0f).toNearestInt(), juce::Justification::centred, 1);
        }

        // deuxieme fonction : un petit bouton a part, sous le bouton
        if (shiftLabel.isNotEmpty())
        {
            auto s = r.removeFromBottom ((float) kShiftH).reduced (3.0f, 0.5f);
            auto sf = juce::Colour (subDown ? 0xff55585d : 0xff3a3c40);
            g.setGradientFill (juce::ColourGradient (sf.brighter (0.1f), s.getX(), s.getY(), sf.darker (0.25f), s.getX(), s.getBottom(), false));
            g.fillRoundedRectangle (s, 3.0f);
            g.setColour (juce::Colour (0xff0e0f10));
            g.drawRoundedRectangle (s, 3.0f, 1.0f);
            g.setColour (juce::Colour (0xffd2d4d8));
            g.setFont (panelFont (10.0f, true));
            g.drawFittedText (shiftLabel, s.toNearestInt(), juce::Justification::centred, 1);
        }
    }

    void PanelButton::mouseDown (const juce::MouseEvent& e)
    {
        if (shiftLabel.isNotEmpty() && e.y >= getHeight() - kShiftH - 1)
        {
            subDown = true;
            repaint();
            if (onSubClick) onSubClick();
            return;
        }
        down = true;
        repaint();
        if (onClick) onClick (e.mods);
    }

    void PanelButton::mouseUp (const juce::MouseEvent&)
    {
        down = subDown = false;
        repaint();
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
        slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffd8d8d8));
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
        slider.setBounds (r);
    }

    void Knob::paint (juce::Graphics& g)
    {
        if (caption.isEmpty()) return;
        g.setColour (Colours::text);
        g.setFont (panelFont (12.0f, true));
        auto r = getLocalBounds();
        g.drawText (caption, captionAbove ? r.removeFromTop (16) : r.removeFromBottom (16), juce::Justification::centred);
    }
}
