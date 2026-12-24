#include "LookAndFeel.h"

namespace mcr7::ui
{
    juce::Colour Colours::track (int i)
    {
        static const juce::Colour c[] = {
            juce::Colour (0xffe33d49), juce::Colour (0xffd7b75d), juce::Colour (0xff4fb37a), juce::Colour (0xff3d9bd7),
            juce::Colour (0xff9a6bd7), juce::Colour (0xffe8466f), juce::Colour (0xff9ad94a), juce::Colour (0xff5ae0e0) };
        return c[(size_t) juce::jlimit (0, 7, i)];
    }

    juce::Font screenFont (float h, bool bold)
    {
        return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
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
        setColour (juce::PopupMenu::headerTextColourId, Colours::accent);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Colours::accent);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, Colours::buttonOff);
        setColour (juce::TextButton::textColourOffId, Colours::text);
        setColour (juce::AlertWindow::backgroundColourId, Colours::panelLight);
        setColour (juce::AlertWindow::textColourId, Colours::text);
        setColour (juce::AlertWindow::outlineColourId, Colours::panelEdge);
        setColour (juce::TextEditor::backgroundColourId, Colours::buttonOff);
        setColour (juce::TextEditor::textColourId, Colours::text);
        setColour (juce::TextEditor::outlineColourId, Colours::buttonEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, Colours::accent);
        setColour (juce::Label::textColourId, Colours::text);
    }

    void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
    {
        g.fillAll (Colours::panelLight);
        g.setColour (Colours::panelEdge);
        g.drawRect (0, 0, w, h);
    }

    void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider& s)
    {
        // potard facon PROTEON : disque sombre, anneau, arc rouge de la valeur, repere creme
        const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 2.0f;
        const auto c = bounds.getCentre();
        const auto accent = s.isEnabled() ? s.findColour (juce::Slider::rotarySliderFillColourId) : Colours::textFaint;
        const float thick = juce::jmax (3.0f, r * 0.16f);

        g.setColour (Colours::buttonOff);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - thick * 0.5f, r - thick * 0.5f, 0.0f, start, end, true);
        g.setColour (Colours::buttonEdge);
        g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = start + pos * (end - start);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (start + end) * 0.5f : start;
        value.addCentredArc (c.x, c.y, r - thick * 0.5f, r - thick * 0.5f, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle) + 0.001f, true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path tick;
        const float kr = r - thick - 2.0f;
        tick.addRoundedRectangle (-1.4f, -kr, 2.8f, kr * 0.55f, 1.4f);
        g.setColour (s.isEnabled() ? Colours::text : Colours::textFaint);
        g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float, float, juce::Slider::SliderStyle, juce::Slider& s)
    {
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour (Colours::panelEdge);
        g.fillRoundedRectangle (cx - 2.0f, (float) y, 4.0f, (float) h, 2.0f);

        const auto accent = s.findColour (juce::Slider::trackColourId);
        g.setColour (accent);
        g.fillRoundedRectangle (cx - 2.0f, pos, 4.0f, (float) (y + h) - pos, 2.0f);

        const juce::Rectangle<float> cap (cx - 15.0f, pos - 7.0f, 30.0f, 14.0f);
        g.setColour (Colours::buttonEdge);
        g.fillRoundedRectangle (cap, 2.0f);
        g.setColour (accent);
        g.fillRect (cap.withSizeKeepingCentre (22.0f, 2.0f));
    }
}
