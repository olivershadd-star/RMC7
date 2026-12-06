#include "Display.h"

namespace mcr7::ui
{
    void Display::showPopup (const juce::String& title, const juce::String& value, int ms)
    {
        popupTitle = title;
        popupValue = value;
        popupUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        repaint();
    }

    void Display::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds();

        // cadre de l'ecran
        g.setColour (Colours::panelEdge);
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        auto screen = r.reduced (5);
        g.setColour (Colours::screenBg);
        g.fillRect (screen);

        auto inner = screen.reduced (8, 6);
        if (menu != nullptr)          paintMenu (g, inner);
        else if (stepEdit.active)     paintStepEdit (g, inner);
        else                          paintHome (g, inner);

        // fenetre surgissante (valeur d'un bouton, message)
        if (juce::Time::getMillisecondCounter() < popupUntil)
        {
            auto box = screen.withSizeKeepingCentre (juce::jmin (screen.getWidth() - 30, 300), 74);
            g.setColour (Colours::screenBg);
            g.fillRect (box);
            g.setColour (Colours::screenText);
            g.drawRect (box, 2);
            auto b = box.reduced (10, 6);
            g.setFont (screenFont (13.0f));
            g.drawText (popupTitle, b.removeFromTop (22), juce::Justification::centred);
            g.setFont (screenFont (22.0f, true));
            g.drawFittedText (popupValue, b, juce::Justification::centred, 1);
        }
    }

    void Display::paintHome (juce::Graphics& g, juce::Rectangle<int> r)
    {
        const auto txt = Colours::screenText, dim = Colours::screenDim;

        // ligne du haut : projet, tempo
        auto top = r.removeFromTop (18);
        g.setColour (txt);
        g.setFont (screenFont (14.0f, true));
        g.drawText (home.project, top, juce::Justification::centredLeft);
        g.setFont (screenFont (13.0f));
        g.drawText (home.tempo, top, juce::Justification::centredRight);

        auto status = r.removeFromTop (16);
        g.setColour (dim);
        g.setFont (screenFont (12.0f));
        g.drawText (home.position, status, juce::Justification::centredLeft);
        g.setColour (home.rec ? Colours::warn : dim);
        g.drawText (juce::String (home.rec ? "REC " : "") + (home.playing ? "PLAY" : "STOP"), status, juce::Justification::centredRight);

        r.removeFromTop (4);
        g.setColour (dim);
        g.drawHorizontalLine (r.getY(), (float) r.getX(), (float) r.getRight());
        r.removeFromTop (4);

        // pistes
        auto tracksArea = r.removeFromTop (70);
        const int w = tracksArea.getWidth() / kNumTracks;
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto col = tracksArea.removeFromLeft (w).reduced (2, 0);
            const auto& tr = home.tracks[(size_t) t];

            if (tr.selected)
            {
                g.setColour (txt);
                g.fillRect (col.withHeight (16));
                g.setColour (Colours::screenBg);
            }
            else
                g.setColour (txt);

            g.setFont (screenFont (12.0f, true));
            g.drawText ("TR" + juce::String (t + 1) + " " + tr.type, col.withHeight (16), juce::Justification::centred);

            g.setColour (tr.running ? txt : dim);
            g.setFont (screenFont (13.0f, true));
            g.drawText (tr.clip, col.withTrimmedTop (18).withHeight (18), juce::Justification::centred);

            g.setColour (dim);
            g.setFont (screenFont (11.0f));
            g.drawFittedText (tr.sound, col.withTrimmedTop (36).withHeight (16), juce::Justification::centred, 1);

            // vu-metre
            auto m = col.withTrimmedTop (56).withHeight (6).reduced (4, 0);
            g.setColour (dim.withAlpha (0.4f));
            g.fillRect (m);
            g.setColour (txt);
            g.fillRect (m.withWidth ((int) ((float) m.getWidth() * juce::jlimit (0.0f, 1.0f, tr.meter * 1.6f))));
        }

        // mode des pads
        auto modeLine = r.removeFromTop (18);
        g.setColour (txt);
        g.setFont (screenFont (12.0f));
        g.drawText (home.mode, modeLine, juce::Justification::centredLeft);
        g.setColour (dim);
        g.drawText (home.bank, modeLine, juce::Justification::centredRight);

        // C1-C4
        auto knobs = r.removeFromBottom (34);
        const int kw = knobs.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
        {
            auto k = knobs.removeFromLeft (kw).reduced (2, 0);
            g.setColour (dim);
            g.drawRect (k);
            g.setFont (screenFont (10.5f));
            g.drawText (home.knobNames[(size_t) i], k.removeFromTop (15), juce::Justification::centred);
            g.setColour (txt);
            g.setFont (screenFont (12.5f, true));
            g.drawText (home.knobValues[(size_t) i], k, juce::Justification::centred);
        }
    }

    void Display::paintStepEdit (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (Colours::screenText);
        g.setFont (screenFont (15.0f, true));
        g.drawText (stepEdit.title, r.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (Colours::screenDim);
        g.setFont (screenFont (11.5f));
        g.drawText ("C1-C4 : modifier   EXIT : sortir", r.removeFromBottom (16), juce::Justification::centredLeft);

        auto fields = r.reduced (0, 10);
        const int w = fields.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
        {
            auto f = fields.removeFromLeft (w).reduced (3, 0);
            g.setColour (Colours::screenDim);
            g.drawRect (f);
            g.setFont (screenFont (12.0f));
            g.drawText (stepEdit.names[(size_t) i], f.removeFromTop (22), juce::Justification::centred);
            g.setColour (Colours::screenText);
            g.setFont (screenFont (20.0f, true));
            g.drawFittedText (stepEdit.values[(size_t) i], f, juce::Justification::centred, 1);
        }
    }

    void Display::paintMenu (juce::Graphics& g, juce::Rectangle<int> r)
    {
        const auto txt = Colours::screenText, dim = Colours::screenDim;
        auto& m = *menu;

        g.setColour (txt);
        g.setFont (screenFont (13.0f, true));
        g.drawText (m.title, r.removeFromTop (18), juce::Justification::centredLeft);

        // onglets (la barre defile pour garder l'onglet choisi visible)
        tabAreas.clear();
        if (m.tabs.size() > 1)
        {
            auto tabs = r.removeFromTop (18);
            g.setFont (screenFont (11.0f, true));
            const int nTabs = (int) m.tabs.size();
            auto tabW = [&] (int i) { return juce::jmax (34, (int) (m.tabs[(size_t) i].name.length() * 7.2f) + 10); };

            if (m.tab < tabStart) tabStart = m.tab;
            auto fits = [&] (int from)
            {
                int w = from > 0 ? 12 : 0;
                for (int i = from; i <= m.tab; ++i) w += tabW (i) + 2;
                return w <= tabs.getWidth() - 12;
            };
            while (tabStart < m.tab && ! fits (tabStart)) ++tabStart;
            tabStart = juce::jlimit (0, nTabs - 1, tabStart);

            tabAreas.assign ((size_t) nTabs, {});
            int x = tabs.getX();
            if (tabStart > 0)
            {
                g.setColour (dim);
                g.drawText ("<", x, tabs.getY(), 10, tabs.getHeight(), juce::Justification::centred);
                x += 12;
            }
            for (int i = tabStart; i < nTabs; ++i)
            {
                const int tw = tabW (i);
                if (x + tw > tabs.getRight() - 12 && i > m.tab)
                {
                    g.setColour (dim);
                    g.drawText (">", tabs.getRight() - 10, tabs.getY(), 10, tabs.getHeight(), juce::Justification::centred);
                    break;
                }
                juce::Rectangle<int> tr (x, tabs.getY(), tw, tabs.getHeight());
                if (i == m.tab)
                {
                    g.setColour (txt);
                    g.fillRect (tr);
                    g.setColour (Colours::screenBg);
                }
                else
                    g.setColour (dim);
                g.drawText (m.tabs[(size_t) i].name, tr, juce::Justification::centred);
                tabAreas[(size_t) i] = tr;
                x += tw + 2;
            }
        }
        r.removeFromTop (4);

        // liste
        rowAreas.clear();
        auto& items = m.current().items;
        const int n = (int) items.size();
        m.row = juce::jlimit (0, juce::jmax (0, n - 1), m.row);
        if (m.row < scroll) scroll = m.row;
        if (m.row >= scroll + kVisibleRows) scroll = m.row - kVisibleRows + 1;
        scroll = juce::jlimit (0, juce::jmax (0, n - kVisibleRows), scroll);

        const int rowH = juce::jmin (20, r.getHeight() / kVisibleRows);
        for (int i = scroll; i < juce::jmin (n, scroll + kVisibleRows); ++i)
        {
            auto row = r.removeFromTop (rowH);
            const auto& it = items[(size_t) i];
            const bool sel = i == m.row;

            if (sel)
            {
                g.setColour (txt);
                g.fillRect (row);
            }
            g.setColour (sel ? Colours::screenBg : txt);
            g.setFont (screenFont (13.0f, sel));
            g.drawText ((it.action ? "> " : "  ") + it.label, row.reduced (4, 0), juce::Justification::centredLeft);
            if (it.value)
                g.drawText (it.value(), row.reduced (6, 0), juce::Justification::centredRight);
            rowAreas.push_back ({ i, row });
        }

        // barre de defilement
        if (n > kVisibleRows)
        {
            auto bar = getLocalBounds().reduced (5).removeFromRight (4).withTrimmedTop (44).withTrimmedBottom (8);
            g.setColour (dim.withAlpha (0.5f));
            g.fillRect (bar);
            const int h = bar.getHeight() * kVisibleRows / n;
            const int y = bar.getY() + (bar.getHeight() - h) * scroll / juce::jmax (1, n - kVisibleRows);
            g.setColour (txt);
            g.fillRect (bar.getX(), y, bar.getWidth(), h);
        }
    }

    void Display::mouseDown (const juce::MouseEvent& e)
    {
        if (menu == nullptr)
            return;

        // clic sur les fleches : onglet precedent / suivant
        if (! tabAreas.empty() && e.getPosition().y < 50 && e.getPosition().y > 24)
        {
            if (e.getPosition().x < 30 && tabStart > 0) { if (onTabClicked) onTabClicked (juce::jmax (0, menu->tab - 1)); return; }
            if (e.getPosition().x > getWidth() - 24)    { if (onTabClicked) onTabClicked (juce::jmin ((int) menu->tabs.size() - 1, menu->tab + 1)); return; }
        }

        for (int i = 0; i < (int) tabAreas.size(); ++i)
            if (! tabAreas[(size_t) i].isEmpty() && tabAreas[(size_t) i].contains (e.getPosition()))
            {
                if (onTabClicked) onTabClicked (i);
                return;
            }

        for (auto& [index, area] : rowAreas)
            if (area.contains (e.getPosition()))
            {
                if (onRowClicked) onRowClicked (index);
                return;
            }
    }

    void Display::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        wheelAccum += (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f) * 8.0f;
        while (std::abs (wheelAccum) >= 1.0f)
        {
            const int d = wheelAccum > 0 ? 1 : -1;
            wheelAccum -= (float) d;
            if (onWheel) onWheel (d);
        }
    }
}
