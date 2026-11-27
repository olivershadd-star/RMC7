#include "LookAndFeel.h"

namespace mcr7::ui
{
    juce::Colour Colours::track (int i)
    {
        static const juce::Colour c[] = {
            juce::Colour (0xffff6a3d), juce::Colour (0xffffc83d), juce::Colour (0xff58d968), juce::Colour (0xff3db8ff),
            juce::Colour (0xffb06aff), juce::Colour (0xffff5fb0), juce::Colour (0xff9ad94a), juce::Colour (0xff5ae0e0) };
        return c[(size_t) juce::jlimit (0, 7, i)];
    }

    juce::Font screenFont (float h, bool bold)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h,
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font panelFont (float h, bool bold)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
    }

    LookAndFeel::LookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Colours::panel);
        setColour (juce::PopupMenu::backgroundColourId, Colours::panelLight);
        setColour (juce::PopupMenu::textColourId, Colours::text);
        setColour (juce::TextButton::buttonColourId, Colours::buttonOff);
        setColour (juce::TextButton::textColourOffId, Colours::text);
        setColour (juce::AlertWindow::backgroundColourId, Colours::panelLight);
        setColour (juce::AlertWindow::textColourId, Colours::text);
    }

    void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider& s)
    {
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

        // arc de valeur
        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
        g.setColour (Colours::panelEdge);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = start + pos * (end - start);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (start + end) * 0.5f : start;
        value.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // bouton
        const float kr = r * 0.74f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4f56), c.x, c.y - kr,
                                                 juce::Colour (0xff23262a), c.x, c.y + kr, false));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (Colours::panelEdge);
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        // repere
        juce::Path tick;
        tick.addRoundedRectangle (-1.5f, -kr, 3.0f, kr * 0.5f, 1.5f);
        g.setColour (Colours::text);
        g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float, float, juce::Slider::SliderStyle, juce::Slider& s)
    {
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour (Colours::panelEdge);
        g.fillRoundedRectangle (cx - 2.5f, (float) y, 5.0f, (float) h, 2.5f);

        const auto accent = s.findColour (juce::Slider::trackColourId);
        g.setColour (accent.withAlpha (0.7f));
        g.fillRoundedRectangle (cx - 2.5f, pos, 5.0f, (float) (y + h) - pos, 2.5f);

        const juce::Rectangle<float> cap (cx - 15.0f, pos - 8.0f, 30.0f, 16.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a6068), cap.getX(), cap.getY(),
                                                 juce::Colour (0xff2b2f34), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (accent);
        g.fillRect (cap.withSizeKeepingCentre (24.0f, 2.0f));
    }
}
