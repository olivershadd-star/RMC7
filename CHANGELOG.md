# Journal des versions

## v0.3.0 — 2026-12-06
Les effets et MOTION.
- 20 MFX : SUPER FILTER, MULTI MODE FILTER, STEP FILTER, ISOLATOR, OVERDRIVE, DISTORTION, FUZZ,
  HMS DISTORTION, SATURATOR, WARM SATURATOR, BIT CRUSHER, LOFI COMPRESS, DELAY, TAPE ECHO,
  REVERSE DELAY, DJFX LOOPER, BPM LOOPER, SLICER, RING MODULATOR (+ THRU).
- Un MFX par son, un par kit (sauvegardes avec eux) et un MULTI FX global sur toute la sortie.
- Bouton MULTI FX : allume / eteint l'effet global (les loopers partent a l'allumage) ; FX PRM et FX DEPTH le pilotent.
- Bouton FX : C1 / C2 pilotent l'effet du son ou du kit, C3 / C4 les envois Reverb et Delay.
- MOTION : enregistrement des boutons C1-C4 pas a pas (REC + PLAY), 8 lignes par clip, Motion ON/OFF, CLEAR.
- MOTION DESIGNER : courbes SIN, TRI, SAW-UP, SAW-DW, SQR, RND, COS sur un bouton.
- Quelques sons ANKS recoivent un effet (ACID BASS, SYNC LEAD, WOBBLE BASS, CHIP LEAD, DARK DRONE, LASER).

## v0.2.0 — 2026-12-06
Les sons : Tones et instruments.
- TONE : 4 partials par son (OSC, PITCH, FILTER, FENV, AMP, AENV, LFO1, LFO2, STEP1, STEP2, EQ, RANGE).
- Oscillateur PCM (ton sample, Org Key, Loop, Start), en plus de VA, SuperSAW et NOISE.
- STRUCTURE 1-2 / 3-4 : SYNC, RING, XMOD, XMOD2.
- Filtres VCF TYPE-JP / TYPE-M / TYPE-P en -12/-18/-24 dB et HPF ; TVF en -12/-24 dB.
- Enveloppes T1-T4 / L0-L4, 2 LFO avec delai, 2 Step LFO de 16 pas (STEP ou SMOOTH), Unison 2-8, Analog Feel.
- MATRIX CONTROL (4 lignes) et OFFSETS pilotes par C1-C4.
- Banque ANKS de 30 sons ; sauvegarde et chargement des sons (.mcr7tone).
- DRUM : 3 couches par instrument (fondu de velocite, start/end, reverse, gain), enveloppes de pitch/filtre/ampli,
  filtre multimode, Voice MULTI/SINGLE, Env Mode NO-SUS/SUSTAIN ; kit ANKS de 16 sons ; sauvegarde des kits (.mcr7kit).
- MIDI : molette (CC1), CC74 et aftertouch vers la piste choisie.
- Menus : choix du partial et de la couche, onglets qui defilent.

## v0.1.0 — 2026-11-27
Première version jouable.
- 4 pistes (TONE ou DRUM), 16 clips par piste, 128 pas maximum par clip.
- TONE : 1 partial analogique virtuel (SAW, SQR, TRI, SIN, RAMP, JUNO, TRI2, TRI3, SIN2), SuperSAW, NOISE ;
  filtre OFF/LPF/BPF/HPF/PKG en -12/-24 dB ; enveloppes de pitch, filtre et ampli ; LFO 7 formes avec synchro tempo ;
  mono/poly, portamento.
- DRUM : 16 instruments a sample, Coarse/Fine, Decay, Cutoff/Reso, Mute Grp, sensibilite a la velocite ; kit de base par synthese.
- Sequenceur : Step Length, Scale, Mode, Shuffle, Transpose ; STEP EDIT (NOTE/VEL/STA/LEN et VEL/STA/MTE/SUB) ;
  changement de clip a la mesure ; enregistrement en direct quantifie.
- Effets globaux : REVERB et DELAY (synchro tempo) en envoi par piste.
- Projet : sauvegarde dans le set Ableton et en fichier .mcr7 ; glisser-deposer de samples et de projets.

## Prevu
- v0.4 : piste LOOPER avec time stretch, SCATTER, CHORD, arpegiateur, Clip Chain, banques de scenes, FIRST/LAST STEP.
- v0.5 : reste des MFX, compresseur 3 bandes et EQ globaux, piste DRUM + COMP.
- v1.0 : finitions et reglages compares a l'oreille.
- v2.0 : version 8 pistes.
