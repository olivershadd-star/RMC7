#include "PluginEditor.h"

// Edition du sequenceur : pas, LOCKS, copier / coller, generateurs, annuler.

namespace mcr7::ui
{
    namespace
    {
        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }
    }

    void MCR7Editor::pushUndo (int t)
    {
        Undo u;
        u.track = t;
        u.clip = track (t).currentClip.load();
        u.data = std::make_unique<Clip>();
        u.data->copyFrom (track (t).clips[(size_t) u.clip]);
        undoStack.push_back (std::move (u));
        if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
        redoStack.clear();
    }

    void MCR7Editor::undo()
    {
        if (undoStack.empty()) { popup ("ANNULER", "rien a annuler", 700); return; }
        auto u = std::move (undoStack.back());
        undoStack.pop_back();
        Undo r;
        r.track = u.track; r.clip = u.clip;
        r.data = std::make_unique<Clip>();
        r.data->copyFrom (track (u.track).clips[(size_t) u.clip]);
        redoStack.push_back (std::move (r));
        track (u.track).clips[(size_t) u.clip].copyFrom (*u.data);
        popup ("ANNULER", "PISTE " + juce::String (u.track + 1) + "  CLIP " + two (u.clip + 1), 600);
        bindStepKnobs();
    }

    void MCR7Editor::redo()
    {
        if (redoStack.empty()) { popup ("REFAIRE", "rien a refaire", 700); return; }
        auto r = std::move (redoStack.back());
        redoStack.pop_back();
        Undo u;
        u.track = r.track; u.clip = r.clip;
        u.data = std::make_unique<Clip>();
        u.data->copyFrom (track (r.track).clips[(size_t) r.clip]);
        undoStack.push_back (std::move (u));
        track (r.track).clips[(size_t) r.clip].copyFrom (*r.data);
        popup ("REFAIRE", "PISTE " + juce::String (r.track + 1) + "  CLIP " + two (r.clip + 1), 600);
        bindStepKnobs();
    }

    int MCR7Editor::lockValue (int kind, int param, int inst)
    {
        if (gridStep < 0) return Motion::kEmpty;
        if (auto* l = ControlSurface::findLock (currentClip (selTrack()), kind, param, inst, false))
            return l->v[(size_t) gridStep].load();
        return Motion::kEmpty;
    }

    void MCR7Editor::setLock (int kind, int param, int inst, int value)
    {
        if (gridStep < 0) return;
        if (auto* l = ControlSurface::findLock (currentClip (selTrack()), kind, param, inst, true))
            l->v[(size_t) gridStep].store ((int16_t) value);
        else
            popup ("LOCKS", "plus de place (16 reglages par clip)", 1200);
    }

    void MCR7Editor::clearLock (MotionLane& lane, int step)
    {
        if (! juce::isPositiveAndBelow (step, kMaxSteps)) return;
        lane.v[(size_t) step].store (Motion::kEmpty);
        bool any = false;
        for (auto& x : lane.v) if (x.load() != Motion::kEmpty) any = true;
        if (! any && lane.lock.load()) lane.clear();
    }

    bool MCR7Editor::stepHasLock (const Clip& c, int step, int inst) const
    {
        for (auto& l : c.motion)
        {
            if (! l.lock.load() || l.kind.load() == Motion::None) continue;
            if (inst >= 0 && l.kind.load() == Motion::DrumInst && l.inst.load() != inst) continue;
            if (l.v[(size_t) step].load() != Motion::kEmpty) return true;
        }
        return false;
    }

    void MCR7Editor::bindStepKnobs()
    {
        for (auto& b : stepBindings) b = {};
        const int t = selTrack();
        if (gridStep >= clipLength (t)) gridStep = -1;
        if (gridStep < 0 || isLooper (t)) return;
        const int s = gridStep;
        auto pct = [] (int v) { return juce::String (v) + " %"; };
        auto num = [] (int v) { return juce::String (v); };
        auto sign = [] (int v) { return (v > 0 ? "+" : "") + juce::String (v); };
        auto rol = [] (int v) { return v <= 1 ? juce::String ("non") : "x" + juce::String (v); };
        auto cnd = [] (int v) { return Trig::condName (v); };

        if (isDrum (t))
        {
            const int inst = selInst();
            auto* cell = &currentClip (t).drum[(size_t) s][(size_t) inst];
            if (cell->vel.load() == 0) return;
            auto lockKnob = [this, t, inst] (int param, const juce::String& name, std::function<juce::String (int)> f)
            {
                StepKnob k;
                k.name = name; k.min = drumDefs[param].min; k.max = drumDefs[param].max; k.fmt = f; k.def = drumDefs[param].def;
                k.get = [this, t, inst, param]
                {
                    const int lv = lockValue (Motion::DrumInst, param, inst);
                    return lv != Motion::kEmpty ? lv : track (t).insts[(size_t) inst].p.get (param);
                };
                k.set = [this, inst, param] (int v) { setLock (Motion::DrumInst, param, inst, v); };
                return k;
            };
            stepBindings[0] = lockKnob (DrumP::Coarse, "PITCH", sign);
            stepBindings[1] = { "VELOCITE", 1, 127, 100, [cell] { return (int) cell->vel.load(); }, [cell] (int v) { cell->vel.store ((uint8_t) v); }, num };
            stepBindings[2] = lockKnob (DrumP::AenvD, "DECAY", num);
            stepBindings[3] = { "PROBABILITE", 0, 100, 100, [cell] { return 100 - (int) cell->mte.load(); }, [cell] (int v) { cell->mte.store ((uint8_t) (100 - v)); }, pct };
            stepBindings[4] = { "CONDITION", 0, Trig::kNumConds - 1, 0, [cell] { return (int) cell->cond.load(); }, [cell] (int v) { cell->cond.store ((uint8_t) v); }, cnd };
            stepBindings[5] = { "DECALAGE", -50, 50, 0, [cell] { return (int) cell->sta.load(); }, [cell] (int v) { cell->sta.store ((int8_t) v); }, sign };
            stepBindings[6] = { "ROULEMENT", 1, 4, 1, [cell] { return (int) cell->sub.load(); }, [cell] (int v) { cell->sub.store ((uint8_t) v); }, rol };
            stepBindings[7] = lockKnob (DrumP::Level, "GAIN", num);
        }
        else
        {
            auto* st = &currentClip (t).tone[(size_t) s];
            if (st->isEmpty()) return;
            stepBindings[0] = { "NOTE", 0, 127, 48, [st] { return st->firstNote(); },
                                [st] (int v)
                                {
                                    const int d = v - st->firstNote();
                                    for (auto& n : st->note) { const int x = n.load(); if (x >= 0) n.store ((int8_t) juce::jlimit (0, 127, x + d)); }
                                },
                                [] (int v) { return juce::MidiMessage::getMidiNoteName (v, true, true, 4); } };
            stepBindings[1] = { "VELOCITE", 1, 127, 100, [st] { int v = 0; for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) v = juce::jmax (v, (int) st->vel[(size_t) n].load()); return juce::jmax (1, v); },
                                [st] (int v) { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) st->vel[(size_t) n].store ((uint8_t) v); }, num };
            stepBindings[2] = { "DUREE", 1, 64, 4, [st] { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) return (int) st->len[(size_t) n].load(); return 4; },
                                [st] (int v) { for (int n = 0; n < kNotesPerStep; ++n) if (st->note[(size_t) n].load() >= 0) st->len[(size_t) n].store ((uint8_t) v); },
                                [] (int v) { return juce::String ((double) v / 4.0, v % 4 == 0 ? 0 : 2) + (v <= 4 ? " pas" : " pas"); } };
            stepBindings[3] = { "PROBABILITE", 0, 100, 100, [st] { return (int) st->prob.load(); }, [st] (int v) { st->prob.store ((uint8_t) v); }, pct };
            stepBindings[4] = { "CONDITION", 0, Trig::kNumConds - 1, 0, [st] { return (int) st->cond.load(); }, [st] (int v) { st->cond.store ((uint8_t) v); }, cnd };
            stepBindings[5] = { "DECALAGE", -50, 50, 0, [st] { return (int) st->sta.load(); }, [st] (int v) { st->sta.store ((int8_t) v); }, sign };
            stepBindings[6] = { "ROULEMENT", 1, 4, 1, [st] { return (int) st->sub.load(); }, [st] (int v) { st->sub.store ((uint8_t) v); }, rol };
            stepBindings[7] = { "GLISSE", 0, 1, 0, [st] { return (int) st->slide.load(); }, [st] (int v) { st->slide.store ((uint8_t) v); },
                                [] (int v) { return v ? juce::String ("oui") : juce::String ("non"); } };
        }
    }

    juce::String MCR7Editor::stepLabel (int i)
    {
        static const char* drumNames[8] = { "PITCH", "VELOCITE", "DECAY", "PROBABILITE", "CONDITION", "DECALAGE", "ROULEMENT", "GAIN" };
        static const char* toneNames[8] = { "NOTE", "VELOCITE", "DUREE", "PROBABILITE", "CONDITION", "DECALAGE", "ROULEMENT", "GLISSE" };
        return isDrum (selTrack()) ? drumNames[i] : toneNames[i];
    }

    void MCR7Editor::toggleLocks()
    {
        lockMode = ! lockMode;
        popup ("LOCKS", ! lockMode ? "eteint : les potards reglent tout le son"
                       : gridStep >= 0 ? "les potards ne reglent plus que le pas " + juce::String (gridStep + 1) : juce::String ("choisis un pas dans la grille"), 1600);
        refreshAll();
    }

    // REC arme et lecture arretee : chaque note jouee s'ecrit sur le pas suivant
    void MCR7Editor::stepEnter (int note, int vel)
    {
        const int t = selTrack();
        if (! engine.recArmed.load() || engine.playing.load() || proc.hostIsPlaying() || isLooper (t)) return;
        const int L = juce::jmax (1, clipLength (t));
        const int s = juce::jlimit (0, L - 1, juce::jmax (0, gridStep));
        pushUndo (t);
        auto& clip = currentClip (t);
        if (isDrum (t))
        {
            auto& c = clip.drum[(size_t) s][(size_t) juce::jlimit (0, kDrumInsts - 1, note)];
            c.clear();
            c.vel.store ((uint8_t) vel);
        }
        else
        {
            auto& st = clip.tone[(size_t) s];
            st.clear();
            st.note[0].store ((int8_t) note);
            st.vel[0].store ((uint8_t) vel);
            st.len[0].store (4);
            gridNote = note;
            if (note < rollBase || note > rollBase + 15) rollBase = juce::jlimit (0, 112, note - 7);
        }
        popup ("PAS A PAS", "pas " + juce::String (s + 1) + " / " + juce::String (L), 700);
        gridStep = (s + 1) % L;
        page = gridStep / kStepsPerPage;
        bindStepKnobs();
    }

    void MCR7Editor::editAction (int action)
    {
        const int t = selTrack();
        auto& clip = currentClip (t);
        const bool drum = isDrum (t);
        const int L = juce::jmax (1, clipLength (t));
        const int inst = selInst();
        static const char* names[8] = { "COPIER", "COLLER", "EFFACER", "VIDER LE CLIP", "DECALER", "DECALER", "INVERSER", "DOUBLER" };

        if (isLooper (t) && editScope != 3 && action != 0 && action != 1) { popup (names[action], "piste LOOPER : rien a faire", 900); return; }

        // ---- VIDER LE CLIP et DOUBLER ne dependent pas de la portee
        if (action == 3)
        {
            pushUndo (t);
            for (auto& s : clip.tone) s.clear();
            for (auto& row : clip.drum) for (auto& c : row) c.clear();
            for (auto& l : clip.motion) l.clear();
            popup ("VIDER", "CLIP " + two (track (t).currentClip.load() + 1), 800);
            bindStepKnobs();
            return;
        }
        if (action == 7)
        {
            if (L * 2 > kMaxSteps) { popup ("DOUBLER", "deja 128 pas au maximum", 900); return; }
            pushUndo (t);
            for (int s = 0; s < L; ++s)
            {
                auto& a = clip.tone[(size_t) s]; auto& b = clip.tone[(size_t) (s + L)];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    b.note[(size_t) n].store (a.note[(size_t) n].load()); b.vel[(size_t) n].store (a.vel[(size_t) n].load());
                    b.len[(size_t) n].store (a.len[(size_t) n].load());
                }
                b.sta.store (a.sta.load()); b.prob.store (a.prob.load()); b.cond.store (a.cond.load()); b.sub.store (a.sub.load()); b.slide.store (a.slide.load());
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& x = clip.drum[(size_t) s][(size_t) i]; auto& y = clip.drum[(size_t) (s + L)][(size_t) i];
                    y.vel.store (x.vel.load()); y.mte.store (x.mte.load()); y.sub.store (x.sub.load()); y.sta.store (x.sta.load()); y.cond.store (x.cond.load());
                }
                for (auto& l : clip.motion) l.v[(size_t) (s + L)].store (l.v[(size_t) s].load());
            }
            clip.settings.set (clipDefs, ClipP::StepLen, L * 2);
            popup ("DOUBLER", juce::String (L * 2) + " PAS", 800);
            return;
        }

        // ---- les autres selon la portee
        auto copyCell = [] (DrumCell& d, const DrumCell& s)
        { d.vel.store (s.vel.load()); d.mte.store (s.mte.load()); d.sub.store (s.sub.load()); d.sta.store (s.sta.load()); d.cond.store (s.cond.load()); };
        auto copyTone = [] (ToneStep& d, const ToneStep& s)
        {
            for (int n = 0; n < kNotesPerStep; ++n)
            { d.note[(size_t) n].store (s.note[(size_t) n].load()); d.vel[(size_t) n].store (s.vel[(size_t) n].load()); d.len[(size_t) n].store (s.len[(size_t) n].load()); }
            d.sta.store (s.sta.load()); d.prob.store (s.prob.load()); d.cond.store (s.cond.load()); d.sub.store (s.sub.load()); d.slide.store (s.slide.load());
        };
        // permutation des pas 0..L-1 : decalage ou inversion (une ligne, ou tout le clip)
        auto permute = [&] (std::function<int (int)> src, bool wholeClip)
        {
            Clip tmp;
            tmp.copyFrom (clip);
            for (int s = 0; s < L; ++s)
            {
                const int from = src (s);
                if (drum && ! wholeClip) { copyCell (clip.drum[(size_t) s][(size_t) inst], tmp.drum[(size_t) from][(size_t) inst]); continue; }
                copyTone (clip.tone[(size_t) s], tmp.tone[(size_t) from]);
                for (int i = 0; i < kDrumInsts; ++i) copyCell (clip.drum[(size_t) s][(size_t) i], tmp.drum[(size_t) from][(size_t) i]);
                for (size_t l = 0; l < clip.motion.size(); ++l) clip.motion[l].v[(size_t) s].store (tmp.motion[l].v[(size_t) from].load());
            }
        };

        const int scope = editScope;
        if (scope == 3)
        {
            // ---- SCENE
            const int sc = project.currentScene.load() >= 0 ? project.currentScene.load() : 0;
            auto& scene = project.scenes[(size_t) juce::jlimit (0, kNumScenes - 1, sc)];
            if (action == 0)
            {
                for (int i = 0; i < kNumTracks; ++i) clipboard.scene[(size_t) i] = scene.clip[(size_t) i].load();
                clipboard.kind = 3;
                popup ("COPIER", "SCENE " + juce::String (sc + 1), 800);
            }
            else if (action == 1)
            {
                if (clipboard.kind != 3) { popup ("COLLER", "copie d'abord une scene", 900); return; }
                for (int i = 0; i < kNumTracks; ++i) scene.clip[(size_t) i].store (clipboard.scene[(size_t) i]);
                scene.used.store (true);
                popup ("COLLER", "SCENE " + juce::String (sc + 1), 800);
            }
            else if (action == 2) { scene.clear(); popup ("EFFACER", "SCENE " + juce::String (sc + 1), 800); }
            else popup (names[action], "pas pour une scene", 800);
            return;
        }

        if (scope == 0)
        {
            // ---- PAS
            if (gridStep < 0) { popup (names[action], "choisis d'abord un pas", 900); return; }
            const int s = gridStep;
            if (action == 0)
            {
                clipboard.kind = 0; clipboard.drum = drum;
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) i];
                    clipboard.col[(size_t) (i * 5)] = c.vel.load(); clipboard.col[(size_t) (i * 5 + 1)] = c.mte.load();
                    clipboard.col[(size_t) (i * 5 + 2)] = c.sub.load(); clipboard.col[(size_t) (i * 5 + 3)] = (uint8_t) c.sta.load();
                    clipboard.col[(size_t) (i * 5 + 4)] = c.cond.load();
                }
                auto& st = clip.tone[(size_t) s];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    clipboard.step[(size_t) (n * 3)] = st.note[(size_t) n].load(); clipboard.step[(size_t) (n * 3 + 1)] = st.vel[(size_t) n].load();
                    clipboard.step[(size_t) (n * 3 + 2)] = st.len[(size_t) n].load();
                }
                clipboard.step[12] = st.sta.load(); clipboard.step[13] = st.prob.load(); clipboard.step[14] = st.cond.load();
                clipboard.step[15] = st.sub.load(); clipboard.step[16] = st.slide.load();
                popup ("COPIER", "PAS " + juce::String (s + 1), 700);
                return;
            }
            pushUndo (t);
            if (action == 1)
            {
                if (clipboard.kind != 0) { popup ("COLLER", "copie d'abord un pas", 900); return; }
                for (int i = 0; i < kDrumInsts; ++i)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) i];
                    c.vel.store (clipboard.col[(size_t) (i * 5)]); c.mte.store (clipboard.col[(size_t) (i * 5 + 1)]);
                    c.sub.store (juce::jmax<uint8_t> (1, clipboard.col[(size_t) (i * 5 + 2)])); c.sta.store ((int8_t) clipboard.col[(size_t) (i * 5 + 3)]);
                    c.cond.store (clipboard.col[(size_t) (i * 5 + 4)]);
                }
                auto& st = clip.tone[(size_t) s];
                for (int n = 0; n < kNotesPerStep; ++n)
                {
                    st.note[(size_t) n].store ((int8_t) clipboard.step[(size_t) (n * 3)]); st.vel[(size_t) n].store ((uint8_t) clipboard.step[(size_t) (n * 3 + 1)]);
                    st.len[(size_t) n].store ((uint8_t) juce::jmax (1, clipboard.step[(size_t) (n * 3 + 2)]));
                }
                st.sta.store ((int8_t) clipboard.step[12]); st.prob.store ((uint8_t) clipboard.step[13]); st.cond.store ((uint8_t) clipboard.step[14]);
                st.sub.store ((uint8_t) juce::jmax (1, clipboard.step[15])); st.slide.store ((uint8_t) clipboard.step[16]);
                popup ("COLLER", "PAS " + juce::String (s + 1), 700);
            }
            else if (action == 2)
            {
                if (drum) for (auto& c : clip.drum[(size_t) s]) c.clear();
                else clip.tone[(size_t) s].clear();
                for (auto& l : clip.motion) if (l.lock.load()) clearLock (l, s);
                popup ("EFFACER", "PAS " + juce::String (s + 1), 600);
            }
            else if (action == 4 || action == 5)
            {
                // le pas change de place avec son voisin
                const int o = (s + (action == 4 ? -1 : 1) + L) % L;
                permute ([s, o] (int x) { return x == s ? o : x == o ? s : x; }, true);
                gridStep = o;
                popup ("DECALER", "PAS " + juce::String (s + 1) + " > " + juce::String (o + 1), 600);
            }
            else popup (names[action], "pas pour un seul pas", 800);
            bindStepKnobs();
            return;
        }

        // ---- LIGNE (instrument choisi ; tout le clip pour un synthe) ou PISTE (tout le clip)
        const bool whole = scope == 2 || ! drum;
        if (action == 0)
        {
            if (whole)
            {
                clipboard.kind = 2;
                clipboard.clip = std::make_unique<Clip>();
                clipboard.clip->copyFrom (clip);
                popup ("COPIER", "CLIP " + two (track (t).currentClip.load() + 1), 700);
            }
            else
            {
                clipboard.kind = 1;
                clipboard.row.assign ((size_t) kMaxSteps, {});
                for (int s = 0; s < kMaxSteps; ++s)
                {
                    auto& c = clip.drum[(size_t) s][(size_t) inst];
                    clipboard.row[(size_t) s] = { c.vel.load(), c.mte.load(), c.sub.load(), c.sta.load(), c.cond.load() };
                }
                popup ("COPIER", "LIGNE PAD " + juce::String (inst + 1), 700);
            }
            return;
        }
        pushUndo (t);
        switch (action)
        {
            case 1:
                if (clipboard.kind == 2 && clipboard.clip != nullptr)
                {
                    // on garde le son du clip, on colle les pas
                    const int len = clipboard.clip->settings.get (ClipP::StepLen);
                    for (int s = 0; s < kMaxSteps; ++s)
                    {
                        copyTone (clip.tone[(size_t) s], clipboard.clip->tone[(size_t) s]);
                        for (int i = 0; i < kDrumInsts; ++i) copyCell (clip.drum[(size_t) s][(size_t) i], clipboard.clip->drum[(size_t) s][(size_t) i]);
                    }
                    for (size_t l = 0; l < clip.motion.size(); ++l)
                    {
                        auto& d = clip.motion[l]; const auto& sr = clipboard.clip->motion[l];
                        d.kind.store (sr.kind.load()); d.param.store (sr.param.load()); d.inst.store (sr.inst.load()); d.lock.store (sr.lock.load());
                        for (size_t k = 0; k < (size_t) kMaxSteps; ++k) d.v[k].store (sr.v[k].load());
                    }
                    clip.settings.set (clipDefs, ClipP::StepLen, len);
                    popup ("COLLER", "CLIP", 700);
                }
                else if (clipboard.kind == 1 && drum)
                {
                    for (int s = 0; s < kMaxSteps; ++s)
                    {
                        auto& c = clip.drum[(size_t) s][(size_t) inst];
                        const auto& r = clipboard.row[(size_t) s];
                        c.vel.store ((uint8_t) r[0]); c.mte.store ((uint8_t) r[1]); c.sub.store ((uint8_t) juce::jmax (1, r[2]));
                        c.sta.store ((int8_t) r[3]); c.cond.store ((uint8_t) r[4]);
                    }
                    popup ("COLLER", "LIGNE PAD " + juce::String (inst + 1), 700);
                }
                else popup ("COLLER", "rien a coller ici", 900);
                break;
            case 2:
                if (whole)
                {
                    for (auto& s : clip.tone) s.clear();
                    for (auto& row : clip.drum) for (auto& c : row) c.clear();
                    for (auto& l : clip.motion) if (l.lock.load()) l.clear();
                    popup ("EFFACER", "CLIP", 700);
                }
                else
                {
                    for (int s = 0; s < kMaxSteps; ++s) clip.drum[(size_t) s][(size_t) inst].clear();
                    popup ("EFFACER", "LIGNE PAD " + juce::String (inst + 1), 700);
                }
                break;
            case 4: permute ([L] (int x) { return (x + 1) % L; }, whole); popup ("DECALER", "< 1 PAS", 500); break;
            case 5: permute ([L] (int x) { return (x - 1 + L) % L; }, whole); popup ("DECALER", "1 PAS >", 500); break;
            case 6: permute ([L] (int x) { return L - 1 - x; }, whole); popup ("INVERSER", whole ? "CLIP" : "LIGNE", 600); break;
            default: break;
        }
        bindStepKnobs();
    }

    void MCR7Editor::showGenerateMenu()
    {
        juce::PopupMenu pm;
        const bool drum = isDrum (selTrack());
        pm.addSectionHeader (drum ? "GENERER sur la ligne choisie" : "GENERER sur le clip");
        juce::PopupMenu euc;
        for (int k : { 2, 3, 4, 5, 6, 7, 9, 11, 13 }) euc.addItem (100 + k, juce::String (k) + " coups repartis");
        pm.addSubMenu ("Rythme euclidien", euc);
        pm.addItem (2, "Hasard leger (25 %)");
        pm.addItem (3, "Hasard fort (50 %)");
        pm.addItem (4, "Accidents (bouger, retirer, ajouter quelques coups)");
        pm.addSeparator();
        pm.addItem (5, "Velocites au hasard");
        pm.addItem (6, "Probabilites au hasard");
        pm.addItem (7, "Roulements au hasard");
        pm.addItem (8, "Conditions au hasard (1:2, 3:4...)");
        pm.addItem (9, "Decalages au hasard (groove)");
        pm.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
        {
            if (r >= 100) generate (1, r - 100);
            else if (r > 0) generate (r, 0);
        });
    }

    void MCR7Editor::generate (int kind, int amount)
    {
        const int t = selTrack();
        if (isLooper (t)) return;
        auto& clip = currentClip (t);
        const bool drum = isDrum (t);
        const int L = juce::jmax (1, clipLength (t));
        const int inst = selInst();
        juce::Random rng;
        pushUndo (t);
        const int vel = project.global.get (GlobalP::PadVelo);

        // notes possibles pour un synthe : celles deja dans le clip, sinon une gamme sombre (phrygien) autour de la note choisie
        std::vector<int> pool;
        if (! drum)
        {
            for (int s = 0; s < L; ++s) for (auto& n : clip.tone[(size_t) s].note) if (n.load() >= 0) pool.push_back (n.load());
            if (pool.empty()) for (int d : { 0, 1, 3, 5, 7, 8, 10, 12 }) pool.push_back (juce::jlimit (0, 127, gridNote + d));
        }
        auto setHit = [&] (int s, bool on)
        {
            if (drum)
            {
                auto& c = clip.drum[(size_t) s][(size_t) inst];
                if (on) { if (c.vel.load() == 0) { c.clear(); c.vel.store ((uint8_t) vel); } }
                else c.clear();
            }
            else
            {
                auto& st = clip.tone[(size_t) s];
                if (on)
                {
                    if (st.isEmpty())
                    {
                        st.clear();
                        st.note[0].store ((int8_t) pool[(size_t) rng.nextInt ((int) pool.size())]);
                        st.vel[0].store ((uint8_t) vel);
                        st.len[0].store (4);
                    }
                }
                else st.clear();
            }
        };
        auto isHit = [&] (int s) { return drum ? clip.drum[(size_t) s][(size_t) inst].vel.load() > 0 : ! clip.tone[(size_t) s].isEmpty(); };

        switch (kind)
        {
            case 1:   // euclidien (Bjorklund simple) avec une rotation au hasard
            {
                const int k = juce::jlimit (1, L, amount);
                const int rot = rng.nextInt (L);
                for (int s = 0; s < L; ++s)
                {
                    const int i = (s + rot) % L;
                    setHit (s, (i * k) % L < k);
                }
                popup ("EUCLIDIEN", juce::String (k) + " / " + juce::String (L), 800);
                break;
            }
            case 2: case 3:
            {
                const int p = kind == 2 ? 25 : 50;
                for (int s = 0; s < L; ++s) setHit (s, rng.nextInt (100) < p);
                popup ("HASARD", juce::String (p) + " %", 700);
                break;
            }
            case 4:
            {
                for (int j = 0; j < juce::jmax (2, L / 6); ++j)
                {
                    const int s = rng.nextInt (L);
                    const int a = rng.nextInt (3);
                    if (a == 0) setHit (s, ! isHit (s));
                    else if (a == 1 && isHit (s))
                    {
                        const int o = (s + (rng.nextBool() ? 1 : -1) + L) % L;
                        if (! isHit (o)) { setHit (o, true); setHit (s, false); }
                    }
                    else setHit (s, true);
                }
                popup ("ACCIDENTS", "", 600);
                break;
            }
            default:
            {
                for (int s = 0; s < L; ++s)
                {
                    if (! isHit (s)) continue;
                    if (drum)
                    {
                        auto& c = clip.drum[(size_t) s][(size_t) inst];
                        if (kind == 5) c.vel.store ((uint8_t) juce::jlimit (20, 127, 60 + rng.nextInt (68)));
                        if (kind == 6) c.mte.store ((uint8_t) (rng.nextInt (3) == 0 ? 25 + rng.nextInt (50) : 0));
                        if (kind == 7) c.sub.store ((uint8_t) (rng.nextInt (5) == 0 ? 2 + rng.nextInt (3) : 1));
                        if (kind == 8) { static const int pick[] = { 0, 0, 0, 5, 6, 10, 12, 1, 3 }; c.cond.store ((uint8_t) pick[rng.nextInt (9)]); }
                        if (kind == 9) c.sta.store ((int8_t) (rng.nextInt (21) - 10));
                    }
                    else
                    {
                        auto& st = clip.tone[(size_t) s];
                        if (kind == 5) for (auto& v : st.vel) v.store ((uint8_t) juce::jlimit (20, 127, 60 + rng.nextInt (68)));
                        if (kind == 6) st.prob.store ((uint8_t) (rng.nextInt (3) == 0 ? 50 + rng.nextInt (40) : 100));
                        if (kind == 7) st.sub.store ((uint8_t) (rng.nextInt (5) == 0 ? 2 + rng.nextInt (3) : 1));
                        if (kind == 8) { static const int pick[] = { 0, 0, 0, 5, 6, 10, 12, 1, 3 }; st.cond.store ((uint8_t) pick[rng.nextInt (9)]); }
                        if (kind == 9) st.sta.store ((int8_t) (rng.nextInt (21) - 10));
                    }
                }
                popup ("GENERER", "fait (Ctrl+Z pour revenir)", 800);
                break;
            }
        }
        bindStepKnobs();
    }
}
