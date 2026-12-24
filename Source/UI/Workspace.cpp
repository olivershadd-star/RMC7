#include "Workspace.h"
#include "Engine/Mfx.h"

namespace mcr7::ui
{
    namespace
    {
        juce::String noteLabel (int n) { return n < 0 ? juce::String ("---") : juce::MidiMessage::getMidiNoteName (n, true, true, 4); }
        bool blackKey (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

        void box (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge) { drawBox (g, r, fill, edge, 2.0f); }
        void smallButton (juce::Graphics& g, juce::Rectangle<int> b, const juce::String& text, bool on) { drawSmallButton (g, b, text, on, true, 11.0f); }
    }

    // ===================================================================== SeqGrid
    void SeqGrid::resized()
    {
        auto r = getLocalBounds().reduced (10, 6);
        head = r.removeFromTop (24);
        foot = r.removeFromBottom (30);
        r.removeFromBottom (6);
        vel = r.removeFromBottom (58);
        r.removeFromBottom (6);
        grid = r;
        // la grille commence apres les noms des lignes et finit avant les boutons de ligne
        auto strip = [] (juce::Rectangle<int>& a) { a.removeFromLeft (kLabelW); a.removeFromRight (kRightW); };
        strip (head); strip (grid); strip (vel);
    }

    int SeqGrid::colAt (int x) const
    {
        if (x < grid.getX() || x >= grid.getRight()) return -1;
        return juce::jlimit (0, 15, (int) ((float) (x - grid.getX()) / colW()));
    }

    int SeqGrid::rowAt (int y) const
    {
        if (y < grid.getY() || y >= grid.getBottom()) return -1;
        return juce::jlimit (0, kRows - 1, (int) ((float) (y - grid.getY()) / rowH()));
    }

    int SeqGrid::stepOfCol (int col) const { return ed.page * kStepsPerPage + col; }
    int SeqGrid::pitchOfRow (int row) const { return juce::jlimit (0, 127, ed.rollBase + (kRows - 1 - row)); }

    bool SeqGrid::findNote (int pitch, int step, int& startStep, int& slot) const
    {
        // la note de cette hauteur qui couvre ce pas (elle peut commencer plus tot)
        const int t = ed.selTrack();
        auto& clip = ed.currentClip (t);
        for (int s = step; s >= juce::jmax (0, step - 32); --s)
        {
            const auto& st = clip.tone[(size_t) s];
            for (int n = 0; n < kNotesPerStep; ++n)
                if (st.note[(size_t) n].load() == pitch)
                {
                    const int lenSteps = juce::jmax (1, ((int) st.len[(size_t) n].load() + 3) / 4);
                    if (step < s + lenSteps) { startStep = s; slot = n; return true; }
                }
        }
        return false;
    }

    void SeqGrid::paint (juce::Graphics& g)
    {
        footBtns.clear(); rowBtns.clear(); labelAreas.clear();
        const int t = ed.selTrack();
        auto& tr = ed.track (t);
        const bool drum = ed.isDrum (t);
        const bool looper = ed.isLooper (t);

        if (looper)
        {
            g.setColour (Colours::textDim);
            g.setFont (panelFont (16.0f, true));
            g.drawFittedText ("PISTE LOOPER : elle joue une boucle audio, pas de pas a programmer.\n"
                              "Onglet SON : enregistrer, charger ou decouper la boucle de ce clip.",
                              getLocalBounds().reduced (40), juce::Justification::centred, 3);
            return;
        }

        auto& clip = ed.currentClip (t);
        const int L = ed.clipLength (t);
        const bool playing = ed.engine.playing.load();
        const int playStep = ed.engine.playStep[(size_t) t].load();
        const float cw = colW(), rh = rowH();
        const int selInst = ed.selInst();

        // ---- en-tete : numeros des pas
        {
            auto lab = head.withX (head.getX() - kLabelW).withWidth (kLabelW - 8);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (11.0f));
            g.drawFittedText (drum ? "clic = poser   clic droit = effacer" : "clic = note   tirer = longueur",
                              lab, juce::Justification::centredLeft, 2, 0.6f);
            for (int c = 0; c < 16; ++c)
            {
                const int s = stepOfCol (c);
                auto b = juce::Rectangle<float> ((float) head.getX() + c * cw + 1.5f, (float) head.getY() + 2.0f, cw - 3.0f, (float) head.getHeight() - 4.0f);
                const bool sel = s == ed.gridStep;
                const bool ph = playing && s == playStep;
                if (sel || ph)
                {
                    g.setColour (sel ? Colours::gold : Colours::accent.withAlpha (0.55f));
                    g.fillRoundedRectangle (b, 2.0f);
                }
                g.setColour (s >= L ? Colours::textFaint.withAlpha (0.5f) : sel ? juce::Colour (0xff111111)
                             : (c % 4 == 0 ? Colours::text : Colours::textFaint));
                g.setFont (panelFont (11.0f, true));
                g.drawText (juce::String (s + 1), b, juce::Justification::centred);
            }
        }

        // ---- lignes
        for (int row = 0; row < kRows; ++row)
        {
            const float y = (float) grid.getY() + row * rh;
            auto label = juce::Rectangle<int> (grid.getX() - kLabelW, (int) y, kLabelW - 8, (int) rh - 2);
            const int inst = row;
            const int pitch = pitchOfRow (row);
            const bool rowSel = drum ? inst == selInst : pitch == ed.gridNote;

            if (drum)
            {
                auto* sm = tr.insts[(size_t) inst].firstSample();
                g.setColour (rowSel ? Colours::accent.withAlpha (0.22f) : juce::Colours::transparentBlack);
                g.fillRoundedRectangle (label.toFloat(), 2.0f);
                g.setColour (Colours::textFaint);
                g.setFont (panelFont (10.0f, true));
                g.drawText (juce::String (inst + 1), label.withWidth (18), juce::Justification::centred);
                g.setColour (rowSel ? Colours::text : Colours::textDim);
                g.setFont (panelFont (12.5f, true));
                g.drawFittedText (sm != nullptr ? sm->name : juce::String ("(vide)"), label.withTrimmedLeft (20), juce::Justification::centredLeft, 1, 0.6f);
            }
            else
            {
                g.setColour (rowSel ? Colours::accent.withAlpha (0.22f) : blackKey (pitch) ? Colours::buttonOff : Colours::panelLight);
                g.fillRoundedRectangle (label.toFloat(), 2.0f);
                g.setColour (pitch % 12 == 0 ? Colours::text : Colours::textDim);
                g.setFont (panelFont (11.5f, pitch % 12 == 0));
                g.drawText (noteLabel (pitch), label.reduced (6, 0), juce::Justification::centredLeft);
            }
            labelAreas.push_back ({ row, label });

            for (int c = 0; c < 16; ++c)
            {
                const int s = stepOfCol (c);
                auto cell = juce::Rectangle<float> ((float) grid.getX() + c * cw + 1.5f, y + 1.0f, cw - 3.0f, rh - 2.0f);
                const bool out = s >= L;
                const bool beat = c % 4 == 0;
                juce::Colour bgc = out ? Colours::panel : (beat ? juce::Colour (0xff1f1d23) : juce::Colour (0xff18171b));
                if (! drum && blackKey (pitch) && ! out) bgc = bgc.darker (0.25f);
                if (playing && s == playStep) bgc = bgc.brighter (0.12f);
                g.setColour (bgc);
                g.fillRoundedRectangle (cell, 2.0f);

                if (drum && ! out)
                {
                    const auto& dc = clip.drum[(size_t) s][(size_t) inst];
                    const int v = dc.vel.load();
                    if (v > 0)
                    {
                        g.setColour (Colours::accent.withAlpha (0.45f + 0.55f * (float) v / 127.0f));
                        g.fillRoundedRectangle (cell, 2.0f);
                        juce::String mark;
                        if (dc.cond.load() > 0) mark = Trig::condName (dc.cond.load());
                        else if (dc.mte.load() > 0) mark = juce::String (100 - (int) dc.mte.load()) + "%";
                        if (dc.sub.load() > 1) mark << (mark.isEmpty() ? "" : " ") << "x" << (int) dc.sub.load();
                        if (mark.isNotEmpty() && cw > 30.0f)
                        {
                            g.setColour (juce::Colours::white.withAlpha (0.9f));
                            g.setFont (panelFont (9.5f, true));
                            g.drawFittedText (mark, cell.reduced (2.0f, 1.0f).toNearestInt(), juce::Justification::bottomLeft, 1, 0.5f);
                        }
                    }
                    if (ed.stepHasLock (clip, s, inst))
                    {
                        g.setColour (Colours::gold);
                        g.fillEllipse (cell.getRight() - 8.0f, cell.getY() + 3.0f, 5.0f, 5.0f);
                    }
                }
                if (s == ed.gridStep && rowSel && ! out)
                {
                    g.setColour (Colours::gold);
                    g.drawRoundedRectangle (cell.reduced (0.5f), 2.0f, 2.0f);
                }
            }

            if (drum)
            {
                auto rb = juce::Rectangle<int> (grid.getRight() + 6, (int) y + 2, kRightW - 8, (int) rh - 4);
                smallButton (g, rb, "VIDER", false);
                rowBtns.push_back ({ inst, rb });
            }
        }

        // ---- notes du piano roll (barres)
        if (! drum)
        {
            for (int s = juce::jmax (0, ed.page * kStepsPerPage - 32); s < juce::jmin (L, (ed.page + 1) * kStepsPerPage); ++s)
            {
                const auto& st = clip.tone[(size_t) s];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    const int pitch = st.note[(size_t) n].load();
                    if (pitch < 0) continue;
                    const int row = kRows - 1 - (pitch - ed.rollBase);
                    const int lenQ = juce::jmax (1, (int) st.len[(size_t) n].load());
                    const float startC = (float) (s - ed.page * kStepsPerPage);
                    const float endC = startC + (float) lenQ / 4.0f;
                    if (endC <= 0.0f || startC >= 16.0f) continue;
                    if (row < 0 || row >= kRows)
                    {
                        // note hors de vue : un petit trait en haut ou en bas
                        if (startC >= 0.0f)
                        {
                            g.setColour (Colours::accent.withAlpha (0.7f));
                            const float yy = row < 0 ? (float) grid.getY() : (float) grid.getBottom() - 3.0f;
                            g.fillRect ((float) grid.getX() + startC * cw + 2.0f, yy, cw - 4.0f, 3.0f);
                        }
                        continue;
                    }
                    const float x0 = (float) grid.getX() + juce::jmax (0.0f, startC) * cw + 2.0f;
                    const float x1 = (float) grid.getX() + juce::jmin (16.0f, endC) * cw - 2.0f;
                    auto bar = juce::Rectangle<float> (x0, (float) grid.getY() + row * rh + 2.0f, juce::jmax (4.0f, x1 - x0), rh - 4.0f);
                    const int v = st.vel[(size_t) n].load();
                    const bool sel = s == ed.gridStep && pitch == ed.gridNote;
                    g.setColour (Colours::accent.withAlpha (0.5f + 0.5f * (float) v / 127.0f));
                    g.fillRoundedRectangle (bar, 2.5f);
                    if (sel)
                    {
                        g.setColour (Colours::gold);
                        g.drawRoundedRectangle (bar.reduced (0.5f), 2.5f, 2.0f);
                    }
                    if (startC >= 0.0f && bar.getWidth() > 26.0f)
                    {
                        juce::String mark;
                        if (st.cond.load() > 0) mark = Trig::condName (st.cond.load());
                        else if (st.prob.load() < 100) mark = juce::String ((int) st.prob.load()) + "%";
                        if (st.sub.load() > 1) mark << (mark.isEmpty() ? "" : " ") << "x" << (int) st.sub.load();
                        if (st.slide.load()) mark << (mark.isEmpty() ? "" : " ") << "~";
                        g.setColour (juce::Colours::white);
                        g.setFont (panelFont (9.5f, true));
                        g.drawFittedText (mark, bar.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.5f);
                    }
                    if (startC >= 0.0f && ed.stepHasLock (clip, s, -1))
                    {
                        g.setColour (Colours::gold);
                        g.fillEllipse (bar.getX() + 3.0f, bar.getY() + 2.0f, 5.0f, 5.0f);
                    }
                }
            }
        }

        // ---- velocites
        {
            auto lab = juce::Rectangle<int> (vel.getX() - kLabelW, vel.getY(), kLabelW - 8, vel.getHeight());
            g.setColour (Colours::textDim);
            g.setFont (panelFont (11.0f, true));
            juce::String who = drum ? (tr.insts[(size_t) selInst].firstSample() != nullptr ? tr.insts[(size_t) selInst].firstSample()->name
                                                                                          : juce::String ("PAD ") + juce::String (selInst + 1))
                                    : juce::String ("NOTES");
            g.drawFittedText ("VELOCITE\n" + who, lab, juce::Justification::centredLeft, 2, 0.6f);
            g.setColour (juce::Colour (0xff18171b));
            g.fillRoundedRectangle (vel.toFloat(), 2.0f);
            for (int c = 0; c < 16; ++c)
            {
                const int s = stepOfCol (c);
                if (s >= L) continue;
                int v = 0;
                if (drum) v = clip.drum[(size_t) s][(size_t) selInst].vel.load();
                else
                {
                    const auto& st = clip.tone[(size_t) s];
                    for (int n = 0; n < kNotesPerStep; ++n) if (st.note[(size_t) n].load() >= 0) v = juce::jmax (v, (int) st.vel[(size_t) n].load());
                }
                if (v <= 0) continue;
                const float h = (float) (vel.getHeight() - 4) * (float) v / 127.0f;
                g.setColour (s == ed.gridStep ? Colours::gold : Colours::gold.withAlpha (0.65f));
                g.fillRoundedRectangle ((float) vel.getX() + c * cw + cw * 0.2f, (float) vel.getBottom() - 2.0f - h, cw * 0.6f, h, 2.0f);
            }
        }

        // ---- pied : pages, longueur, debut/fin, octave
        {
            auto f = foot;
            const int pages = ed.numPages (t);
            for (int p = 0; p < pages; ++p)
            {
                auto b = f.removeFromLeft (70).reduced (2, 1);
                smallButton (g, b, juce::String (p * 16 + 1) + "-" + juce::String (p * 16 + 16), p == ed.page);
                footBtns.push_back ({ 100 + p, b });
            }
            f.removeFromLeft (14);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (11.0f, true));
            g.drawText ("LONGUEUR", f.removeFromLeft (70), juce::Justification::centredRight);
            auto minus = f.removeFromLeft (28).reduced (2, 1);
            smallButton (g, minus, "-", false); footBtns.push_back ({ 1, minus });
            g.setColour (Colours::text);
            g.setFont (panelFont (14.0f, true));
            g.drawText (juce::String (L), f.removeFromLeft (40), juce::Justification::centred);
            auto plus = f.removeFromLeft (28).reduced (2, 1);
            smallButton (g, plus, "+", false); footBtns.push_back ({ 2, plus });
            if (! drum)
            {
                f.removeFromLeft (10);
                auto down = f.removeFromLeft (70).reduced (2, 1);
                smallButton (g, down, "OCTAVE -", false); footBtns.push_back ({ 4, down });
                auto up = f.removeFromLeft (70).reduced (2, 1);
                smallButton (g, up, "OCTAVE +", false); footBtns.push_back ({ 5, up });
            }
            auto follow = foot.withTrimmedLeft (foot.getWidth() - 160);
            g.setColour (Colours::textFaint);
            g.setFont (panelFont (11.0f));
            g.drawFittedText ("CLIP " + juce::String (tr.currentClip.load() + 1).paddedLeft ('0', 2) + "   Ctrl+Z = annuler",
                              follow, juce::Justification::centredRight, 1, 0.6f);
        }
    }

    void SeqGrid::footAction (int code, bool right)
    {
        const int t = ed.selTrack();
        auto& clip = ed.currentClip (t);
        if (code >= 100) { ed.page = juce::jlimit (0, ed.numPages (t) - 1, code - 100); repaint(); return; }
        switch (code)
        {
            case 1:
            case 2:
            {
                const int d = (code == 1 ? -1 : 1) * (right ? 16 : 1);
                ed.pushUndo (t);
                const int L = juce::jlimit (1, kMaxSteps, clip.settings.get (ClipP::StepLen) + d);
                clip.settings.set (clipDefs, ClipP::StepLen, L);
                ed.popup ("LONGUEUR", juce::String (L) + " PAS", 700);
                break;
            }
            case 4: ed.rollBase = juce::jmax (0, ed.rollBase - 12); break;
            case 5: ed.rollBase = juce::jmin (127 - kRows + 1, ed.rollBase + 12); break;
            default: break;
        }
        repaint();
    }

    void SeqGrid::setVelAt (juce::Point<int> p)
    {
        const int c = juce::jlimit (0, 15, (int) ((float) (p.x - vel.getX()) / colW()));
        const int s = stepOfCol (c);
        const int t = ed.selTrack();
        if (s >= ed.clipLength (t)) return;
        const int v = juce::jlimit (1, 127, (int) std::lround (127.0f * (float) (vel.getBottom() - p.y) / (float) vel.getHeight()));
        auto& clip = ed.currentClip (t);
        if (ed.isDrum (t))
        {
            auto& dc = clip.drum[(size_t) s][(size_t) ed.selInst()];
            if (dc.vel.load() > 0) dc.vel.store ((uint8_t) v);
        }
        else
        {
            auto& st = clip.tone[(size_t) s];
            for (int n = 0; n < kNotesPerStep; ++n) if (st.note[(size_t) n].load() >= 0) st.vel[(size_t) n].store ((uint8_t) v);
        }
        ed.popup ("VELOCITE PAS " + juce::String (s + 1), juce::String (v), 500);
    }

    void SeqGrid::paintAt (juce::Point<int> p)
    {
        const int c = colAt (p.x), row = rowAt (p.y);
        if (c < 0 || row < 0) return;
        const int t = ed.selTrack();
        const int s = stepOfCol (c);
        if (s >= ed.clipLength (t)) return;
        auto& clip = ed.currentClip (t);
        if (ed.isDrum (t))
        {
            auto& dc = clip.drum[(size_t) s][(size_t) row];
            if (drag == Drag::Paint && dc.vel.load() == 0)
            {
                dc.clear();
                dc.vel.store ((uint8_t) ed.project.global.get (GlobalP::PadVelo));
            }
            else if (drag == Drag::Erase) dc.clear();
        }
        else if (drag == Drag::Erase)
        {
            int st, slot;
            if (findNote (pitchOfRow (row), s, st, slot)) clip.tone[(size_t) st].note[(size_t) slot].store (-1);
        }
        else if (drag == Drag::Resize && resizeStep >= 0)
        {
            const int len = juce::jlimit (1, 128, (s - resizeStep + 1) * 4);
            clip.tone[(size_t) resizeStep].len[(size_t) resizeSlot].store ((uint8_t) len);
        }
        repaint();
    }

    void SeqGrid::mouseDown (const juce::MouseEvent& e)
    {
        const auto p = e.getPosition();
        const bool right = e.mods.isPopupMenu();
        const int t = ed.selTrack();
        if (ed.isLooper (t)) return;
        auto& clip = ed.currentClip (t);
        const bool drum = ed.isDrum (t);

        for (auto& [code, b] : footBtns) if (b.contains (p)) { footAction (code, right); return; }
        for (auto& [inst, b] : rowBtns)
            if (b.contains (p))
            {
                ed.pushUndo (t);
                for (int s = 0; s < kMaxSteps; ++s) clip.drum[(size_t) s][(size_t) inst].clear();
                ed.popup ("LIGNE VIDEE", juce::String ("PAD ") + juce::String (inst + 1), 700);
                repaint();
                return;
            }
        for (auto& [row, b] : labelAreas)
            if (b.contains (p))
            {
                if (drum)
                {
                    // choisir l'instrument et l'entendre
                    ed.engine.selectedInst[(size_t) t].store (row);
                    UiEvent ev; ev.kind = UiEvent::NoteOn; ev.track = (int8_t) t; ev.a = (int16_t) row; ev.b = 110;
                    ed.engine.push (ev);
                    auditionInst = row;
                }
                else
                    ed.gridNote = pitchOfRow (row);
                ed.bindStepKnobs();
                repaint();
                return;
            }

        // en-tete : choisir un pas
        if (head.contains (p))
        {
            const int c = colAt (p.x);
            if (c >= 0) { ed.gridStep = stepOfCol (c); ed.bindStepKnobs(); repaint(); }
            return;
        }

        if (vel.contains (p))
        {
            ed.pushUndo (t);
            drag = Drag::Vel;
            setVelAt (p);
            repaint();
            return;
        }

        const int c = colAt (p.x), row = rowAt (p.y);
        if (c < 0 || row < 0) return;
        const int s = stepOfCol (c);
        if (s >= ed.clipLength (t)) return;

        if (drum)
        {
            auto& dc = clip.drum[(size_t) s][(size_t) row];
            ed.engine.selectedInst[(size_t) t].store (row);
            if (right)
            {
                ed.pushUndo (t);
                drag = Drag::Erase;
                dc.clear();
            }
            else if (dc.vel.load() == 0)
            {
                ed.pushUndo (t);
                drag = Drag::Paint;
                dc.clear();
                dc.vel.store ((uint8_t) ed.project.global.get (GlobalP::PadVelo));
                ed.gridStep = s;
            }
            else
                ed.gridStep = s;   // pas deja pose : on le choisit (ses reglages a droite)
        }
        else
        {
            const int pitch = pitchOfRow (row);
            int st, slot;
            const bool found = findNote (pitch, s, st, slot);
            if (right)
            {
                ed.pushUndo (t);
                drag = Drag::Erase;
                if (found) clip.tone[(size_t) st].note[(size_t) slot].store (-1);
            }
            else if (found)
            {
                ed.gridStep = st; ed.gridNote = pitch;
                ed.pushUndo (t);
                drag = Drag::Resize; resizeStep = st; resizeSlot = slot;
            }
            else
            {
                ed.pushUndo (t);
                auto& step = clip.tone[(size_t) s];
                int free = -1;
                for (int n = 0; n < kNotesPerStep && free < 0; ++n) if (step.note[(size_t) n].load() < 0) free = n;
                if (step.isEmpty()) step.clear();
                if (free < 0) free = 0;
                step.note[(size_t) free].store ((int8_t) pitch);
                step.vel[(size_t) free].store ((uint8_t) ed.project.global.get (GlobalP::PadVelo));
                step.len[(size_t) free].store (4);
                ed.gridStep = s; ed.gridNote = pitch;
                drag = Drag::Resize; resizeStep = s; resizeSlot = free;
                // on entend la note
                UiEvent ev; ev.kind = UiEvent::NoteOn; ev.track = (int8_t) t; ev.a = (int16_t) pitch; ev.b = 100;
                ed.engine.push (ev);
                auditionInst = 1000 + pitch;
            }
        }
        ed.bindStepKnobs();
        repaint();
    }

    void SeqGrid::mouseDrag (const juce::MouseEvent& e)
    {
        if (drag == Drag::Vel) { setVelAt (e.getPosition()); repaint(); return; }
        if (drag != Drag::None) paintAt (e.getPosition());
    }

    void SeqGrid::mouseUp (const juce::MouseEvent&)
    {
        drag = Drag::None;
        resizeStep = resizeSlot = -1;
        if (auditionInst >= 0)
        {
            UiEvent ev; ev.kind = UiEvent::NoteOff; ev.track = (int8_t) ed.selTrack();
            ev.a = (int16_t) (auditionInst >= 1000 ? auditionInst - 1000 : auditionInst);
            ed.engine.push (ev);
            auditionInst = -1;
        }
    }

    void SeqGrid::mouseMove (const juce::MouseEvent& e)
    {
        const auto p = e.getPosition();
        const bool drum = ed.isDrum (ed.selTrack());
        juce::String h;
        if (vel.contains (p)) h = "Velocites : glisse la souris de haut en bas sur les barres.";
        else if (head.contains (p)) h = "Clic sur un numero : choisir ce pas (ses reglages s'affichent a droite).";
        else if (grid.contains (p)) h = drum ? "Clic = poser un coup (ou choisir le pas)   clic droit = effacer   glisser = peindre / gommer   molette = velocite"
                                             : "Clic = poser une note, tirer vers la droite = la rallonger   clic droit = effacer   molette = velocite";
        else if (foot.contains (p)) h = "Pages de 16 pas, longueur du clip (clic droit sur - / + : 16 pas d'un coup), debut et fin de la lecture.";
        else if (p.x < grid.getX()) h = drum ? "Clic sur un nom : choisir l'instrument et l'entendre." : "Clic sur une note : la choisir. Molette : monter ou descendre le clavier.";
        else h = "VIDER : efface toute la ligne de cet instrument.";
        setTooltip (h);
    }

    void SeqGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        const auto p = e.getPosition();
        const int d = (w.deltaY > 0.0f) ? 1 : (w.deltaY < 0.0f ? -1 : 0);
        if (d == 0) return;
        const int t = ed.selTrack();
        auto& clip = ed.currentClip (t);
        if (! ed.isDrum (t) && p.x < grid.getX())
        {
            ed.rollBase = juce::jlimit (0, 127 - kRows + 1, ed.rollBase + d * 2);
            repaint();
            return;
        }
        const int c = colAt (p.x), row = rowAt (p.y);
        if (c < 0 || row < 0) return;
        const int s = stepOfCol (c);
        if (ed.isDrum (t))
        {
            auto& dc = clip.drum[(size_t) s][(size_t) row];
            if (dc.vel.load() == 0) return;
            dc.vel.store ((uint8_t) juce::jlimit (1, 127, (int) dc.vel.load() + d * 6));
            ed.popup ("VELOCITE", juce::String ((int) dc.vel.load()), 500);
        }
        else
        {
            int st, slot;
            if (! findNote (pitchOfRow (row), s, st, slot)) return;
            auto& v = clip.tone[(size_t) st].vel[(size_t) slot];
            v.store ((uint8_t) juce::jlimit (1, 127, (int) v.load() + d * 6));
            ed.popup ("VELOCITE", juce::String ((int) v.load()), 500);
        }
        repaint();
    }

    // ===================================================================== TrackStrip
    void TrackStrip::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool sel = t == ed.selTrack();
        auto& tr = ed.track (t);
        g.setColour (sel ? juce::Colour (0xff2a1418) : Colours::panelLight);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (sel ? Colours::accent : Colours::panelEdge);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (Colours::track (t));
        g.fillRect (r.getX(), r.getY() + 1.0f, 5.0f, r.getHeight() - 2.0f);

        auto in = getLocalBounds().reduced (12, 6).withTrimmedRight (32);
        const auto tn = ed.typeName (t);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f, true));
        const int q = tr.queuedClip.load();
        juce::String clipTxt = q == -2 ? "STOP >" : q >= 0 ? "> CLIP " + juce::String (q + 1) : (tr.running.load() ? "CLIP " + juce::String (tr.currentClip.load() + 1) : "ARRETEE");
        g.drawFittedText (juce::String (t + 1).paddedLeft ('0', 2) + " . " + tn + "   " + clipTxt, in.removeFromTop (14), juce::Justification::centredLeft, 1, 0.6f);
        const auto sound = ed.soundName (t);
        g.setColour (Colours::text);
        g.setFont (panelFont (17.0f, true));
        g.drawFittedText (sound, in.removeFromTop (24), juce::Justification::centredLeft, 1, 0.6f);
        auto m = in.removeFromTop (6).withWidth (juce::jmin (in.getWidth(), 150)).toFloat();
        g.setColour (Colours::panelEdge);
        g.fillRect (m);
        g.setColour (Colours::gold);
        g.fillRect (m.withWidth (m.getWidth() * juce::jlimit (0.0f, 1.0f, ed.engine.meter[(size_t) t].load() * 1.6f)));

        // S / M
        const bool muted = ! tr.running.load();
        bool soloed = tr.running.load();
        for (int o = 0; o < kNumTracks; ++o) if (o != t && ed.track (o).running.load()) soloed = false;
        sBox = juce::Rectangle<int> (getWidth() - 32, 8, 24, 20);
        mBox = juce::Rectangle<int> (getWidth() - 32, getHeight() - 28, 24, 20);
        box (g, sBox.toFloat(), soloed ? Colours::gold : Colours::panelEdge, soloed ? Colours::gold : Colours::buttonEdge);
        box (g, mBox.toFloat(), muted ? Colours::gold : Colours::panelEdge, muted ? Colours::gold : Colours::buttonEdge);
        g.setFont (panelFont (11.0f, true));
        g.setColour (soloed ? juce::Colour (0xff111111) : Colours::text);
        g.drawText ("S", sBox, juce::Justification::centred);
        g.setColour (muted ? juce::Colour (0xff111111) : Colours::text);
        g.drawText ("M", mBox, juce::Justification::centred);
    }

    void TrackStrip::mouseDown (const juce::MouseEvent& e)
    {
        if (sBox.contains (e.getPosition())) { ed.control.toggleSolo (t); return; }
        if (mBox.contains (e.getPosition())) { ed.control.toggleMute (t); return; }
        ed.selectTrack (t);
        if (e.mods.isPopupMenu()) ed.showTrackTypeMenu (t);
        if (auto* p = getParentComponent()) p->repaint();
    }

    // ===================================================================== ClipGrid
    juce::Rectangle<int> ClipGrid::cell (int i) const
    {
        auto r = getLocalBounds().withTrimmedTop (18);
        const float w = (float) r.getWidth() / 8.0f, h = (float) r.getHeight() / 2.0f;
        return juce::Rectangle<float> ((float) r.getX() + (float) (i % 8) * w + 2.0f, (float) r.getY() + (float) (i / 8) * h + 2.0f, w - 4.0f, h - 4.0f).toNearestInt();
    }

    void ClipGrid::paint (juce::Graphics& g)
    {
        const int t = ed.selTrack();
        auto& tr = ed.track (t);
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f, true));
        g.drawText ("CLIPS DE LA PISTE " + juce::String (t + 1), getLocalBounds().removeFromTop (18), juce::Justification::centredLeft);
        for (int i = 0; i < kClipsPerTrack; ++i)
        {
            const bool cur = tr.currentClip.load() == i;
            const bool queued = tr.queuedClip.load() == i;
            const bool content = tr.clips[(size_t) i].hasContent();
            juce::Colour c = Colours::buttonOff;
            if (cur && tr.running.load()) c = Colours::accent;
            else if (queued) c = PanelButton::blinkPhase ? Colours::accent : Colours::buttonOff;
            else if (content) c = juce::Colour (0xff5a2a30);
            auto b = cell (i);
            box (g, b.toFloat(), c, cur ? Colours::gold : Colours::buttonEdge);
            g.setColour (cur && tr.running.load() ? juce::Colours::white : Colours::textDim);
            g.setFont (panelFont (10.0f, true));
            g.drawText (juce::String (i + 1), b, juce::Justification::centred);
        }
    }

    void ClipGrid::menu (int i)
    {
        const int t = ed.selTrack();
        const juce::String id = "act.clip." + juce::String (i);
        juce::PopupMenu pm;
        pm.addSectionHeader ("CLIP " + juce::String (i + 1));
        pm.addItem (1, "Recopier ici le clip en cours", ed.track (t).currentClip.load() != i);
        pm.addItem (2, "Vider ce clip");
        pm.addSeparator();
        pm.addItem (3, "Assigner au controleur...");
        pm.addItem (4, "Oublier la commande", ed.control.mappingFor (id) != nullptr);
        auto* e = &ed;
        pm.showMenuAsync ({}, [e, t, i, id] (int r)
        {
            auto& tr = e->track (t);
            if (r == 1) { tr.clips[(size_t) i].copyFrom (e->currentClip (t)); e->popup ("CLIP " + juce::String (i + 1), "recopie du clip " + juce::String (tr.currentClip.load() + 1)); }
            else if (r == 2) { if (tr.currentClip.load() == i) e->pushUndo (t); tr.clips[(size_t) i].clear(); e->popup ("CLIP " + juce::String (i + 1), "vide"); }
            else if (r == 3) e->control.beginLearn (id);
            else if (r == 4) e->control.forget (id);
        });
    }

    void ClipGrid::mouseDown (const juce::MouseEvent& e)
    {
        for (int i = 0; i < kClipsPerTrack; ++i)
            if (cell (i).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu()) menu (i);
                else ed.control.launchClip (ed.selTrack(), i);
                repaint();
                return;
            }
    }

    // ===================================================================== SceneGrid
    juce::Rectangle<int> SceneGrid::cell (int i) const
    {
        auto r = getLocalBounds().withTrimmedTop (18);
        const float w = (float) r.getWidth() / 8.0f, h = (float) r.getHeight() / 2.0f;
        return juce::Rectangle<float> ((float) r.getX() + (float) (i % 8) * w + 2.0f, (float) r.getY() + (float) (i / 8) * h + 2.0f, w - 4.0f, h - 4.0f).toNearestInt();
    }

    void SceneGrid::paint (juce::Graphics& g)
    {
        g.setColour (Colours::textDim);
        g.setFont (panelFont (11.0f, true));
        g.drawText ("SCENES", getLocalBounds().removeFromTop (18), juce::Justification::centredLeft);
        for (int i = 0; i < kNumScenes; ++i)
        {
            const auto& sc = ed.project.scenes[(size_t) i];
            const bool cur = ed.project.currentScene.load() == i, used = sc.used.load();
            auto b = cell (i);
            box (g, b.toFloat(), cur && used ? Colours::gold : used ? juce::Colour (0xff54451f) : Colours::buttonOff, cur ? Colours::gold : Colours::buttonEdge);
            g.setColour (cur && used ? juce::Colour (0xff111111) : used ? Colours::text : Colours::textFaint);
            g.setFont (panelFont (11.0f, true));
            g.drawText (juce::String (i + 1), b, juce::Justification::centred);
        }
    }

    void SceneGrid::menu (int i)
    {
        auto& sc = ed.project.scenes[(size_t) i];
        juce::PopupMenu pm;
        pm.addSectionHeader ("SCENE " + juce::String (i + 1));
        pm.addItem (1, "Memoriser ici ce qui joue");
        pm.addItem (2, "Effacer la scene", sc.used.load());
        juce::PopupMenu bars;
        for (int b : { 1, 2, 4, 8, 16, 32, 64 }) bars.addItem (100 + b, juce::String (b) + (b > 1 ? " mesures" : " mesure"), true, sc.bars.load() == b);
        pm.addSubMenu ("Duree dans l'enchainement", bars, sc.used.load());
        pm.addSeparator();
        const juce::String id = "act.scene." + juce::String (i);
        pm.addItem (3, "Assigner au controleur...");
        pm.addItem (4, "Oublier la commande", ed.control.mappingFor (id) != nullptr);
        auto* e = &ed;
        pm.showMenuAsync ({}, [e, i, id] (int r)
        {
            auto& s2 = e->project.scenes[(size_t) i];
            if (r == 1) { e->project.storeScene (i); e->popup ("SCENE " + juce::String (i + 1), "memorisee"); }
            else if (r == 2) { s2.clear(); if (e->project.currentScene.load() == i) e->project.currentScene.store (-1); }
            else if (r == 3) e->control.beginLearn (id);
            else if (r == 4) e->control.forget (id);
            else if (r >= 100) s2.bars.store ((int8_t) (r - 100));
        });
    }

    void SceneGrid::mouseDown (const juce::MouseEvent& e)
    {
        for (int i = 0; i < kNumScenes; ++i)
        {
            if (! cell (i).contains (e.getPosition())) continue;
            if (e.mods.isPopupMenu()) { menu (i); return; }
            if (! ed.project.scenes[(size_t) i].used.load())
            {
                // case vide : on y range l'etat actuel des pistes
                ed.project.storeScene (i);
                ed.project.currentScene.store (i);
                ed.popup ("SCENE " + juce::String (i + 1), "memorisee ici", 1200);
            }
            else
            {
                ed.control.action ("act.scene." + juce::String (i), true);
                ed.popup ("SCENE " + juce::String (i + 1), ed.engine.playing.load() ? "a la mesure suivante" : "rappelee", 900);
            }
            repaint();
            return;
        }
    }

    // ===================================================================== LockList
    void LockList::paint (juce::Graphics& g)
    {
        removeAreas.clear();
        auto r = getLocalBounds();
        const int t = ed.selTrack();
        if (ed.gridStep < 0 || ed.isLooper (t))
        {
            g.setColour (Colours::textFaint);
            g.setFont (panelFont (11.5f));
            g.drawFittedText ("Choisis un pas dans la grille.", r, juce::Justification::topLeft, 2);
            return;
        }
        auto& clip = ed.currentClip (t);
        auto& tr = ed.track (t);
        const bool drum = ed.isDrum (t);
        int shown = 0;
        for (int l = 0; l < kMotionLanes; ++l)
        {
            auto& lane = clip.motion[(size_t) l];
            if (! lane.lock.load() || lane.kind.load() == Motion::None) continue;
            const int v = lane.v[(size_t) ed.gridStep].load();
            if (v == Motion::kEmpty) continue;
            const int kind = lane.kind.load(), prm = lane.param.load(), inst = lane.inst.load();
            if (drum && kind == Motion::DrumInst && inst != ed.selInst()) continue;
            juce::String name, val;
            switch (kind)
            {
                case Motion::ToneCommon: name = toneDefs[prm].name; val = formatParam (toneDefs[prm], v); break;
                case Motion::TrackMix:   name = trackDefs[prm].name; val = formatParam (trackDefs[prm], v); break;
                case Motion::DrumInst:   name = "PAD " + juce::String (inst + 1) + " . " + drumDefs[prm].name; val = formatParam (drumDefs[prm], v); break;
                case Motion::ToneMfx:
                case Motion::KitMfx:
                {
                    const auto& ti = Mfx::info ((kind == Motion::ToneMfx ? tr.tone.mfx : tr.kitMfx).type.load());
                    name = "EFFET . " + juce::String (ti.params[prm].name);
                    val = formatParam (ti.params[prm], v);
                    break;
                }
                case Motion::Partial:    name = "PARTIEL " + juce::String (inst + 1) + " . " + partialDefs[prm].name;
                                         val = inst == ed.control.selPartial.load() ? ed.control.format ({ ParamRef::Part, prm }, v) : formatParam (partialDefs[prm], v); break;
                case Motion::SamplerP:   name = samplerDefs[prm].name; val = ed.control.format ({ ParamRef::Smp, prm }, v); break;
                default: break;
            }
            auto row = r.removeFromTop (26);
            if (row.getBottom() > getHeight()) break;
            box (g, row.reduced (0, 2).toFloat(), Colours::buttonOff, Colours::buttonEdge);
            auto x = row.removeFromRight (24).reduced (3, 5);
            g.setColour (Colours::textDim);
            g.setFont (panelFont (12.0f, true));
            g.drawText ("x", x, juce::Justification::centred);
            removeAreas.push_back ({ l, x.expanded (3) });
            g.setColour (Colours::gold);
            g.drawText (val, row.removeFromRight (70).reduced (4, 0), juce::Justification::centredRight);
            g.setColour (Colours::text);
            g.setFont (panelFont (12.0f));
            g.drawFittedText (name, row.reduced (8, 0), juce::Justification::centredLeft, 1, 0.6f);
            ++shown;
        }
        if (shown == 0)
        {
            g.setColour (Colours::textFaint);
            g.setFont (panelFont (11.5f));
            g.drawFittedText ("Aucun. Allume LOCKS, puis tourne n'importe quel potard : il ne vaudra que pour ce pas.",
                              r, juce::Justification::topLeft, 3);
        }
    }

    void LockList::mouseDown (const juce::MouseEvent& e)
    {
        for (auto& [l, b] : removeAreas)
            if (b.contains (e.getPosition()))
            {
                const int t = ed.selTrack();
                ed.pushUndo (t);
                ed.clearLock (ed.currentClip (t).motion[(size_t) l], ed.gridStep);
                repaint();
                return;
            }
    }

    // ===================================================================== BpmBox
    void BpmBox::paint (juce::Graphics& g)
    {
        box (g, getLocalBounds().toFloat(), juce::Colour (0xff17161a), Colours::buttonEdge);
        g.setColour (Colours::text);
        g.setFont (panelFont (24.0f, true));
        g.drawText (juce::String (ed.engine.currentBpm.load(), 0), getLocalBounds(), juce::Justification::centred);
    }

    void BpmBox::setBpm (int v)
    {
        ed.project.global.set (globalDefs, GlobalP::Bpm, v);
        repaint();
    }

    void BpmBox::mouseDown (const juce::MouseEvent&) { startBpm = ed.project.global.get (GlobalP::Bpm); }
    void BpmBox::mouseDrag (const juce::MouseEvent& e) { setBpm (startBpm - e.getDistanceFromDragStartY() / 3); }
    void BpmBox::mouseDoubleClick (const juce::MouseEvent&) { ed.control.tapTempo(); }
    void BpmBox::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        wheelAcc += w.deltaY * 10.0f;
        while (std::abs (wheelAcc) >= 1.0f)
        {
            const int d = wheelAcc > 0 ? 1 : -1;
            wheelAcc -= (float) d;
            setBpm (ed.project.global.get (GlobalP::Bpm) + d);
        }
    }
}
