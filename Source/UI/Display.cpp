#include "Display.h"

namespace mcr7::ui
{

    namespace
    {
        // une ligne avec un texte a gauche et un a droite : chacun a sa zone, rien ne se chevauche,
        // un texte trop long retrecit (puis se coupe) au lieu de deborder
        void drawPair (juce::Graphics& g, juce::Rectangle<int> r,
                       const juce::String& left, const juce::Font& lf, juce::Colour lc,
                       const juce::String& right, const juce::Font& rf, juce::Colour rc, float rightMax = 0.5f)
        {
            juce::GlyphArrangement ga;
            ga.addLineOfText (rf, right, 0.0f, 0.0f);
            const int need = (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth()) + 4;
            auto rr = r.removeFromRight (juce::jmin (need, (int) ((float) r.getWidth() * rightMax)));
            r.removeFromRight (10);
            g.setFont (rf); g.setColour (rc);
            g.drawFittedText (right, rr, juce::Justification::centredRight, 1, 0.6f);
            g.setFont (lf); g.setColour (lc);
            g.drawFittedText (left, r, juce::Justification::centredLeft, 1, 0.6f);
        }
    }

    // ecran principal : LCD vert-jaune retroeclaire (comme la machine) ; ecran de detail : sombre
    juce::Colour Display::bg() const  { return mode != Mode::Detail ? juce::Colour (0xffb9cf6a) : Colours::screenBg; }
    juce::Colour Display::ink() const { return mode != Mode::Detail ? juce::Colour (0xff1c2410) : Colours::screenText; }
    juce::Colour Display::dim() const { return mode != Mode::Detail ? juce::Colour (0xff55663a) : Colours::screenDim; }

    void Display::showPopup (const juce::String& title, const juce::String& value, int ms)
    {
        popupTitle = title;
        popupValue = value;
        popupUntil = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        repaint();
    }

    void Display::paint (juce::Graphics& g)
    {
        if (mode == Mode::Big)
        {
            tabAreas.clear(); rowAreas.clear(); chipAreas.clear();
            navAreas.clear(); trackAreas.clear(); bankAreas.clear(); itemAreas.clear(); stepAreas.clear(); arrowAreas.clear();
            auto r = getLocalBounds();
            g.setColour (juce::Colour (0xff0d0e0f));
            g.fillRoundedRectangle (r.toFloat(), 6.0f);
            auto in = r.reduced (6);
            g.setColour (bg());
            g.fillRoundedRectangle (in.toFloat(), 3.0f);
            paintBig (g, in.reduced (8, 6));
            return;
        }

        auto r = getLocalBounds();
        g.setColour (Colours::panelEdge);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        auto screen = r.reduced (mode == Mode::Main ? 6 : 5);
        g.setColour (bg());
        g.fillRect (screen);

        if (mode == Mode::Main)
        {
            // leger degrade de retroeclairage
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), (float) screen.getX(), (float) screen.getY(),
                                                     juce::Colours::transparentWhite, (float) screen.getX(), (float) screen.getBottom(), false));
            g.fillRect (screen);
        }

        auto inner = screen.reduced (10, 6);
        tabAreas.clear(); rowAreas.clear(); chipAreas.clear();

        if (mode == Mode::Main)
        {
            if (menu != nullptr)       paintMainMenu (g, inner);
            else if (stepEdit.active)  paintMainStepEdit (g, inner);
            else                       paintMainHome (g, inner);

            if (juce::Time::getMillisecondCounter() < popupUntil)
            {
                auto box = screen.reduced (14, 10);
                g.setColour (bg());
                g.fillRect (box);
                g.setColour (ink());
                g.drawRect (box, 2);
                auto b = box.reduced (10, 6);
                g.setFont (screenFont (14.0f, true));
                g.drawFittedText (popupTitle, b.removeFromTop (22), juce::Justification::centred, 1, 0.6f);
                g.setFont (screenFont (28.0f, true));
                g.drawFittedText (popupValue, b, juce::Justification::centred, 2, 0.5f);
            }
        }
        else
        {
            if (menu != nullptr) paintDetailMenu (g, inner);
            else                 paintDetailHome (g, inner);
        }
    }

    // ================================================================== ecran principal
    void Display::paintCells (juce::Graphics& g, juce::Rectangle<int> area, const std::array<juce::String, 4>& names,
                              const std::array<juce::String, 4>& values, int selected)
    {
        const int w = area.getWidth() / 4;
        for (int i = 0; i < 4; ++i)
        {
            auto c = area.removeFromLeft (w).reduced (3, 0);
            if (i == selected)
            {
                g.setColour (ink());
                g.fillRect (c);
            }
            else
            {
                g.setColour (dim());
                g.drawRect (c);
            }
            g.setColour (i == selected ? bg() : dim());
            g.setFont (screenFont (12.0f, true));
            g.drawFittedText (names[(size_t) i], c.removeFromTop (20).reduced (3, 0), juce::Justification::centred, 1);
            g.setColour (i == selected ? bg() : ink());
            g.setFont (screenFont (18.0f, true));
            g.drawFittedText (values[(size_t) i], c.reduced (3, 0), juce::Justification::centred, 1);
        }
    }

    void Display::paintMainHome (juce::Graphics& g, juce::Rectangle<int> r)
    {
        int sel = 0;
        for (int t = 0; t < kNumTracks; ++t) if (home.tracks[(size_t) t].selected) sel = t;
        const auto& tr = home.tracks[(size_t) sel];

        auto top = r.removeFromTop (20);
        drawPair (g, top, "TR" + juce::String (sel + 1) + " " + tr.type + "  " + tr.clip, screenFont (14.0f, true), ink(),
                  juce::String (home.rec ? "REC " : "") + home.tempo, screenFont (13.0f), ink(), 0.45f);

        // nom du son en grand (VALUE le change)
        auto mid = r.removeFromTop (r.getHeight() - 52);
        g.setColour (dim());
        g.setFont (screenFont (12.0f));
        g.drawFittedText (tr.category, mid.removeFromTop (16), juce::Justification::centredLeft, 1, 0.6f);
        g.setColour (ink());
        g.setFont (screenFont (30.0f, true));
        g.drawFittedText (tr.sound, mid, juce::Justification::centredLeft, 1);

        auto knobs = r.removeFromBottom (48);
        paintCells (g, knobs, home.knobNames, home.knobValues, -1);
    }

    void Display::paintMainMenu (juce::Graphics& g, juce::Rectangle<int> r)
    {
        auto& m = *menu;
        auto top = r.removeFromTop (20);
        g.setColour (ink());
        g.setFont (screenFont (14.0f, true));
        g.drawFittedText (m.title, top, juce::Justification::centredLeft, 1, 0.6f);

        auto sec = r.removeFromTop (24);
        drawPair (g, sec, "< " + m.current().name + " >", screenFont (16.0f, true), ink(),
                  "PAGE " + juce::String (m.page() + 1) + "/" + juce::String (m.numPages()), screenFont (13.0f), ink(), 0.35f);

        std::array<juce::String, 4> names, values;
        int selected = -1;
        for (int i = 0; i < 4; ++i)
            if (auto* it = m.onPage (i))
            {
                names[(size_t) i] = it->label;
                values[(size_t) i] = it->value ? it->value() : juce::String ("[ENTER]");
                if (m.pageFirst() + i == m.row) selected = i;
            }
        paintCells (g, r.reduced (0, 4), names, values, selected);
    }

    void Display::paintMainStepEdit (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (ink());
        g.setFont (screenFont (15.0f, true));
        g.drawFittedText (stepEdit.title, r.removeFromTop (26), juce::Justification::centredLeft, 1, 0.6f);
        paintCells (g, r.reduced (0, 6), stepEdit.names, stepEdit.values, -1);
    }

    // ================================================================== ecran de detail
    void Display::paintDetailHome (juce::Graphics& g, juce::Rectangle<int> r)
    {
        const auto txt = ink(), dm = dim();

        auto top = r.removeFromTop (20);
        drawPair (g, top, home.project, screenFont (15.0f, true), txt,
                  home.position + "   " + home.tempo + "   " + (home.playing ? "PLAY" : "STOP"), screenFont (13.0f), txt, 0.5f);
        r.removeFromTop (6);

        // pistes
        auto tracksArea = r.removeFromTop (r.getHeight() - 30);
        const int w = tracksArea.getWidth() / kNumTracks;
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto col = tracksArea.removeFromLeft (w).reduced (4, 0);
            const auto& tr = home.tracks[(size_t) t];
            g.setColour (tr.selected ? Colours::track (t) : dm.withAlpha (0.6f));
            g.drawRoundedRectangle (col.toFloat(), 5.0f, tr.selected ? 2.0f : 1.0f);

            auto c = col.reduced (8, 6);
            g.setColour (Colours::track (t));
            g.setFont (screenFont (13.0f, true));
            g.drawFittedText ("TRACK " + juce::String (t + 1) + "  " + tr.type, c.removeFromTop (18), juce::Justification::centredLeft, 1, 0.6f);
            g.setColour (txt);
            g.setFont (screenFont (17.0f, true));
            g.drawFittedText (tr.sound, c.removeFromTop (24), juce::Justification::centredLeft, 1);
            g.setColour (dm);
            g.setFont (screenFont (12.0f));
            g.drawFittedText (tr.category, c.removeFromTop (16), juce::Justification::centredLeft, 1, 0.6f);
            g.setColour (tr.running ? txt : dm);
            g.setFont (screenFont (13.0f, true));
            g.drawFittedText (tr.clip, c.removeFromTop (18), juce::Justification::centredLeft, 1, 0.6f);

            auto m = c.removeFromBottom (6);
            g.setColour (dm.withAlpha (0.3f));
            g.fillRect (m);
            g.setColour (Colours::track (t));
            g.fillRect (m.withWidth ((int) ((float) m.getWidth() * juce::jlimit (0.0f, 1.0f, tr.meter * 1.6f))));
        }

        r.removeFromTop (6);
        juce::String knobs = home.bank + " :";
        for (int i = 0; i < 4; ++i) knobs << "  C" << (i + 1) << " " << home.knobNames[(size_t) i] << " " << home.knobValues[(size_t) i];
        drawPair (g, r, home.mode, screenFont (13.0f), txt, knobs, screenFont (13.0f), dm, 0.6f);
    }

    void Display::paintDetailMenu (juce::Graphics& g, juce::Rectangle<int> r)
    {
        auto& m = *menu;
        const auto txt = ink(), dm = dim();

        auto top = r.removeFromTop (20);
        drawPair (g, top, m.title, screenFont (15.0f, true), txt,
                  "clic = choisir   < > ou + - = regler   2e clic ou ENTER = lancer   EXIT ferme", screenFont (12.0f), dm, 0.55f);
        r.removeFromTop (4);

        // cases (partials, couches...)
        if (! chips.empty())
        {
            auto row = r.removeFromTop (22);
            int x = row.getX();
            for (int i = 0; i < (int) chips.size(); ++i)
            {
                const auto& c = chips[(size_t) i];
                juce::Rectangle<int> b (x, row.getY(), 104, row.getHeight());
                g.setColour (c.selected ? txt : dm);
                g.drawRoundedRectangle (b.toFloat().reduced (1.0f), 4.0f, c.selected ? 2.0f : 1.0f);
                if (c.on)
                {
                    g.setColour (Colours::accent);
                    g.fillEllipse ((float) b.getX() + 8.0f, (float) b.getCentreY() - 4.0f, 8.0f, 8.0f);
                }
                g.setColour (c.selected ? txt : dm);
                g.setFont (screenFont (12.0f, true));
                g.drawFittedText (c.text, b.withTrimmedLeft (20), juce::Justification::centredLeft, 1, 0.6f);
                chipAreas.push_back ({ i, b });
                x += 110;
            }
            r.removeFromTop (4);
        }

        // colonne des sections
        auto left = r.removeFromLeft (150);
        const int nTabs = (int) m.tabs.size();
        const int tabH = 18;
        const int visibleTabs = juce::jmax (1, left.getHeight() / tabH);
        if (m.tab < tabScroll) tabScroll = m.tab;
        if (m.tab >= tabScroll + visibleTabs) tabScroll = m.tab - visibleTabs + 1;
        for (int i = tabScroll; i < juce::jmin (nTabs, tabScroll + visibleTabs); ++i)
        {
            auto b = left.removeFromTop (tabH);
            if (i == m.tab)
            {
                g.setColour (txt);
                g.fillRect (b);
            }
            g.setColour (i == m.tab ? bg() : dm);
            g.setFont (screenFont (13.0f, i == m.tab));
            g.drawFittedText (m.tabs[(size_t) i].name, b.reduced (6, 0), juce::Justification::centredLeft, 1, 0.6f);
            tabAreas.push_back ({ i, b });
        }

        // reglages de la section, en 2 colonnes ; la page en cours (C1-C4) est encadree
        r.removeFromLeft (10);
        auto& items = m.current().items;
        const int n = (int) items.size();
        const int rowH = 19;
        const int rowsPerCol = juce::jmax (1, r.getHeight() / rowH);
        const int perView = rowsPerCol * 2;
        if (m.row < rowScroll) rowScroll = (m.row / 4) * 4;
        if (m.row >= rowScroll + perView) rowScroll = ((m.row - perView) / 4 + 1) * 4;
        rowScroll = juce::jlimit (0, juce::jmax (0, n - 1), rowScroll);

        const int colW = r.getWidth() / 2;
        for (int k = 0; k < perView && rowScroll + k < n; ++k)
        {
            const int i = rowScroll + k;
            const int col = k / rowsPerCol, line = k % rowsPerCol;
            juce::Rectangle<int> b (r.getX() + col * colW, r.getY() + line * rowH, colW - 8, rowH);
            const auto& it = items[(size_t) i];
            const bool onPage = i / 4 == m.page();
            const bool sel = i == m.row;

            if (sel) { g.setColour (txt); g.fillRect (b); }
            else if (onPage) { g.setColour (txt.withAlpha (0.12f)); g.fillRect (b); }

            g.setColour (sel ? bg() : (onPage ? txt : dm));
            g.setFont (screenFont (13.0f, sel || onPage));
            juce::String label = it.label;
            if (onPage) label = "C" + juce::String (i % 4 + 1) + " " + label;
            else if (it.action) label = "> " + label;
            else label = "   " + label;
            const auto rowCol = sel ? bg() : (onPage ? txt : dm);
            auto tb = b;
            if (mode == Mode::Big && it.isEditable())
            {
                // fleches < > pour regler a la souris
                auto ar = tb.removeFromRight (44);
                auto minus = ar.removeFromLeft (22).reduced (1, 2), plus = ar.reduced (1, 2);
                for (auto [box, d] : { std::pair<juce::Rectangle<int>, int> { minus, -1 }, { plus, 1 } })
                {
                    g.setColour (sel ? bg().withAlpha (0.25f) : txt.withAlpha (0.12f));
                    g.fillRoundedRectangle (box.toFloat(), 2.0f);
                    g.setColour (rowCol);
                    g.setFont (screenFont (12.0f, true));
                    g.drawText (d < 0 ? "<" : ">", box, juce::Justification::centred);
                    arrowAreas.push_back ({ i, d, box });
                }
            }
            drawPair (g, tb.reduced (5, 0), label, screenFont (13.0f, sel || onPage), rowCol,
                      it.value ? it.value() : juce::String(), screenFont (13.0f, sel || onPage), rowCol, 0.45f);
            rowAreas.push_back ({ i, b });
        }
    }


    // ================================================================== ecran Big (un seul grand ecran, pense pour la souris)
    void Display::paintBig (juce::Graphics& g, juce::Rectangle<int> r)
    {
        const auto txt = ink(), dm = dim();

        // ---- ligne d'etat
        auto top = r.removeFromTop (20);
        drawPair (g, top, home.project, screenFont (14.0f, true), txt,
                  juce::String (home.rec ? "REC   " : "") + home.position + "   " + home.tempo + "   " + (home.playing ? "PLAY" : "STOP"),
                  screenFont (13.0f), txt, 0.55f);
        r.removeFromTop (4);

        // ---- les 4 pistes (clic = choisir la piste)
        auto tb = r.removeFromTop (34);
        const int tw = tb.getWidth() / kNumTracks;
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto b = juce::Rectangle<int> (tb.getX() + t * tw, tb.getY(), tw - 6, tb.getHeight());
            const auto& tr = home.tracks[(size_t) t];
            g.setColour (tr.selected ? txt : txt.withAlpha (0.10f));
            g.fillRoundedRectangle (b.toFloat(), 3.0f);
            g.setColour (Colours::track (t));
            g.fillRect (b.removeFromLeft (5).toFloat());
            const auto c = tr.selected ? bg() : txt;
            auto inner = b.reduced (6, 2);
            auto l1 = inner.removeFromTop (inner.getHeight() / 2);
            drawPair (g, l1, juce::String (t + 1) + "  " + tr.type, screenFont (11.5f, true), c,
                      tr.running ? tr.clip : "STOP", screenFont (11.0f), c, 0.5f);
            g.setColour (c);
            g.setFont (screenFont (13.0f, true));
            g.drawFittedText (tr.sound, inner, juce::Justification::centredLeft, 1, 0.6f);
            trackAreas.push_back ({ t, juce::Rectangle<int> (tb.getX() + t * tw, tb.getY(), tw - 6, tb.getHeight()) });
        }
        r.removeFromTop (5);

        // ---- onglets de navigation
        if (! nav.empty())
        {
            auto nb = r.removeFromTop (24);
            const int nw = nb.getWidth() / (int) nav.size();
            for (int i = 0; i < (int) nav.size(); ++i)
            {
                auto b = juce::Rectangle<int> (nb.getX() + i * nw, nb.getY(), nw - 3, nb.getHeight());
                const bool sel = i == navSel;
                g.setColour (sel ? txt : txt.withAlpha (0.16f));
                g.fillRoundedRectangle (b.toFloat(), 3.0f);
                g.setColour (sel ? bg() : txt);
                g.setFont (screenFont (12.0f, true));
                g.drawFittedText (nav[(size_t) i], b.reduced (3, 0), juce::Justification::centred, 1, 0.6f);
                navAreas.push_back ({ i, b });
            }
            r.removeFromTop (6);
        }

        // ---- pied : mode des pads et boutons C1-C4
        auto foot = r.removeFromBottom (18);
        {
            juce::String knobs = home.bank + " :";
            for (int i = 0; i < 4; ++i) knobs << "  C" << (i + 1) << " " << home.knobNames[(size_t) i] << " " << home.knobValues[(size_t) i];
            drawPair (g, foot, home.mode, screenFont (12.0f), txt, knobs, screenFont (12.0f), dm, 0.62f);
        }
        r.removeFromBottom (4);
        g.setColour (txt.withAlpha (0.35f));
        g.drawHorizontalLine (r.getBottom() + 2, (float) r.getX(), (float) r.getRight());

        // ---- contenu
        if (stepEdit.active)
        {
            g.setColour (txt);
            g.setFont (screenFont (16.0f, true));
            g.drawFittedText (stepEdit.title, r.removeFromTop (26), juce::Justification::centredLeft, 1, 0.6f);
            paintCells (g, r.reduced (0, 10), stepEdit.names, stepEdit.values, -1);
        }
        else if (menu != nullptr)
            paintDetailMenu (g, r);
        else
            paintBrowser (g, r);

        // ---- message passager
        if (juce::Time::getMillisecondCounter() < popupUntil)
        {
            auto b = getLocalBounds().withSizeKeepingCentre (juce::jmin (520, getWidth() - 40), 84);
            g.setColour (bg());
            g.fillRoundedRectangle (b.toFloat(), 6.0f);
            g.setColour (txt);
            g.drawRoundedRectangle (b.toFloat().reduced (1.0f), 6.0f, 2.0f);
            b.reduce (12, 6);
            g.setFont (screenFont (14.0f, true));
            g.drawFittedText (popupTitle, b.removeFromTop (22), juce::Justification::centred, 1, 0.6f);
            g.setFont (screenFont (24.0f, true));
            g.drawFittedText (popupValue, b, juce::Justification::centred, 2, 0.5f);
        }
    }

    void Display::paintBrowser (juce::Graphics& g, juce::Rectangle<int> r)
    {
        const auto txt = ink(), dm = dim();
        const auto& br = browser;

        // ---- titre + boutons ◀ ▶ (banque, son)
        auto head = r.removeFromTop (24);
        auto button = [&] (juce::Rectangle<int> b, const juce::String& text, int what, int delta)
        {
            g.setColour (txt.withAlpha (0.16f));
            g.fillRoundedRectangle (b.toFloat(), 3.0f);
            g.setColour (txt);
            g.setFont (screenFont (12.0f, true));
            g.drawFittedText (text, b, juce::Justification::centred, 1, 0.6f);
            stepAreas.push_back ({ what * 10 + (delta > 0 ? 1 : 0), b });
        };
        auto right = head.removeFromRight (420);
        button (right.removeFromLeft (100).reduced (2, 1), "< BANQUE", 0, -1);
        button (right.removeFromLeft (100).reduced (2, 1), "BANQUE >", 0, 1);
        right.removeFromLeft (20);
        button (right.removeFromLeft (100).reduced (2, 1), "< SON", 1, -1);
        button (right.removeFromLeft (100).reduced (2, 1), "SON >", 1, 1);
        g.setColour (txt);
        g.setFont (screenFont (15.0f, true));
        g.drawFittedText (br.title, head, juce::Justification::centredLeft, 1, 0.6f);
        r.removeFromTop (6);

        if (br.banks.empty())
        {
            g.setColour (dm);
            g.setFont (screenFont (14.0f));
            g.drawFittedText (br.empty, r, juce::Justification::centred, 3, 0.6f);
            return;
        }

        // ---- banques (2 colonnes)
        auto left = r.removeFromLeft (330);
        const int bankH = 19;
        const int perCol = juce::jmax (1, left.getHeight() / bankH);
        const int nBanks = (int) br.banks.size();
        const int bCols = juce::jmax (2, (nBanks + perCol - 1) / perCol);   // assez de colonnes pour tout voir
        const int bw = left.getWidth() / bCols;
        for (int i = 0; i < nBanks && i < perCol * bCols; ++i)
        {
            auto b = juce::Rectangle<int> (left.getX() + (i / perCol) * bw, left.getY() + (i % perCol) * bankH, bw - 6, bankH - 2);
            const bool sel = i == br.bank;
            const bool loaded = i == br.loadedBank;
            if (sel) { g.setColour (txt); g.fillRoundedRectangle (b.toFloat(), 2.0f); }
            else if (loaded) { g.setColour (txt.withAlpha (0.18f)); g.fillRoundedRectangle (b.toFloat(), 2.0f); }
            g.setColour (sel ? bg() : txt);
            g.setFont (screenFont (12.5f, sel || loaded));
            g.drawFittedText (br.banks[(size_t) i], b.reduced (4, 0), juce::Justification::centredLeft, 1, 0.55f);
            bankAreas.push_back ({ i, b });
        }
        r.removeFromLeft (8);
        g.setColour (txt.withAlpha (0.35f));
        g.drawVerticalLine (r.getX() - 4, (float) r.getY(), (float) r.getBottom());

        // ---- sons de la banque (3 colonnes, par pages)
        const int itemH = 19;
        auto pager = r.removeFromBottom (18);
        const int rows = juce::jmax (1, r.getHeight() / itemH);
        const int cols = 4;
        itemsPerPage = rows * cols;
        const int n = (int) br.items.size();
        const int pages = juce::jmax (1, (n + itemsPerPage - 1) / itemsPerPage);
        const int pg = juce::jlimit (0, pages - 1, br.page);
        const int cw = r.getWidth() / cols;
        for (int k = 0; k < itemsPerPage; ++k)
        {
            const int i = pg * itemsPerPage + k;
            if (i >= n) break;
            auto b = juce::Rectangle<int> (r.getX() + (k / rows) * cw, r.getY() + (k % rows) * itemH, cw - 6, itemH - 2);
            const bool cur = br.bank == br.loadedBank && i == br.loadedItem;
            if (cur) { g.setColour (txt); g.fillRoundedRectangle (b.toFloat(), 2.0f); }
            g.setColour (cur ? bg() : txt);
            g.setFont (screenFont (12.5f, cur));
            g.drawFittedText (juce::String (i + 1).paddedLeft ('0', 2) + "  " + br.items[(size_t) i], b.reduced (5, 0),
                              juce::Justification::centredLeft, 1, 0.6f);
            itemAreas.push_back ({ i, b });
        }
        if (pages > 1)
        {
            auto pl = pager.removeFromLeft (80).reduced (2, 0);
            auto pr = pager.removeFromRight (80).reduced (2, 0);
            button (pl, "< PAGE", 2, -1);
            button (pr, "PAGE >", 2, 1);
            g.setColour (dm);
            g.setFont (screenFont (12.0f));
            g.drawText ("PAGE " + juce::String (pg + 1) + " / " + juce::String (pages), pager, juce::Justification::centred);
        }
    }

    // ================================================================== souris
    void Display::mouseDown (const juce::MouseEvent& e)
    {
        const auto pos = e.getPosition();
        for (auto& [i, b] : navAreas)   if (b.contains (pos)) { if (onNavClicked) onNavClicked (i); return; }
        for (auto& [i, b] : trackAreas)
            if (b.contains (pos))
            {
                // clic droit sur une piste : choix du type (TONE / DRUM / LOOPER / SAMPLER)
                if (e.mods.isPopupMenu() && onTrackRightClicked) onTrackRightClicked (i);
                else if (onTrackClicked) onTrackClicked (i);
                return;
            }
        for (auto& a : arrowAreas)      if (a.r.contains (pos)) { if (onRowValue) onRowValue (a.row, a.delta); return; }
        if (menu == nullptr && ! stepEdit.active)
        {
            for (auto& [code, b] : stepAreas)
                if (b.contains (pos)) { if (onBrowseStep) onBrowseStep (code / 10, code % 10 == 1 ? 1 : -1); return; }
            for (auto& [i, b] : bankAreas) if (b.contains (pos)) { if (onBankClicked) onBankClicked (i); return; }
            for (auto& [i, b] : itemAreas) if (b.contains (pos)) { if (onItemClicked) onItemClicked (i); return; }
        }
        for (auto& [i, b] : chipAreas)
            if (b.contains (e.getPosition())) { if (onChipClicked) onChipClicked (i); return; }
        if (menu == nullptr)
            return;
        for (auto& [i, b] : tabAreas)
            if (b.contains (e.getPosition())) { if (onTabClicked) onTabClicked (i); return; }
        for (auto& [i, b] : rowAreas)
            if (b.contains (e.getPosition())) { if (onRowClicked) onRowClicked (i); return; }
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
