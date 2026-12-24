#include "PluginEditor.h"
#include "Pages.h"
#include "Core/Presets.h"

// Banques, ecoute, fichiers et boucles du RMC7.

namespace mcr7::ui
{
    namespace
    {
        bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buf, double sampleRate)
        {
            juce::WavAudioFormat wav;
            if (auto out = file.createOutputStream())
            {
                std::unique_ptr<juce::OutputStream> os (out.release());
                auto opts = juce::AudioFormatWriterOptions().withSampleRate (sampleRate)
                                .withNumChannels (buf.getNumChannels()).withBitsPerSample (24);
                if (auto writer = wav.createWriterFor (os, opts))
                    return writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples());
            }
            return false;
        }

        juce::String two (int n) { return juce::String (n).paddedLeft ('0', 2); }
    }

    void MCR7Editor::scanUserFiles()
    {
        userTones.clear();
        userKits.clear();
        for (const auto& f : userFolder ("Tones").findChildFiles (juce::File::findFiles, false, "*.mcr7tone"))
            userTones.add (f.getFullPathName());
        for (const auto& f : userFolder ("Kits").findChildFiles (juce::File::findFiles, false, "*.mcr7kit"))
            userKits.add (f.getFullPathName());
        userTones.sort (true);
        userKits.sort (true);
    }

    void MCR7Editor::rebuildBrowser (bool force)
    {
        const int t = selTrack();
        const int type = track (t).type.load();
        if (! force && type == brBanksType && t == brBanksTrack) return;
        if (brBanksType == -1) scanUserFiles();   // reconstruction demandee : relit aussi tes fichiers
        brBanksType = type;
        brBanksTrack = t;
        brBanks.clear();

        if (type == Choices::TrackDrum)
        {
            BrowserBank ks { "KITS ANKS", {} };
            for (int i = 0; i < numKitPresets(); ++i) ks.items.push_back ({ kitPresetName (i), i, {} });
            brBanks.push_back (std::move (ks));
            if (! userKits.isEmpty())
            {
                BrowserBank mk { "MES KITS", {} };
                for (auto& f : userKits) mk.items.push_back ({ juce::File (f).getFileNameWithoutExtension().toUpperCase(), -1, f });
                brBanks.push_back (std::move (mk));
            }
        }
        else if (type == Choices::TrackSampler)
        {
            for (auto [bank, sub] : { std::pair<const char*, const char*> { "SAMPLES", "Samples" }, { "BOUCLES", "Loops" } })
            {
                BrowserBank sb { bank, {} };
                for (const auto& f : userFolder (sub).findChildFiles (juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac"))
                    if (! f.getFullPathName().contains ("Slices"))
                        sb.items.push_back ({ f.getFileNameWithoutExtension().toUpperCase(), -1, f.getFullPathName() });
                std::sort (sb.items.begin(), sb.items.end(), [] (const BrowserEntry& x, const BrowserEntry& y) { return x.name < y.name; });
                if (! sb.items.empty()) brBanks.push_back (std::move (sb));
            }
        }
        else if (type == Choices::TrackLooper)
        {
            BrowserBank lb { "BOUCLES", {} };
            for (const auto& f : userFolder ("Loops").findChildFiles (juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac"))
                lb.items.push_back ({ f.getFileNameWithoutExtension().toUpperCase(), -1, f.getFullPathName() });
            std::sort (lb.items.begin(), lb.items.end(), [] (const BrowserEntry& x, const BrowserEntry& y) { return x.name < y.name; });
            if (! lb.items.empty()) brBanks.push_back (std::move (lb));
        }
        else
        {
            // une banque par categorie, dans l'ordre de la banque ANKS
            for (int i = 0; i < numTonePresets(); ++i)
            {
                const juce::String cat (tonePresetCategory (i));
                if (brBanks.empty() || brBanks.back().name != cat) brBanks.push_back ({ cat, {} });
                brBanks.back().items.push_back ({ tonePresetName (i), i, {} });
            }
            if (! userTones.isEmpty())
            {
                BrowserBank mt { "MES SONS", {} };
                for (auto& f : userTones) mt.items.push_back ({ juce::File (f).getFileNameWithoutExtension().toUpperCase(), -1, f });
                brBanks.push_back (std::move (mt));
            }
        }

        // retrouve le son actuel de la piste dans les banques
        const auto curName = type == Choices::TrackDrum ? track (t).kitName : type == Choices::TrackSampler ? track (t).smpName : track (t).tone.name;
        const int lb = brLoadedBank[(size_t) t], li = brLoadedItem[(size_t) t];
        const bool stillValid = juce::isPositiveAndBelow (lb, (int) brBanks.size())
                             && juce::isPositiveAndBelow (li, (int) brBanks[(size_t) lb].items.size())
                             && brBanks[(size_t) lb].items[(size_t) li].name == curName;
        if (! stillValid)
        {
            brLoadedBank[(size_t) t] = brLoadedItem[(size_t) t] = -1;
            for (int b = 0; b < (int) brBanks.size() && brLoadedBank[(size_t) t] < 0; ++b)
                for (int i = 0; i < (int) brBanks[(size_t) b].items.size(); ++i)
                    if (brBanks[(size_t) b].items[(size_t) i].name == curName)
                    {
                        brLoadedBank[(size_t) t] = b;
                        brLoadedItem[(size_t) t] = i;
                        break;
                    }
            if (brLoadedBank[(size_t) t] >= 0) brView[(size_t) t] = brLoadedBank[(size_t) t];
        }
        brView[(size_t) t] = juce::jlimit (0, juce::jmax (0, (int) brBanks.size() - 1), brView[(size_t) t]);
    }

    void MCR7Editor::browserLoad (int b, int i)
    {
        const int t = selTrack();
        rebuildBrowser();
        if (! juce::isPositiveAndBelow (b, (int) brBanks.size())) return;
        auto& bank = brBanks[(size_t) b];
        if (! juce::isPositiveAndBelow (i, (int) bank.items.size())) return;
        const auto& en = bank.items[(size_t) i];
        auto& tr = track (t);

        // premiere ecoute : on garde le son d'origine pour pouvoir y revenir
        auto& au = audition[(size_t) t];
        const int ty = tr.type.load();
        if (! au.active && ty != Choices::TrackLooper)
        {
            au.original = ty == Choices::TrackDrum ? project.kitToValueTree (t)
                        : ty == Choices::TrackTone ? project.toneToValueTree (t) : juce::ValueTree();
            au.smp = tr.smpSample.load();
            au.smpName = tr.smpName;
            au.bank = brLoadedBank[(size_t) t];
            au.item = brLoadedItem[(size_t) t];
        }

        if (tr.type.load() == Choices::TrackDrum)
        {
            if (en.preset >= 0) applyKitPreset (project, t, en.preset);
            else project.loadKit (t, juce::File (en.file));
            tr.kitName = en.name;
        }
        else if (tr.type.load() == Choices::TrackSampler)
        {
            juce::String err;
            if (! project.loadSamplerSample (t, juce::File (en.file), err)) { popup ("ERREUR", err, 1400); return; }
        }
        else if (tr.type.load() == Choices::TrackLooper)
        {
            juce::String err;
            const int c = tr.currentClip.load();
            if (! project.loadLoop (t, c, juce::File (en.file), err)) { popup ("ERREUR", err, 1400); return; }
        }
        else
        {
            if (en.preset >= 0) applyTonePreset (tr.tone, en.preset);
            else project.loadTone (t, juce::File (en.file));
            tr.tone.name = en.name;
        }

        if (ty != Choices::TrackLooper) au.active = true;
        brLoadedBank[(size_t) t] = b;
        brLoadedItem[(size_t) t] = i;
        brView[(size_t) t] = b;


    }

    void MCR7Editor::commitAudition (bool silent)
    {
        const int t = selTrack();
        auto& au = audition[(size_t) t];
        if (! au.active) return;
        au = {};
        if (silent) return;
        const auto& tr = track (t);
        const int ty = tr.type.load();
        popup ("PISTE " + juce::String (t + 1), (ty == Choices::TrackDrum ? tr.kitName : ty == Choices::TrackSampler ? tr.smpName : tr.tone.name) + " GARDE", 900);

    }

    void MCR7Editor::cancelAudition (int t)
    {
        auto& au = audition[(size_t) t];
        if (! au.active) return;
        auto& tr = track (t);
        const int ty = tr.type.load();
        if (ty == Choices::TrackDrum && au.original.isValid())      project.kitFromValueTree (t, au.original);
        else if (ty == Choices::TrackTone && au.original.isValid()) project.toneFromValueTree (t, au.original);
        else if (ty == Choices::TrackSampler) { tr.smpSample.store (au.smp); tr.smpName = au.smpName; }
        brLoadedBank[(size_t) t] = au.bank;
        brLoadedItem[(size_t) t] = au.item;
        au = {};
    }

    void MCR7Editor::cancelAllAuditions()
    {
        bool any = false;
        for (int t = 0; t < kNumTracks; ++t)
        {
            any = any || audition[(size_t) t].active;
            cancelAudition (t);
        }
        if (any) popup ("ECOUTE", "son d'origine remis (GARDER ou ENTER pour le prendre)", 1600);
    }

    void MCR7Editor::browserStep (int what, int delta)
    {
        if (what == 3) { commitAudition(); return; }   // bouton GARDER
        const int t = selTrack();
        rebuildBrowser();
        if (brBanks.empty()) return;
        const int nb = (int) brBanks.size();
        auto& view = brView[(size_t) t];

        if (what == 0)
        {
            // banque precedente / suivante (on regarde, on ne charge pas)
            view = (view + delta + nb) % nb;
            brPage[(size_t) t] = 0;
        }
        else if (what == 1)
        {
            // son precedent / suivant dans la banque affichee
            const int n = (int) brBanks[(size_t) view].items.size();
            if (n == 0) return;
            int i = brLoadedBank[(size_t) t] == view ? brLoadedItem[(size_t) t] + delta : (delta > 0 ? 0 : n - 1);
            i = (i + n) % n;
            browserLoad (view, i);
            brPage[(size_t) t] = i / FilesPage::itemsPerPage();   // la page suit le son

            return;
        }
        else
            brPage[(size_t) t] = juce::jmax (0, brPage[(size_t) t] + delta);


    }

    void MCR7Editor::chooseSamplerFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Sample pour la piste " + juce::String (t + 1), userFolder ("Samples"),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadSamplerSample (t, f, err)) { popup ("SAMPLER", track (t).smpName.substring (0, 14), 1300); }
            else popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::chooseLoopFile()
    {
        const int t = selTrack();
        const int c = track (t).currentClip.load();
        chooser = std::make_unique<juce::FileChooser> ("Boucle pour le clip " + juce::String (c + 1), userFolder ("Loops"),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, c] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadLoop (t, c, f, err))
                popup ("LOOP CLIP " + two (c + 1), f.getFileNameWithoutExtension().toUpperCase().substring (0, 12)
                       + "  " + juce::String (track (t).clips[(size_t) c].settings.get (ClipP::LoopBars)) + " BAR", 1500);
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::sliceLoop (int t, int dst)
    {
        const int c = track (t).currentClip.load();
        const auto& clip = track (t).clips[(size_t) c];
        const auto* src = clip.loop.load();
        if (src == nullptr) { popup ("SLICE", "pas de boucle dans ce clip", 1200); return; }

        const int N = src->buffer.getNumSamples();
        const int chans = src->buffer.getNumChannels();
        const int bars = juce::jmax (1, clip.settings.get (ClipP::LoopBars));

        UiEvent panic; panic.kind = UiEvent::Panic; engine.push (panic);
        auto& d = track (dst);
        d.type.store (Choices::TrackDrum);
        d.kitName = "SLICES";

        auto folder = userFolder ("Loops").getChildFile ("Slices");
        folder.createDirectory();
        const auto base = juce::File::createLegalFileName (src->name).replaceCharacter (' ', '_')
                        + "_" + juce::Time::getCurrentTime().formatted ("%H%M%S");

        for (int i = 0; i < kDrumInsts; ++i)
        {
            const int a = (int) ((juce::int64) N * i / kDrumInsts);
            const int b = (int) ((juce::int64) N * (i + 1) / kDrumInsts);
            auto s = std::make_unique<SampleData>();
            s->buffer.setSize (chans, juce::jmax (1, b - a));
            for (int ch = 0; ch < chans; ++ch)
                s->buffer.copyFrom (ch, 0, src->buffer, ch, a, b - a);
            const int fin = juce::jmin (32, s->buffer.getNumSamples() / 4);
            const int fout = juce::jmin (128, s->buffer.getNumSamples() / 4);
            s->buffer.applyGainRamp (0, fin, 0.0f, 1.0f);
            s->buffer.applyGainRamp (s->buffer.getNumSamples() - fout, fout, 1.0f, 0.0f);
            s->sampleRate = src->sampleRate;
            s->name = "SLICE " + juce::String (i + 1).paddedLeft ('0', 2);
            auto f = folder.getChildFile (base + "_" + juce::String (i + 1).paddedLeft ('0', 2) + ".wav");
            if (writeWav (f, s->buffer, s->sampleRate)) s->path = f.getFullPathName();

            auto& in = d.insts[(size_t) i];
            in.reset();
            in.p.set (drumDefs, DrumP::MuteGrp, 1);   // chaque tranche coupe la precedente
            in.layers[0].sample.store (project.adoptLoop (std::move (s)));
        }

        // motif : la tranche i tombe a sa place d'origine
        auto& dc = d.clips[(size_t) d.currentClip.load()];
        dc.clear();
        const bool longLoop = bars > 8;
        dc.settings.set (clipDefs, ClipP::Scale, longLoop ? Choices::S8 : Choices::S16);
        const int stepsPerSlice = longLoop ? bars / 2 : bars;
        dc.settings.set (clipDefs, ClipP::StepLen, juce::jmin (kMaxSteps, kDrumInsts * stepsPerSlice));
        for (int i = 0; i < kDrumInsts; ++i)
        {
            const int step = i * stepsPerSlice;
            if (step < kMaxSteps) dc.drum[(size_t) step][(size_t) i].vel.store (100);
        }
        d.running.store (true);

        popup ("SLICE > PISTE " + juce::String (dst + 1), "16 TRANCHES + MOTIF", 1600);
    }

    void MCR7Editor::finishLoopRecording()
    {
        const int t = engine.loopTrack.load();
        const int c = engine.loopClip.load();
        const int N = engine.loopLength();

        auto smp = std::make_unique<SampleData>();
        smp->buffer.setSize (2, juce::jmax (1, N));
        // l'enregistrement commence sur une mesure qui n'est pas forcement le debut de la boucle :
        // on le fait tourner pour que le sample 0 corresponde au debut du cycle
        const int offset = (int) std::lround (engine.loopStartPhase() * N) % juce::jmax (1, N);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* src = engine.loopChannel (ch);
            float* dst = smp->buffer.getWritePointer (ch);
            for (int k = 0; k < N; ++k) dst[(k + offset) % N] = src[k];
        }
        smp->sampleRate = engine.loopSampleRate();
        engine.loopState.store (MachineEngine::LoopIdle);   // le moteur peut reutiliser son tampon

        // chaque boucle est gardee en WAV (24 bits) dans Documents/RMC7/Loops
        const auto stamp = juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S");
        const auto bars = track (t).clips[(size_t) c].settings.get (ClipP::LoopBars);
        const auto bpm = juce::String ((int) std::lround (engine.currentBpm.load()));
        auto base = juce::File::createLegalFileName (project.name).replaceCharacter (' ', '_');
        auto file = userFolder ("Loops").getChildFile (base + "_T" + juce::String (t + 1) + "_" + bpm + "BPM_"
                                                       + juce::String (bars) + "BAR_" + stamp + ".wav");
        const bool saved = writeWav (file, smp->buffer, smp->sampleRate);

        smp->name = "LOOP " + juce::Time::getCurrentTime().formatted ("%H%M%S");
        smp->path = saved ? file.getFullPathName() : juce::String();
        auto* sp = project.adoptLoop (std::move (smp));
        auto& tr = track (t);
        tr.clips[(size_t) c].loop.store (sp);
        if (! tr.running.load() || tr.currentClip.load() != c)
        {
            UiEvent e; e.kind = UiEvent::QueueClip; e.track = (int8_t) t; e.a = (int16_t) c;
            engine.push (e);
        }
        brBanksType = -1;   // la boucle apparait dans le navigateur
        popup ("LOOP ENREGISTREE", saved ? file.getFileName().substring (0, 28) : juce::String ("(non sauvee sur le disque)"), 1800);
    }

    juce::File MCR7Editor::userFolder (const juce::String& sub) const
    {
        auto dir = MCR7Processor::workFolder().getChildFile (sub);
        dir.createDirectory();
        return dir;
    }

    void MCR7Editor::chooseSample (int t, int inst, int layer)
    {
        chooser = std::make_unique<juce::FileChooser> ("Sample pour l'instrument " + juce::String (inst + 1) + ", couche " + juce::String (layer + 1),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, inst, layer] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadDrumSample (t, inst, f, err, layer))
                popup ("INST " + two (inst + 1) + " WAVE " + juce::String (layer + 1),
                                   f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::choosePcm (int t, int partial)
    {
        chooser = std::make_unique<juce::FileChooser> ("Sample PCM pour le partial " + juce::String (partial + 1),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t, partial] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            juce::String err;
            if (project.loadPcmSample (t, partial, f, err))
                popup ("PARTIAL " + juce::String (partial + 1) + " PCM", f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
            else
                popup ("ERREUR", err, 1600);
        });
    }

    void MCR7Editor::saveToneFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le son",
                                                       userFolder ("Tones").getChildFile (juce::File::createLegalFileName (track (t).tone.name) + ".mcr7tone"),
                                                       "*.mcr7tone");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, t] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("mcr7tone");
            track (t).tone.name = f.getFileNameWithoutExtension().toUpperCase().substring (0, 16);
            popup ("SAVE TONE", project.saveTone (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
            brBanksType = -1;   // le son apparait dans MES SONS
        });
    }

    void MCR7Editor::loadToneFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Charger un son", userFolder ("Tones"), "*.mcr7tone");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            popup ("LOAD TONE", project.loadTone (t, f) ? track (t).tone.name : "FICHIER ILLISIBLE", 1300);
        });
    }

    void MCR7Editor::saveKitFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le kit",
                                                       userFolder ("Kits").getChildFile (juce::File::createLegalFileName (track (t).kitName) + ".mcr7kit"),
                                                       "*.mcr7kit");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, t] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("mcr7kit");
            track (t).kitName = f.getFileNameWithoutExtension().toUpperCase().substring (0, 16);
            popup ("SAVE KIT", project.saveKit (t, f) ? "ENREGISTRE" : "ECHEC", 1300);
            brBanksType = -1;   // le kit apparait dans MES KITS
        });
    }

    void MCR7Editor::loadKitFile()
    {
        const int t = selTrack();
        chooser = std::make_unique<juce::FileChooser> ("Charger un kit", userFolder ("Kits"), "*.mcr7kit");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, t] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
            popup ("LOAD KIT", project.loadKit (t, f) ? track (t).kitName : "FICHIER ILLISIBLE", 1300);
        });
    }

    void MCR7Editor::saveProjectAs()
    {
        auto dir = MCR7Processor::workFolder();
        chooser = std::make_unique<juce::FileChooser> ("Enregistrer le projet RMC7",
                                                       dir.getChildFile (juce::File::createLegalFileName (project.name) + ".rmc7"),
                                                       "*.rmc7");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension ("rmc7");
            const bool ok = project.saveToFile (f);
            if (ok) lastProjectFile = f;
            popup ("SAUVER", ok ? "ENREGISTRE : " + f.getFileName() : juce::String ("ECHEC"), 1300);
        });
    }

    void MCR7Editor::loadProject()
    {
        auto dir = MCR7Processor::workFolder();
        chooser = std::make_unique<juce::FileChooser> ("Ouvrir un projet RMC7", dir, "*.rmc7;*.mcr7");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) loadProjectFile (f);
        });
    }

    void MCR7Editor::loadProjectFile (const juce::File& f)
    {
        UiEvent e; e.kind = UiEvent::Panic; engine.push (e);
        if (project.loadFromFile (f))
        {
            ++proc.projectGeneration;
            popup ("LOAD", project.name, 1300);
        }
        else
            popup ("LOAD", "FICHIER ILLISIBLE", 1500);
    }

    void MCR7Editor::renameProject()
    {
        auto* w = new juce::AlertWindow ("NAME", "Nom du projet", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", project.name);
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                const auto n = w->getTextEditorContents ("name").trim().toUpperCase().substring (0, 16);
                if (n.isNotEmpty()) project.name = n;
            }
        }), true);
    }

    bool MCR7Editor::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (auto& f : files)
        {
            const auto ext = juce::File (f).getFileExtension().toLowerCase();
            if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg"
                || ext == ".rmc7" || ext == ".mcr7" || ext == ".mcr7tone" || ext == ".mcr7kit")
                return true;
        }
        return false;
    }

    void MCR7Editor::filesDropped (const juce::StringArray& files, int x, int y)
    {
        if (files.isEmpty()) return;
        const juce::File first (files[0]);

        if (first.hasFileExtension ("mcr7") || first.hasFileExtension ("rmc7"))
        {
            loadProjectFile (first);
            return;
        }

        const int t = selTrack();

        if (first.hasFileExtension ("mcr7tone"))
        {
            popup ("LOAD TONE", project.loadTone (t, first) ? track (t).tone.name : "ECHEC", 1300);
            return;
        }
        if (first.hasFileExtension ("mcr7kit"))
        {
            popup ("LOAD KIT", project.loadKit (t, first) ? track (t).kitName : "ECHEC", 1300);
            return;
        }

        if (isLooper (t))
        {
            juce::String err;
            const int c = track (t).currentClip.load();
            if (project.loadLoop (t, c, first, err))
                popup ("LOOP CLIP " + two (c + 1), first.getFileNameWithoutExtension().toUpperCase().substring (0, 12)
                       + "  " + juce::String (track (t).clips[(size_t) c].settings.get (ClipP::LoopBars)) + " BAR", 1500);
            else
                popup ("ERREUR", err, 1500);
            return;
        }

        if (isSampler (t))
        {
            juce::String err;
            if (project.loadSamplerSample (t, first, err)) { popup ("SAMPLER", track (t).smpName.substring (0, 14), 1300); }
            else popup ("ERREUR", err, 1500);
            return;
        }

        if (! isDrum (t))
        {
            // piste TONE : le sample devient l'oscillateur PCM du partial choisi
            juce::String err;
            if (project.loadPcmSample (t, control.selPartial.load(), first, err))
                popup ("PARTIAL " + juce::String (control.selPartial.load() + 1) + " PCM", first.getFileNameWithoutExtension().toUpperCase().substring (0, 12), 1300);
            else
                popup ("ERREUR", err, 1500);
            return;
        }

        // position dans la facade (en tenant compte de l'echelle)
        const auto p = content.getLocalPoint (this, juce::Point<int> (x, y));
        int target = selInst();
        const int overPad = playBand->padAt (p - playBand->getPosition());
        if (overPad >= 0) target = overPad;
        if (soundPage->isVisible())
        {
            const int c = soundPage->instAt (p - soundPage->getPosition());
            if (c >= 0) target = c;
        }

        // plusieurs fichiers : remplis les pads suivants
        int loaded = 0;
        for (int i = 0; i < files.size() && target + i < kDrumInsts; ++i)
        {
            juce::String err;
            if (project.loadDrumSample (t, target + i, juce::File (files[i]), err)) ++loaded;
        }
        engine.selectedInst[(size_t) t].store (target);
        commitAudition (true);

        popup ("INST " + two (target + 1), juce::String (loaded) + " sample(s) charge(s)", 1300);
    }
}
