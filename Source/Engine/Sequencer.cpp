#include "Sequencer.h"

namespace mcr7
{
    MachineEngine::MachineEngine (Project& p) : project (p)
    {
        for (int t = 0; t < kNumTracks; ++t)
        {
            playStep[(size_t) t].store (-1);
            lastNote[(size_t) t].store (60);
            selectedInst[(size_t) t].store (0);
            meter[(size_t) t].store (0.0f);
        }
        events.reserve (4096);
    }

    void MachineEngine::prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        maxBlockSize = juce::jmax (32, maxBlock);

        for (int t = 0; t < kNumTracks; ++t)
        {
            tones[(size_t) t].prepare (sr);
            drums[(size_t) t].prepare (sr);
            busL[(size_t) t].assign ((size_t) maxBlockSize, 0.0f);
            busR[(size_t) t].assign ((size_t) maxBlockSize, 0.0f);
        }
        for (auto* v : { &revL, &revR, &dlyL, &dlyR, &mixL, &mixR })
            v->assign ((size_t) maxBlockSize, 0.0f);

        fx.prepare (sr, maxBlockSize);
        for (auto& m : trackMfx) m.prepare (sr);
        masterMfx.prepare (sr);
        scratchL.assign ((size_t) maxBlockSize, 0.0f);
        scratchR.assign ((size_t) maxBlockSize, 0.0f);
        for (auto& pe : pending) pe.used = false;
    }

    void MachineEngine::push (const UiEvent& e)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) fifoData[(size_t) s1] = e;
        else if (n2 > 0) fifoData[(size_t) s2] = e;
        fifo.finishedWrite (n1 + n2);
    }

    // ------------------------------------------------------------------ transport
    void MachineEngine::startPlayback (double ppq)
    {
        running = true;
        applyQueued();
        for (auto& pe : pending) pe.used = false;
        for (auto& r : recNotes) r.used = false;
        for (auto& ps : playStep) ps.store (-1);
        position.store (ppq);
    }

    void MachineEngine::stopPlayback()
    {
        running = false;
        for (auto& tn : tones) tn.allNotesOff();
        for (auto& pe : pending) pe.used = false;
        for (auto& r : recNotes) r.used = false;
        for (auto& ps : playStep) ps.store (-1);
    }

    void MachineEngine::applyQueued()
    {
        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& tr = project.tracks[(size_t) t];
            const int q = tr.queuedClip.exchange (-1);
            if (q >= 0)
            {
                tr.currentClip.store (q);
                tr.running.store (true);
            }
            else if (q == -2)
            {
                tr.running.store (false);
                tones[(size_t) t].allNotesOff();
            }
        }
    }

    // ------------------------------------------------------------------ evenements de l'interface
    void MachineEngine::handleUiEvents (double ppqNow)
    {
        int s1, n1, s2, n2;
        const int ready = fifo.getNumReady();
        if (ready == 0)
            return;

        fifo.prepareToRead (ready, s1, n1, s2, n2);
        auto handle = [&] (const UiEvent& e)
        {
            const int t = juce::jlimit (0, kNumTracks - 1, (int) e.track);
            auto& tr = project.tracks[(size_t) t];

            switch (e.kind)
            {
                case UiEvent::NoteOn:   liveNoteOn  (t, e.a, e.b, ppqNow, 0); break;
                case UiEvent::NoteOff:  liveNoteOff (t, e.a, ppqNow, 0); break;

                case UiEvent::Play:
                    if (! hostWasPlaying && ! internalPlay)
                    {
                        internalPlay = true;
                        internalPpq = 0.0;
                        startPlayback (0.0);
                    }
                    break;

                case UiEvent::Stop:
                    if (internalPlay)
                    {
                        internalPlay = false;
                        stopPlayback();
                    }
                    else if (! hostWasPlaying)
                    {
                        // deuxieme STOP a l'arret : coupe tout le son
                        for (auto& tn : tones) tn.kill();
                        for (auto& d : drums) d.kill();
                    }
                    break;

                case UiEvent::TogglePlay:
                    if (internalPlay) { internalPlay = false; stopPlayback(); }
                    else if (! hostWasPlaying) { internalPlay = true; internalPpq = 0.0; startPlayback (0.0); }
                    break;

                case UiEvent::QueueClip:
                    if (running) tr.queuedClip.store (juce::jlimit (0, kClipsPerTrack - 1, (int) e.a));
                    else
                    {
                        tr.currentClip.store (juce::jlimit (0, kClipsPerTrack - 1, (int) e.a));
                        tr.running.store (true);
                        tr.queuedClip.store (-1);
                    }
                    break;

                case UiEvent::ToggleTrack:
                    if (running)
                        tr.queuedClip.store (tr.running.load() ? -2 : tr.currentClip.load());
                    else
                        tr.running.store (! tr.running.load());
                    break;

                case UiEvent::Panic:
                default:
                    for (auto& tn : tones) tn.kill();
                    for (auto& d : drums) d.kill();
                    for (auto& pe : pending) pe.used = false;
                    break;
            }
        };

        for (int i = 0; i < n1; ++i) handle (fifoData[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) handle (fifoData[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);
    }

    // ------------------------------------------------------------------ jeu en direct + enregistrement
    void MachineEngine::liveNoteOn (int t, int note, int vel, double ppq, int sample)
    {
        const bool drum = project.tracks[(size_t) t].type.load() == Choices::TrackDrum;
        if (drum) { if (! juce::isPositiveAndBelow (note, kDrumInsts)) return; selectedInst[(size_t) t].store (note); }
        else      { note = juce::jlimit (0, 127, note); lastNote[(size_t) t].store (note); }

        events.push_back ({ sample, 1, (int8_t) t, (int16_t) note, (int16_t) vel, drum });

        if (recArmed.load() && running)
            recordNoteOn (t, note, vel, ppq);
    }

    void MachineEngine::liveNoteOff (int t, int note, double ppq, int sample)
    {
        const bool drum = project.tracks[(size_t) t].type.load() == Choices::TrackDrum;
        if (! drum)
            events.push_back ({ sample, 0, (int8_t) t, (int16_t) juce::jlimit (0, 127, note), 0, false });
        else if (juce::isPositiveAndBelow (note, kDrumInsts))
            events.push_back ({ sample, 0, (int8_t) t, (int16_t) note, 0, true });

        if (running)
            recordNoteOff (t, note, ppq);
    }

    void MachineEngine::recordNoteOn (int t, int note, int vel, double ppq)
    {
        auto& tr = project.tracks[(size_t) t];
        auto& clip = tr.clips[(size_t) tr.currentClip.load()];
        const double dur = scaleToQuarters (clip.settings.get (ClipP::Scale));
        const int L = clip.settings.get (ClipP::StepLen);
        const bool qtz = project.global.get (GlobalP::InputQtz) == 1;

        long long k;
        int sta = 0;
        if (qtz)
            k = (long long) std::llround (ppq / dur);
        else
        {
            k = (long long) std::floor (ppq / dur);
            sta = (int) std::lround ((ppq - (double) k * dur) / dur * 100.0);
            if (sta > 50) { ++k; sta -= 100; }
        }
        if (k < 0) k = 0;
        const int idx = (int) (k % L);

        // note a venir dans ce meme passage : ne pas la rejouer
        if ((double) k * dur > ppq - 1.0e-9)
        {
            auto& r = recent[(size_t) t][(size_t) recentPos[(size_t) t]];
            r.k = k; r.value = note;
            recentPos[(size_t) t] = (recentPos[(size_t) t] + 1) % (int) recent[(size_t) t].size();
        }

        if (tr.type.load() == Choices::TrackDrum)
        {
            auto& c = clip.drum[(size_t) idx][(size_t) note];
            c.vel.store ((uint8_t) juce::jlimit (1, 127, vel));
            c.sta.store ((int8_t) sta);
            return;
        }

        auto& step = clip.tone[(size_t) idx];
        int slot = -1;
        for (int i = 0; i < kNotesPerStep; ++i)
            if (step.note[(size_t) i].load() == note) { slot = i; break; }
        if (slot < 0)
            for (int i = 0; i < kNotesPerStep; ++i)
                if (step.note[(size_t) i].load() < 0) { slot = i; break; }
        if (slot < 0) slot = kNotesPerStep - 1;

        step.note[(size_t) slot].store ((int8_t) note);
        step.vel [(size_t) slot].store ((uint8_t) juce::jlimit (1, 127, vel));
        step.len [(size_t) slot].store (4);
        step.sta.store ((int8_t) sta);

        for (auto& rn : recNotes)
            if (! rn.used)
            {
                rn = { true, (int8_t) t, (int8_t) note, (int16_t) idx, (int8_t) slot, ppq, dur };
                break;
            }
    }

    void MachineEngine::recordNoteOff (int t, int note, double ppq)
    {
        for (auto& rn : recNotes)
            if (rn.used && rn.track == t && rn.note == note)
            {
                rn.used = false;
                auto& tr = project.tracks[(size_t) t];
                auto& clip = tr.clips[(size_t) tr.currentClip.load()];
                const int len = juce::jlimit (1, 128, (int) std::lround ((ppq - rn.ppqOn) / rn.stepDur * 4.0));
                auto& step = clip.tone[(size_t) rn.step];
                if (step.note[(size_t) rn.slot].load() == note)
                    step.len[(size_t) rn.slot].store ((uint8_t) len);
            }
    }

    bool MachineEngine::wasJustRecorded (int t, long long k, int value)
    {
        for (auto& r : recent[(size_t) t])
            if (r.k == k && r.value == value)
            {
                r.k = -1;
                return true;
            }
        return false;
    }

    // ------------------------------------------------------------------ sequenceur
    int MachineEngine::mapStep (int, const Clip& clip, long long k)
    {
        const int L = juce::jmax (1, clip.settings.get (ClipP::StepLen));
        switch (clip.settings.get (ClipP::Mode))
        {
            case Choices::MRev:     return L - 1 - (int) (k % L);
            case Choices::MFwdRev:
            {
                if (L < 2) return 0;
                const int period = 2 * L - 2;
                const int i = (int) (k % period);
                return i < L ? i : period - i;
            }
            case Choices::MInv:
            {
                const int i = (int) (k % L);
                return (i % 2 == 0) ? i / 2 : L - 1 - i / 2;
            }
            case Choices::MRnd:     return rng.nextInt (L);
            case Choices::MFwd:
            default:                return (int) (k % L);
        }
    }

    void MachineEngine::schedule (bool off, int t, int a, int b, double ppq, bool drum)
    {
        for (auto& pe : pending)
            if (! pe.used)
            {
                pe.used = true; pe.off = off; pe.drum = drum; pe.track = (int8_t) t;
                pe.a = (int16_t) a; pe.b = (int16_t) b; pe.ppq = ppq;
                return;
            }
    }

    void MachineEngine::sequenceRange (double r0, double r1, double spq, int base)
    {
        if (r1 <= r0)
            return;

        auto toSample = [&] (double ppq)
        {
            return base + juce::jlimit (0, (int) ((r1 - r0) * spq + 0.5), (int) ((ppq - r0) * spq));
        };

        for (int t = 0; t < kNumTracks; ++t)
        {
            auto& tr = project.tracks[(size_t) t];
            if (! tr.running.load())
                continue;

            auto& clip = tr.clips[(size_t) tr.currentClip.load()];
            const double dur = scaleToQuarters (clip.settings.get (ClipP::Scale));
            const double shuffle = clip.settings.get (ClipP::Shuffle) / 100.0;
            const bool isRnd = clip.settings.get (ClipP::Mode) == Choices::MRnd;
            const bool drum = tr.type.load() == Choices::TrackDrum;
            const int transpose = clip.settings.get (ClipP::Transpose);

            const long long kStart = juce::jmax (0LL, (long long) std::floor (r0 / dur) - 1);
            const long long kEnd   = (long long) std::floor (r1 / dur) + 1;

            for (long long k = kStart; k <= kEnd; ++k)
            {
                double baseT = (double) k * dur;
                if (k & 1) baseT += shuffle * dur * 0.5;

                const bool baseInRange = baseT >= r0 && baseT < r1;
                if (isRnd && ! baseInRange) continue;
                if (baseT + 0.5 * dur < r0 || baseT - 0.5 * dur >= r1) continue;

                const int idx = mapStep (t, clip, k);
                if (baseInRange)
                {
                    playStep[(size_t) t].store (idx);
                    if (clip.settings.get (ClipP::Motion) == 1)
                        applyMotion (t, clip, idx);
                }

                if (! drum)
                {
                    auto& st = clip.tone[(size_t) idx];
                    const double tt = isRnd ? baseT : baseT + st.sta.load() / 100.0 * dur;
                    if (tt < r0 || tt >= r1) continue;

                    for (int nI = 0; nI < kNotesPerStep; ++nI)
                    {
                        const int raw = st.note[(size_t) nI].load();
                        if (raw < 0) continue;
                        if (wasJustRecorded (t, k, raw)) continue;

                        const int note = juce::jlimit (0, 127, raw + transpose);
                        const int vel = st.vel[(size_t) nI].load();
                        events.push_back ({ toSample (tt), 1, (int8_t) t, (int16_t) note, (int16_t) vel, false });
                        schedule (true, t, note, 0, tt + st.len[(size_t) nI].load() / 4.0 * dur);
                        lastNote[(size_t) t].store (note);
                    }
                }
                else
                {
                    for (int i = 0; i < kDrumInsts; ++i)
                    {
                        auto& c = clip.drum[(size_t) idx][(size_t) i];
                        const int vel = c.vel.load();
                        if (vel == 0) continue;

                        const double tt = isRnd ? baseT : baseT + c.sta.load() / 100.0 * dur;
                        if (tt < r0 || tt >= r1) continue;
                        if (wasJustRecorded (t, k, i)) continue;

                        const int mte = c.mte.load();
                        if (mte > 0 && rng.nextInt (100) < mte) continue;

                        const int sub = juce::jlimit (1, 3, (int) c.sub.load());
                        events.push_back ({ toSample (tt), 1, (int8_t) t, (int16_t) i, (int16_t) vel, true });
                        for (int j = 1; j < sub; ++j)
                            schedule (false, t, i, vel, tt + j * dur / sub, true);
                        // fin de note (utile en Env Mode SUSTAIN) : un pas plus tard
                        schedule (true, t, i, 0, tt + dur * 0.98, true);
                    }
                }
            }
        }

        // evenements programmes (fins de notes, sous-pas)
        for (auto& pe : pending)
        {
            if (! pe.used || pe.ppq >= r1)
                continue;

            pe.used = false;
            const int s = pe.ppq < r0 ? base : toSample (pe.ppq);
            if (pe.off) events.push_back ({ s, 0, pe.track, pe.a, 0, pe.drum });
            else        events.push_back ({ s, 1, pe.track, pe.a, pe.b, true });
        }
    }

    void MachineEngine::applyMotion (int t, const Clip& clip, int step)
    {
        auto& tr = project.tracks[(size_t) t];
        for (const auto& lane : clip.motion)
        {
            const int kind = lane.kind.load (std::memory_order_relaxed);
            if (kind == Motion::None) continue;
            const int v = lane.v[(size_t) step].load (std::memory_order_relaxed);
            if (v == Motion::kEmpty) continue;
            const int prm = lane.param.load (std::memory_order_relaxed);

            switch (kind)
            {
                case Motion::ToneCommon:
                    if (juce::isPositiveAndBelow (prm, (int) ToneP::Count)) tr.tone.set (prm, v);
                    break;
                case Motion::TrackMix:
                    if (juce::isPositiveAndBelow (prm, (int) TrackP::Count)) tr.mix.set (trackDefs, prm, v);
                    break;
                case Motion::DrumInst:
                {
                    const int inst = lane.inst.load (std::memory_order_relaxed);
                    if (juce::isPositiveAndBelow (prm, (int) DrumP::Count) && juce::isPositiveAndBelow (inst, kDrumInsts))
                        tr.insts[(size_t) inst].p.set (drumDefs, prm, v);
                    break;
                }
                case Motion::ToneMfx: Mfx::setParam (tr.tone.mfx, prm, v); break;
                case Motion::KitMfx:  Mfx::setParam (tr.kitMfx, prm, v); break;
                default: break;
            }
        }
    }

    void MachineEngine::dispatch (const Ev& e)
    {
        const auto t = (size_t) e.track;
        if (e.order == 1)
        {
            if (e.isDrum) drums[t].trigger (e.a, e.b);
            else          tones[t].noteOn (e.a, e.b);
        }
        else if (e.isDrum)
            drums[t].release (e.a);
        else
            tones[t].noteOff (e.a);
    }

    // ------------------------------------------------------------------ bloc audio
    void MachineEngine::process (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const HostTransport& host)
    {
        const int n = out.getNumSamples();
        if (n <= 0) return;

        if (n > maxBlockSize)
            prepare (sr, n);   // cas rare : l'hote depasse la taille annoncee

        events.clear();

        // ---- tempo
        bpm = (host.valid && host.bpm > 0.0) ? host.bpm : (double) project.global.get (GlobalP::Bpm);
        currentBpm.store (bpm);
        const double spq = sr * 60.0 / bpm;

        // ---- transport de l'hote
        const bool hostPlaying = host.valid && host.playing;
        if (hostPlaying && ! hostWasPlaying)
        {
            internalPlay = false;
            startPlayback (host.ppq);
        }
        else if (! hostPlaying && hostWasPlaying)
        {
            stopPlayback();
        }
        hostWasPlaying = hostPlaying;

        double p0 = hostPlaying ? host.ppq : internalPpq;
        handleUiEvents (p0);
        p0 = hostPlaying ? host.ppq : internalPpq;   // Play a pu remettre a zero
        const double p1 = p0 + n / spq;

        // ---- mise a jour des moteurs
        for (int t = 0; t < kNumTracks; ++t)
        {
            tones[(size_t) t].update (project.tracks[(size_t) t], bpm);
            drums[(size_t) t].update (project.tracks[(size_t) t]);
        }
        fx.update (project, bpm);

        // ---- MIDI de l'hote -> piste selectionnee
        const int sel = juce::jlimit (0, kNumTracks - 1, selectedTrack.load());
        const bool selDrum = project.tracks[(size_t) sel].type.load() == Choices::TrackDrum;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            const int s = juce::jlimit (0, n - 1, meta.samplePosition);
            const double ppqAt = p0 + s / spq;

            if (m.isNoteOn())
            {
                const int note = selDrum ? m.getNoteNumber() - 36 : m.getNoteNumber();
                liveNoteOn (sel, note, m.getVelocity(), ppqAt, s);
            }
            else if (m.isNoteOff())
            {
                const int note = selDrum ? m.getNoteNumber() - 36 : m.getNoteNumber();
                if (! selDrum || juce::isPositiveAndBelow (note, kDrumInsts))
                    liveNoteOff (sel, note, ppqAt, s);
            }
            else if (m.isPitchWheel())
                tones[(size_t) sel].pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
            else if (m.isControllerOfType (1))
                tones[(size_t) sel].modWheel ((float) m.getControllerValue() / 127.0f);
            else if (m.isControllerOfType (74))
                tones[(size_t) sel].cc74 ((float) m.getControllerValue() / 127.0f);
            else if (m.isChannelPressure())
                tones[(size_t) sel].aftertouch ((float) m.getChannelPressureValue() / 127.0f);
            else if (m.isAftertouch())
                tones[(size_t) sel].aftertouch ((float) m.getAfterTouchValue() / 127.0f);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                for (auto& tn : tones) tn.allNotesOff();
        }

        // ---- sequenceur (lancement des clips a la mesure)
        if (running)
        {
            bool anyQueued = false;
            for (auto& tr : project.tracks)
                if (tr.queuedClip.load() != -1) anyQueued = true;

            const double bar = std::ceil (p0 / 4.0 - 1.0e-9) * 4.0;
            if (anyQueued && bar < p1)
            {
                const int split = juce::jlimit (0, n, (int) ((bar - p0) * spq));
                sequenceRange (p0, bar, spq, 0);
                applyQueued();
                sequenceRange (bar, p1, spq, split);
            }
            else
                sequenceRange (p0, p1, spq, 0);

            if (internalPlay)
                internalPpq = p1;
            position.store (p1);
        }
        else
            position.store (p0);

        playing.store (running);

        // ---- rendu avec decoupage aux evenements
        std::stable_sort (events.begin(), events.end(), [] (const Ev& a, const Ev& b)
        {
            return a.sample != b.sample ? a.sample < b.sample : a.order < b.order;
        });

        for (int t = 0; t < kNumTracks; ++t)
        {
            std::fill_n (busL[(size_t) t].begin(), n, 0.0f);
            std::fill_n (busR[(size_t) t].begin(), n, 0.0f);
        }

        auto renderAll = [&] (int start, int len)
        {
            if (len <= 0) return;
            for (int t = 0; t < kNumTracks; ++t)
            {
                tones[(size_t) t].render (busL[(size_t) t].data(), busR[(size_t) t].data(), start, len);
                drums[(size_t) t].render (busL[(size_t) t].data(), busR[(size_t) t].data(), start, len);
            }
        };

        int cursor = 0;
        for (const auto& e : events)
        {
            const int s = juce::jlimit (0, n, e.sample);
            if (s > cursor) { renderAll (cursor, s - cursor); cursor = s; }
            dispatch (e);
        }
        renderAll (cursor, n - cursor);

        // ---- MFX de chaque piste (celui du son ou celui du kit)
        for (int t = 0; t < kNumTracks; ++t)
        {
            const auto& tr = project.tracks[(size_t) t];
            const auto& slot = tr.type.load() == Choices::TrackDrum ? tr.kitMfx : tr.tone.mfx;
            trackMfx[(size_t) t].process (busL[(size_t) t].data(), busR[(size_t) t].data(), n, slot, bpm, p0, spq);
        }

        // ---- mixage des pistes
        for (auto* v : { &revL, &revR, &dlyL, &dlyR, &mixL, &mixR })
            std::fill_n (v->begin(), n, 0.0f);

        for (int t = 0; t < kNumTracks; ++t)
        {
            const auto& mx = project.tracks[(size_t) t].mix;
            const float lvl = (float) mx.get (TrackP::Level) / 100.0f;
            const float g = lvl * lvl;
            const float pan = juce::jlimit (-1.0f, 1.0f, (float) mx.get (TrackP::Pan) / 64.0f);
            const float gl = g * juce::jmin (1.0f, 1.0f - pan);
            const float gr = g * juce::jmin (1.0f, 1.0f + pan);
            const float rs = (float) mx.get (TrackP::RevSend) / 127.0f;
            const float ds = (float) mx.get (TrackP::DlySend) / 127.0f;

            const float* l = busL[(size_t) t].data();
            const float* r = busR[(size_t) t].data();
            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float a = l[i] * gl, b = r[i] * gr;
                mixL[(size_t) i] += a; mixR[(size_t) i] += b;
                revL[(size_t) i] += a * rs; revR[(size_t) i] += b * rs;
                dlyL[(size_t) i] += a * ds; dlyR[(size_t) i] += b * ds;
                peak = juce::jmax (peak, std::abs (a), std::abs (b));
            }
            const float old = meter[(size_t) t].load();
            meter[(size_t) t].store (juce::jmax (peak, old * 0.85f));
        }

        fx.process (revL.data(), revR.data(), dlyL.data(), dlyR.data(), mixL.data(), mixR.data(), n);

        // ---- MULTI FX global (bouton MULTI FX), sur toute la sortie
        if (project.globalMfxOn.load())
            masterMfx.process (mixL.data(), mixR.data(), n, project.globalMfx, bpm, p0, spq);
        else
        {
            // eteint : les loopers continuent d'ecouter pour repartir de ce qui vient de passer
            const int gt = project.globalMfx.type.load();
            if (gt == Mfx::DjfxLooper || gt == Mfx::BpmLooper)
            {
                if ((int) scratchL.size() < n) { scratchL.resize ((size_t) n); scratchR.resize ((size_t) n); }
                std::copy_n (mixL.begin(), n, scratchL.begin());
                std::copy_n (mixR.begin(), n, scratchR.begin());
                MfxSlot off;
                off.copyFrom (project.globalMfx);
                off.p[(size_t) (gt == Mfx::DjfxLooper ? 2 : 1)].store (0);   // Loop OFF
                masterMfx.process (scratchL.data(), scratchR.data(), n, off, bpm, p0, spq);
            }
        }

        // ---- sortie
        const float pl = (float) project.global.get (GlobalP::ProjLevel) / 100.0f;
        const float master = pl * pl;
        auto safety = [] (float x)
        {
            // limiteur doux au-dela de 0 dBFS pour proteger les oreilles
            const float a = std::abs (x);
            return a <= 0.9f ? x : std::copysign (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f), x);
        };

        if (out.getNumChannels() >= 2)
        {
            auto* oL = out.getWritePointer (0);
            auto* oR = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                oL[i] = safety (mixL[(size_t) i] * master);
                oR[i] = safety (mixR[(size_t) i] * master);
            }
            for (int c = 2; c < out.getNumChannels(); ++c)
                out.clear (c, 0, n);
        }
        else if (out.getNumChannels() == 1)
        {
            auto* o = out.getWritePointer (0);
            for (int i = 0; i < n; ++i)
                o[i] = safety (0.5f * (mixL[(size_t) i] + mixR[(size_t) i]) * master);
        }
    }
}
