#include "Widgets.h"
#include "PluginEditor.h"

namespace mcr7::ui
{
    void drawBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float radius)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, radius);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    void drawSmallButton (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& text, bool on, bool enabled, float font)
    {
        drawBox (g, b.toFloat(), on ? Colours::accent : Colours::buttonOff, on ? Colours::accent : Colours::buttonEdge);
        g.setColour (! enabled ? Colours::textFaint : on ? juce::Colours::white : Colours::text);
        g.setFont (panelFont (font, true));
        g.drawFittedText (text, b.reduced (4, 0), juce::Justification::centred, 1, 0.6f);
    }

    // ================================================================== PanelButton
    bool PanelButton::blinkPhase = false;

    void PanelButton::paint (juce::Graphics& g)
    {
        auto body = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = lit && (! blink || blinkPhase);
        auto fill = on ? ledColour : Colours::buttonOff;
        if (down) fill = fill.brighter (0.18f);
        g.setColour (fill);
        g.fillRoundedRectangle (body, 3.0f);
        const bool wait = learning && blinkPhase;
        if (! on || wait)
        {
            g.setColour (wait ? Colours::gold : Colours::buttonEdge);
            g.drawRoundedRectangle (body.reduced (wait ? 1.0f : 0.5f), 3.0f, wait ? 2.5f : 1.0f);
        }
        if (mapped)
        {
            g.setColour (Colours::gold);
            g.fillEllipse (body.getRight() - 9.0f, body.getY() + 4.0f, 5.0f, 5.0f);
        }
        g.setColour (! isEnabled() ? Colours::textFaint
                     : on ? (ledColour.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff111111) : juce::Colours::white) : Colours::text);
        const auto c = body.getCentre();
        juce::Path p;
        if (symbol == "play")       p.addTriangle (c.x - 6.0f, c.y - 8.0f, c.x - 6.0f, c.y + 8.0f, c.x + 8.0f, c.y);
        else if (symbol == "stop")  p.addRectangle (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
        else if (symbol == "left")  p.addTriangle (c.x + 4.0f, c.y - 6.0f, c.x + 4.0f, c.y + 6.0f, c.x - 5.0f, c.y);
        else if (symbol == "right") p.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 5.0f, c.y);
        else if (symbol == "rec")
        {
            g.setColour (on ? juce::Colours::white : Colours::accent);
            p.addEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
        }
        if (! p.isEmpty()) { g.fillPath (p); return; }
        g.setFont (panelFont (fontSize, true));
        g.drawFittedText (label, body.reduced (5.0f, 1.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
    }

    void PanelButton::mouseDown (const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu() && onRight) { onRight(); return; }
        down = true;
        repaint();
        if (onClick) onClick();
    }

    void PanelButton::mouseUp (const juce::MouseEvent&)
    {
        if (! down) return;
        down = false;
        repaint();
        if (onRelease) onRelease();
    }

    // ================================================================== Dial
    void Dial::refresh()
    {
        auto n = fetch();
        const bool again = n.learning;
        if (again || ! (n == info)) { info = std::move (n); repaint(); }
    }

    void Dial::paintKnob (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 1.0f;
        const auto c = area.getCentre();
        const float start = juce::MathConstants<float>::pi * 1.25f, end = juce::MathConstants<float>::pi * 2.75f;
        const float thick = juce::jmax (3.0f, r * 0.17f);
        const float rr = r - thick * 0.5f;
        g.setColour (Colours::buttonOff);
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        juce::Path back;
        back.addCentredArc (c.x, c.y, rr, rr, 0.0f, start, end, true);
        g.setColour (Colours::buttonEdge);
        g.strokePath (back, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (! info.valid) return;

        const float pos = info.max > info.min ? (float) (info.value - info.min) / (float) (info.max - info.min) : 0.0f;
        const float angle = start + pos * (end - start);
        const bool bipolar = info.min < 0 && info.max > 0;
        const float from = bipolar ? start + (end - start) * (float) (-info.min) / (float) (info.max - info.min) : start;
        juce::Path val;
        val.addCentredArc (c.x, c.y, rr, rr, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle) + 0.001f, true);
        g.setColour (info.locked ? Colours::gold : accent);
        g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path tick;
        const float kr = r - thick - 1.5f;
        tick.addRoundedRectangle (-1.3f, -kr, 2.6f, kr * 0.6f, 1.3f);
        g.setColour (Colours::text);
        g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));

        if (info.ghost >= 0.0f)
        {
            // le potard physique est la : il prendra la main en passant sur la valeur
            const float a = start + info.ghost * (end - start);
            g.setColour (Colours::text);
            g.fillEllipse (c.x + std::sin (a) * rr - 4.0f, c.y - std::cos (a) * rr - 4.0f, 8.0f, 8.0f);
            g.setColour (Colours::panel);
            g.fillEllipse (c.x + std::sin (a) * rr - 2.0f, c.y - std::cos (a) * rr - 2.0f, 4.0f, 4.0f);
        }
    }

    void Dial::paintChoice (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const bool tg = toggle();
        const juce::String txt = info.text;
        const bool isOnOff = tg && info.choices != nullptr && juce::String (info.choices[1]) == "ON";
        const bool on = isOnOff && info.value == info.max;
        drawBox (g, area, on ? accent : Colours::buttonOff, info.locked ? Colours::gold : on ? accent : Colours::buttonEdge);
        g.setColour (on ? (accent.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff111111) : juce::Colours::white) : Colours::text);
        g.setFont (panelFont (juce::jmin (13.0f, area.getHeight() * 0.56f), true));
        auto tr = area.reduced (4.0f, 0.0f);
        if (! tg)
        {
            auto ar = tr.removeFromRight (9.0f);
            juce::Path p;
            const auto c = ar.getCentre();
            p.addTriangle (c.x - 4.0f, c.y - 2.0f, c.x + 4.0f, c.y - 2.0f, c.x, c.y + 3.0f);
            g.fillPath (p);
        }
        g.drawFittedText (txt, tr.toNearestInt(), juce::Justification::centred, 1, 0.55f);
    }

    void Dial::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        if (info.learning && PanelButton::blinkPhase)
        {
            g.setColour (Colours::gold);
            g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 2.5f);
        }

        if (look == Look::Big)
        {
            // potard K1-K8 : gros bouton a gauche, nom et valeur a droite
            drawBox (g, r.reduced (1.0f), Colours::panelLight, Colours::panelEdge, 4.0f);
            auto in = r.reduced (10.0f, 8.0f);
            auto kn = in.removeFromLeft (in.getHeight());
            if (info.valid && info.choices != nullptr) paintChoice (g, kn.withSizeKeepingCentre (kn.getWidth(), 34.0f));
            else paintKnob (g, kn);
            in.removeFromLeft (10.0f);
            g.setColour (info.mapped ? Colours::gold : Colours::textFaint);
            g.setFont (panelFont (12.0f, true));
            g.drawText ("K" + juce::String (info.k + 1) + (info.mapped ? "  MIDI" : ""), in.removeFromTop (17.0f), juce::Justification::centredLeft);
            g.setColour (info.valid ? Colours::textDim : Colours::textFaint);
            g.setFont (panelFont (13.0f, true));
            g.drawFittedText (info.valid ? info.label : juce::String ("-"), in.removeFromTop (22.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.65f);
            if (info.valid)
            {
                g.setColour (info.locked ? Colours::gold : Colours::text);
                g.setFont (panelFont (18.0f, true));
                g.drawFittedText (info.text, in.removeFromTop (26.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
            }
            if (info.ghost >= 0.0f)
            {
                g.setColour (Colours::gold);
                g.setFont (panelFont (10.5f));
                g.drawText ("a reprendre", in, juce::Justification::centredLeft);
            }
            return;
        }

        if (look == Look::Fader)
        {
            auto lab = r.removeFromBottom (18.0f);
            const float cx = r.getCentreX();
            const float pos = info.max > info.min ? (float) (info.value - info.min) / (float) (info.max - info.min) : 0.0f;
            auto tr = r.reduced (0.0f, 9.0f);
            const float y = tr.getBottom() - pos * tr.getHeight();
            g.setColour (Colours::panelEdge);
            g.fillRoundedRectangle (cx - 2.5f, tr.getY(), 5.0f, tr.getHeight(), 2.5f);
            g.setColour (accent);
            g.fillRoundedRectangle (cx - 2.5f, y, 5.0f, tr.getBottom() - y, 2.5f);
            auto cap = juce::Rectangle<float> (cx - 19.0f, y - 8.0f, 38.0f, 16.0f);
            drawBox (g, cap, Colours::buttonEdge, info.locked ? Colours::gold : Colours::textFaint, 2.5f);
            g.setColour (accent);
            g.fillRect (cap.withSizeKeepingCentre (28.0f, 2.5f));
            if (info.mapped) { g.setColour (Colours::gold); g.fillEllipse (cx + 22.0f, tr.getY(), 5.0f, 5.0f); }
            g.setColour (Colours::text);
            g.setFont (panelFont (13.0f, true));
            g.drawText (info.text, lab, juce::Justification::centred);
            return;
        }

        // ---- potard de bloc : nom en haut, bouton, valeur en bas
        auto top = r.removeFromTop (15.0f);
        if (info.k >= 0)
        {
            auto b = top.removeFromLeft (18.0f);
            g.setColour (Colours::gold);
            g.setFont (panelFont (10.0f, true));
            g.drawText ("K" + juce::String (info.k + 1), b, juce::Justification::centred);
        }
        g.setColour (info.valid ? Colours::textDim : Colours::textFaint);
        g.setFont (panelFont (11.5f, true));
        g.drawFittedText (info.label, top.toNearestInt(), juce::Justification::centred, 1, 0.55f);
        if (info.valid && info.choices != nullptr)
        {
            const float h = juce::jmin (26.0f, r.getHeight() - 4.0f);
            paintChoice (g, r.reduced (2.0f, 0.0f).withSizeKeepingCentre (r.getWidth() - 4.0f, h));
        }
        else
        {
            auto vr = r.removeFromBottom (15.0f);
            paintKnob (g, r);
            g.setColour (! info.valid ? Colours::textFaint : info.locked ? Colours::gold : Colours::text);
            g.setFont (panelFont (12.0f, true));
            g.drawFittedText (info.valid ? info.text : juce::String ("-"), vr.toNearestInt(), juce::Justification::centred, 1, 0.6f);
        }
        if (info.mapped) { g.setColour (Colours::gold); g.fillEllipse ((float) getWidth() - 8.0f, 17.0f, 5.0f, 5.0f); }
        if (info.motion)
        {
            // un mouvement est enregistre sur ce reglage
            juce::Path p;
            p.startNewSubPath (3.0f, 24.0f);
            p.quadraticTo (6.0f, 16.0f, 8.5f, 22.0f);
            p.quadraticTo (11.0f, 28.0f, 14.0f, 20.0f);
            g.setColour (Colours::accent);
            g.strokePath (p, juce::PathStrokeType (1.6f));
        }
    }

    void Dial::chooseMenu()
    {
        juce::PopupMenu pm;
        const int n = info.max - info.min + 1;
        for (int i = 0; i < n; ++i)
        {
            if (n > 16 && i > 0 && i % 16 == 0) pm.addColumnBreak();
            pm.addItem (i + 1, info.choices[i], true, info.value == info.min + i);
        }
        juce::Component::SafePointer<Dial> safe (this);
        pm.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (r > 0 && safe != nullptr) { safe->begin(); safe->apply (safe->info.min + r - 1); safe->refresh(); }
        });
    }

    void Dial::mouseDown (const juce::MouseEvent& e)
    {
        refresh();
        dragging = false;
        if (onTouch) onTouch();
        if (e.mods.isPopupMenu()) { menu(); return; }
        if (! info.valid) return;
        dragging = true;
        dragPx = 0;
        lastY = e.getPosition().y;
        dragValue = info.value;
        if (look == Look::Fader || ! (info.choices != nullptr)) begin();
    }

    void Dial::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging || toggle()) return;
        const int y = e.getPosition().y;
        const int dy = lastY - y;
        lastY = y;
        if (dy == 0) return;
        if (dragPx == 0 && info.choices != nullptr) begin();
        dragPx += std::abs (dy);
        const double range = info.max - info.min;
        // course : ~180 pixels pour tout le potard ; Maj = reglage fin ; un choix avance tous les 14 pixels
        double perPx = info.choices != nullptr ? 1.0 / 14.0 : juce::jmax (range / 180.0, 1.0 / 12.0);
        if (look == Look::Fader) perPx = range / juce::jmax (40.0, (double) getHeight() - 36.0);
        if (e.mods.isShiftDown()) perPx *= 0.12;
        dragValue = juce::jlimit ((double) info.min, (double) info.max, dragValue + dy * perPx);
        const int v = (int) std::lround (dragValue);
        if (v != info.value) { apply (v); refresh(); }
    }

    void Dial::mouseUp (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        dragging = false;
        if (info.choices != nullptr && dragPx < 4 && getLocalBounds().contains (e.getPosition()))
        {
            if (toggle()) { begin(); apply (info.value == info.min ? info.max : info.min); refresh(); }
            else chooseMenu();
        }
    }

    void Dial::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (! info.valid || info.choices != nullptr || e.mods.isPopupMenu()) return;
        apply (info.def);
        refresh();
        dragValue = info.value;
    }

    void Dial::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        refresh();
        if (! info.valid) return;
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastWheel > 600) begin();
        lastWheel = now;
        wheelAcc += w.deltaY * (w.isReversed ? -1.0f : 1.0f) * 6.0f;
        const int range = info.max - info.min;
        const int step = info.choices != nullptr || e.mods.isShiftDown() ? 1 : juce::jmax (1, range / 64);
        while (std::abs (wheelAcc) >= 1.0f)
        {
            const int d = wheelAcc > 0.0f ? 1 : -1;
            wheelAcc -= (float) d;
            apply (juce::jlimit (info.min, info.max, info.value + d * step));
            refresh();
        }
    }

    // ================================================================== ParamDial
    ParamRef ParamDial::ref() const { return kIndex >= 0 ? ed.kSlots[(size_t) kIndex].ref : slot.ref; }
    juce::String ParamDial::target() const { return kIndex >= 0 ? "k." + juce::String (kIndex) : ed.control.toId (slot.ref); }

    DialInfo ParamDial::fetch()
    {
        DialInfo i;
        auto& c = ed.control;
        const auto r = ref();
        i.label = kIndex >= 0 ? ed.kSlots[(size_t) kIndex].label : slot.label;
        if (mapGen != c.mapGeneration || mapRef != r)
        {
            mapGen = c.mapGeneration;
            mapRef = r;
            targetCache = target();
            mappedCache = c.mappingFor (targetCache) != nullptr;
        }
        i.mapped = mappedCache;
        i.learning = kIndex >= 0 ? (c.learnK == kIndex || c.learnTarget == targetCache) : (c.learnTarget.isNotEmpty() && c.learnTarget == targetCache);
        i.k = kIndex;
        ParamDef d;
        if (! c.describe (r, d)) return i;
        i.valid = true;
        i.min = d.min; i.max = d.max; i.def = d.def;
        if (d.fmt == Fmt::Choice) i.choices = d.choices;
        i.value = c.shown (r);
        i.text = c.format (r, i.value);
        i.locked = c.lockStep.load() >= 0 && i.value != c.get (r);
        i.motion = c.hasMotion (r);
        if (kIndex >= 0) i.ghost = c.kGhost[(size_t) kIndex];
        else for (int k = 0; k < 8; ++k) if (ed.kSlots[(size_t) k].ref == r) i.k = k;
        return i;
    }

    void ParamDial::begin() { if (ed.control.lockStep.load() >= 0) ed.pushUndo (ed.selTrack()); }

    void ParamDial::apply (int v)
    {
        const auto r = ref();
        ed.control.setUser (r, v);
        if (ed.control.lockStep.load() >= 0 && ed.control.shown (r) != v) ed.popup ("LOCKS", "plus de place : 16 reglages par clip", 1200);
    }

    void ParamDial::menu() { ed.showParamMenu (ref(), kIndex >= 0 ? ed.kSlots[(size_t) kIndex].label : slot.label, target()); }

    // ================================================================== StepDial
    DialInfo StepDial::fetch()
    {
        DialInfo i;
        const auto& b = ed.stepBindings[(size_t) index];
        i.label = ed.stepLabel (index);
        if (! b.valid()) return i;
        i.valid = true;
        i.label = b.name;
        i.min = b.min; i.max = b.max; i.def = b.def;
        i.value = b.get();
        i.text = b.fmt (i.value);
        return i;
    }

    void StepDial::begin() { ed.pushUndo (ed.selTrack()); }
    void StepDial::apply (int v) { if (ed.stepBindings[(size_t) index].valid()) ed.stepBindings[(size_t) index].set (v); }

    // ================================================================== BlockPage
    void BlockPage::refresh()
    {
        const auto s = makeSignature();
        if (s != signature && ! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
        {
            signature = s;
            dials.clear();
            extras.clear();
            blocks.clear();
            build();
            repaint();
        }
        tick();
        for (auto* d : dials) d->refresh();
    }

    juce::Rectangle<int> BlockPage::addBlock (const juce::String& title, const juce::String& pageId, juce::Rectangle<int> r)
    {
        Block b;
        b.title = title; b.pageId = pageId; b.r = r;
        blocks.push_back (std::move (b));
        return r.withTrimmedTop (kHead).reduced (8, 2).withTrimmedBottom (2);
    }

    void BlockPage::addTabs (juce::StringArray names, std::function<int()> get, std::function<void (int)> set)
    {
        auto& b = blocks.back();
        b.tabs = std::move (names);
        b.getTab = std::move (get);
        b.setTab = std::move (set);
        const int w0 = juce::GlyphArrangement::getStringWidthInt (panelFont (13.5f, true), b.title) + 26;
        auto r = b.r.withHeight (kHead).withTrimmedLeft (w0).withTrimmedRight (6).reduced (0, 3);
        const int w = juce::jmin (76, r.getWidth() / juce::jmax (1, b.tabs.size()));
        for (int i = 0; i < b.tabs.size(); ++i) b.tabRects.push_back (r.removeFromLeft (w).reduced (2, 0));
    }

    ParamDial* BlockPage::addDial (juce::Rectangle<int> area, const KSlot& slot, juce::Colour c)
    {
        auto* d = new ParamDial (ed, slot);
        d->accent = c;
        d->setBounds (area);
        const juce::String pid = blocks.empty() ? juce::String() : blocks.back().pageId;
        if (pid.isNotEmpty()) d->onTouch = [this, pid] { ed.setKPage (pid); };
        d->setTooltip ("Glisser haut/bas ou molette = regler   Maj = fin   double-clic = valeur d'origine   clic droit = controleur, mouvement");
        dials.add (d);
        addAndMakeVisible (d);
        return d;
    }

    void BlockPage::addDials (juce::Rectangle<int> area, const std::vector<KSlot>& slots, int cols, int rows, juce::Colour c)
    {
        const float w = (float) area.getWidth() / (float) cols, h = (float) area.getHeight() / (float) rows;
        int i = 0;
        for (auto& s : slots)
        {
            if (i >= cols * rows) break;
            if (s.ref.valid())
                addDial (juce::Rectangle<float> ((float) area.getX() + (float) (i % cols) * w + 1.0f, (float) area.getY() + (float) (i / cols) * h + 1.0f, w - 2.0f, h - 2.0f).toNearestInt(), s, c);
            ++i;
        }
    }

    PanelButton* BlockPage::addButton (juce::Rectangle<int> area, const juce::String& text, std::function<void()> click, const juce::String& help)
    {
        auto* b = new PanelButton (text);
        b->onClick = std::move (click);
        b->setTooltip (help);
        return addView (b, area);
    }

    void BlockPage::paint (juce::Graphics& g)
    {
        for (auto& b : blocks)
        {
            const bool active = b.pageId.isNotEmpty() && ed.control.pageId == b.pageId;
            drawBox (g, b.r.toFloat(), Colours::panelLight, active ? Colours::accent : Colours::panelEdge, 4.0f);
            if (b.title.isEmpty()) continue;
            auto h = b.r.withHeight (kHead);
            g.setColour (active ? Colours::accent : Colours::textFaint);
            g.fillRect (h.getX() + 8, h.getY() + 6, 3, 13);
            g.setColour (active ? Colours::text : Colours::textDim);
            g.setFont (panelFont (13.5f, true));
            g.drawText (b.title, h.withTrimmedLeft (17), juce::Justification::centredLeft);
            if (active && b.tabs.isEmpty())
            {
                g.setColour (Colours::gold);
                g.setFont (panelFont (10.5f, true));
                g.drawText ("K1 - K8", h.withTrimmedRight (8), juce::Justification::centredRight);
            }
            const int cur = b.getTab ? b.getTab() : 0;
            for (int i = 0; i < b.tabs.size(); ++i) drawSmallButton (g, b.tabRects[(size_t) i], b.tabs[i], i == cur, true, 11.0f);
        }
    }

    void BlockPage::mouseDown (const juce::MouseEvent& e)
    {
        for (auto& b : blocks)
        {
            if (! b.r.contains (e.getPosition())) continue;
            const juce::String pid = b.pageId;
            for (int i = 0; i < b.tabs.size(); ++i)
                if (b.tabRects[(size_t) i].contains (e.getPosition())) b.setTab (i);
            if (pid.isNotEmpty()) ed.setKPage (pid);
            repaint();
            return;
        }
    }
}
