# Journal des versions

## v0.14.1 — 2026-12-24
Interface refaite : tout le son sur une page, 8 potards, controleur MIDI. Le moteur sonore, les sons et les projets ne changent pas.
- 4 onglets au lieu de 12 : SEQUENCE, SON, MIXER, FICHIERS. Les anciens menus en liste ont disparu.
- SON : oscillateur, hauteur, filtre, 3 enveloppes, LFO, voix et effet sur une seule page ; filtre, enveloppes, LFO a pas
  et debut / fin des samples se tirent a la souris. Valeurs en Hz et en ms. Pages equivalentes pour DRUM, SAMPLER et LOOPER.
- 8 potards K1-K8 au lieu de 4 : ils prennent les reglages du bloc sur lequel on clique.
- Controleur MIDI : clic droit sur un potard, un fader, un bouton, un clip, une scene > assigner. Apprentissage de K1-K8 en
  tournant les 8 potards, reglage tout fait pour l'Akai MIDImix, potards sans fin, reprise sans saut de valeur,
  pads (canal 10) sur la batterie. Garde dans Documents/RMC7/controleur.xml, marche fenetre fermee.
- MIXER complet : pan, envois, scatter, compresseur, SOLO et MUTE par piste ; effet general, reverb, delay, compresseur et EQ master.
- LOCKS et mouvements sur tous les reglages du son (y compris les partiels et le SAMPLER), plus seulement C1-C4.
  Dessiner un mouvement : clic droit sur le potard.
- Bande de jeu : clavier de 3 octaves, 16 pads en une rangee ou SCATTER ; arpege et accord a cote.
- Clips et scenes toujours visibles a gauche. REC a l'arret = ecriture pas a pas.
- Corrige : tourner un reglage pendant qu'un LOCK joue ne perd plus le geste.

## v0.14.0 — 2026-12-24
La machine devient RMC7 : nouvelle facade pensee pour la souris, sequenceur developpe.
- Habit commun des machines ANKS Labs (PROTEON, MODULAR) : noir, rouge, ambre, logo ANKS LABS | RMC7, barre du haut
  (STOP, PLAY, REC, BPM, TAP, scene, master, ANNULER / REFAIRE, OUVRIR / SAUVER).
- Plus de SHIFT ni de petits sous-boutons. Pistes a gauche (type au clic droit, S / M, clips), grand ecran au centre,
  PAS CHOISI a droite, EDITION / SON / PADS en bas, ligne d'aide qui explique ce qui est sous la souris.
- Onglet SEQUENCE : grille batterie (une ligne par pad) et piano roll pour les synthes et le sampler ; clic = poser,
  clic droit = effacer, glisser = peindre / gommer / allonger, velocites a la souris, pages jusqu'a 128 pas, longueur.
- Reglages par pas : probabilite, conditions (FILL, !FILL, 1ER, !1ER, A:B), decalage, roulement (x2 a x4), glisse,
  et pour la batterie PITCH, DECAY et GAIN par pas. Bouton FILL.
- LOCKS : C1-C4 ne changent que le pas choisi ; le son reprend son reglage au pas suivant.
- EDITION : copier, coller, effacer, vider, decaler, inverser, doubler sur un pas, une ligne, un clip ou une scene ;
  Ctrl+Z / Ctrl+Y (64 fois), Ctrl+C / Ctrl+V, Suppr.
- GENERER : euclidien, hasard, accidents, velocites, probabilites, roulements, conditions, decalages.
- Onglets MIXER (faders, vumetres, muet, effet general), SCENES, FICHIERS (ecoute, GARDER).
- Nom RMC7 : RMC7.vst3, RMC7.exe, dossier Documents/RMC7, projets .rmc7 (les .mcr7 s'ouvrent toujours).

## v0.13.0 — 2026-12-09
Croix de navigation et ecoute des sons.
- Les boutons VALUE + / - sont remplaces par une croix de 4 fleches (CURSOR) au-dessus d'ENTER.
  Ecran SONS : haut/bas = son precedent/suivant, gauche/droite = banque. Menus : haut/bas = ligne, gauche/droite = valeur.
  Clic droit sur une fleche = ancienne fonction de VALUE (instrument en SEQ batterie, longueur de boucle, profondeur SCATTER).
- Ecoute comme sur la groovebox : en passant d'un son (ou d'un kit, ou d'un sample) a l'autre, la piste change tout de suite,
  meme pendant la lecture. ENTER (ou 2e clic sur le son) garde le son. Changer de page, de piste ou EXIT sans ENTER
  remet le son d'avant.

## v0.12.0 — 2026-12-09
Six pistes.
- 6 pistes : 1 = DRUM, 2 et 3 = TONE, 4 a 6 = au choix (TONE, DRUM, SAMPLER, LOOPER) par clic droit sur la piste.
  Au depart : 4 = TONE (WARM PAD), 5 = DRUM (kit INDUS), 6 = SAMPLER.
- Facade reorganisee sans l'agrandir : 6 faders, TRACK SEL en 2 rangees de 3, boutons C1-C4 un peu plus petits.
- Touches 1 a 6 du clavier pour choisir la piste ; SLICE du LOOPER vers les pistes qui peuvent etre DRUM.
- Les projets a 4 pistes s'ouvrent toujours (pistes 5 et 6 vides).

## v0.11.0 — 2026-12-08
Batterie refaite, 5 rangees de boutons, type de piste au clic droit, SAMPLER.
- 20 kits refaits (808, 909, 606, CR-78, TECHNO, BERLIN, DUB TECHNO, MINIMAL, EBM, INDUS, INDUS METAL, RUST, NOISE,
  ACID, ELECTRO, AMBIENT, LO-FI, GLITCH, DARK TECHNO, HARD TECHNO) et 77 sons de batterie de synthese refaits
  (808/909 d'apres les circuits, plus de sub qui fait trembler, plus de son etouffe).
- Meme plan de pads dans tous les kits, comme les kits Roland : 1 BASSE, 2 CLAP, 3 HAT FERME, 4 HAT OUVERT,
  5 CYMBALE, 6 RIDE/CLAVES, 7 SHAKER, 8 COWBELL ; 9 KICK, 10 SNARE, 11-13 TOMS, 14-16 CONGAS/PERCUS.
  Le hat ferme coupe le hat ouvert.
- 5 rangees pour C1-C4 : SOUND (PITCH, GAIN, DRIVE, TONE), ENV (vraie ADSR : ATTACK, DECAY, SUSTAIN, RELEASE),
  FILTER (TYPE, CUTOFF, RESO, ENV AMOUNT), MOD (PITCH DROP, DROP TIME, PAN, VARIATION), FX (EFFET, son reglage,
  REVERB, DELAY). Meme logique pour les pistes TONE.
- ENV AMOUNT s'entend toujours, meme filtre grand ouvert. VARIATION : petit hasard de hauteur et de niveau a chaque coup.
- Noms lisibles : PENV -> PITCH DROP / DROP TIME, MUTE GRP -> CHOKE GRP (regle par les kits).
- Clic droit sur une piste dans l'ecran : TONE, DRUM, LOOPER ou SAMPLER.
- Nouvelle piste SAMPLER : un sample joue au clavier (KEY, Root Key) ou coupe en 4/8/16 tranches sur les pads
  (SLICE) ; ADSR, filtre, DRIVE, TONE, START/END, LOOP, REVERSE. Samples pris dans Documents/MCR7/Samples
  et Documents/MCR7/Loops, ou glisses sur la machine.

## v0.10.0 — 2026-12-08
Navigation a la souris.
- Grand ecran unique au centre (les potards gardent leur taille) : les 4 pistes cliquables, des onglets
  (SONS, EDIT SON, CLIP, PISTE, NOTE/ARP, EFFETS, SCATTER, SCENES, REC, PROJET) et le contenu.
- Navigateur de sons : banques a gauche, sons de la banque a droite, < BANQUE >, < SON >, pages.
  Plus de molette VALUE pour choisir les sons (elle sautait d'une banque a l'autre et perdait le kit choisi).
- VALUE devient + / - / ENTER ; chaque reglage d'un menu a ses fleches < >.
- Chaque fonction SHIFT est un petit bouton a part sous son bouton (EDIT, TAP, WRITE, SETTING, F/L, CLEAR...).
  EDIT de TRACK SEL et de MEASURE sont aussi des boutons. SHIFT reste disponible.
- Clic droit = deuxieme fonction (pads compris : editer un pas, memoriser une scene, lier une note).
- Clavier : fleches, PageUp/PageDown, Entree, Echap, 1-4 pour les pistes.

## v0.9.0 — 2026-12-07
Moteur sombre.
- 4 nouvelles sources par partial : FM (2 operateurs), WAVETABLE (12 tables calculees), STRING (corde, Karplus-Strong)
  et METAL (8 modeles de resonateurs). NOISE : blanc, rose, brun, crepitant, metallique.
- DRIVE par partial (SOFT, HARD, FOLD, BIT) avant le filtre ; filtres COMB et FORMANT.
- 200 sons sombres (DARK BASS, INDUS, DRONE, METAL, DIST LEAD, FM DARK, ATMOS, ORGANIC), en tete de la banque (328 sons).
- 16 nouveaux sons de batterie et 4 kits : INDUS METAL, DARK TECHNO, RUST, NOISE.
- Les sons de batterie generes ne depassent plus -1 dB.

## v0.8.1 — 2026-12-06
- La fenetre reprend le format du MC-101 (rectangle large, 1460 x 600) au lieu d'un carre.
- Elle s'ouvre a une taille qui tient dans l'ecran (mise a l'echelle de Windows comprise).
- L'ecran de detail devient optionnel : bouton ECRAN 2.
- Les textes des ecrans ne se chevauchent plus et retrecissent au lieu de deborder.

## v0.8.0 — 2026-12-06
Effets et mixage.
- 10 nouveaux MFX : CHORUS, FLANGER, PHASER, AUTO WAH, TREMOLO, AUTO PAN, COMPRESSOR, LIMITER, 3BAND EQ, PITCH SHIFTER (30 au total).
- Section MASTER : EQ 3 bandes parametrique et compresseur sur la sortie (PROJECT → M.EQ / M.COMP).
- Compresseur par piste (TRACK SEL EDIT → COMP).
- Sound Src CLIP : un son (Tone ou kit) par clip, echange au changement de clip, sauvegarde avec le projet.

## v0.7.0 — 2026-12-06
LOOPER complet.
- Time stretch (Play Mode STRETCH, par defaut) : la boucle suit le tempo sans changer de hauteur (WSOLA).
  TAPE garde l'ancien comportement (la hauteur suit le tempo).
- Pitch de la boucle : -12 a +12 demi-tons.
- OVERDUB (par defaut) : REC sur une boucle existante enregistre par-dessus ; REPLACE la remplace.
- Les boucles enregistrees a partir d'une mesure quelconque restent en phase avec le morceau.
- SLICE : 16 tranches sur les pads d'une piste DRUM + motif qui rejoue la boucle (tranches sauvees en WAV).

## v0.6.0 — 2026-12-06
Boucles et morceau.
- Piste LOOPER : enregistre la sortie (RESAMPLE) ou l'entree audio (INPUT) sur 1 a 16 mesures, calee sur le tempo,
  depart a la mesure. Chargement de WAV (glisser-deposer ou LOOPER EDIT), longueur devinee.
- Chaque boucle enregistree est sauvee en WAV 24 bits dans Documents/MCR7/Loops et rechargee avec le projet.
- 16 SCENES par projet (clips de chaque piste + tempo) : CLIP deux fois, SHIFT + pad memorise, pad rappelle.
- SCENE CHAIN : enchaine les scenes Start..End, chacune sur son nombre de mesures (mode morceau).
- Le plugin a maintenant une entree audio (source INPUT du LOOPER).

## v0.5.0 — 2026-12-06
Jeu en direct.
- SCATTER : 10 types (STUTTER, REPEAT, REVERSE, GATE, TAPE STOP, HALF SPEED, ROLL, BREAK, GLITCH, CHAOS),
  profondeur 1-10 sur VALUE, cale sur le tempo, choix des pistes concernees (SHIFT + SCATTER).
- ARPEGGIO par piste : UP, DOWN, UP&DOWN, RANDOM, AS PLAYED, vitesse en valeurs de note, 1-4 octaves, gate.
  Il tourne aussi a l'arret, et ses notes s'enregistrent dans le clip quand REC est arme.
- CHORD par piste : 14 accords (MAJ, MIN, 7, m7, MAJ7, SUS2, SUS4, 5TH, OCT, DIM, AUG, m9, ADD9, 6) et renversements.
- FIRST/LAST STEP (SHIFT + SEQ) : ne joue qu'une partie du clip.
- Banque de sons portee a 128 sons ANKS en 9 categories (nouvelles : PLUCK, STRINGS, BELL, SEQ).

## v0.4.0 — 2026-12-06
La facade du MC-101.
- Facade refaite d'apres la vraie machine : VOLUME, MULTI FX, FX PRM, FX DEPTH, ecran, VALUE en haut ;
  SHIFT, PROJECT, TRACK SEL (2x2), MEASURE, LED, PLAY, REC a gauche ; 4 faders ; CONTROL C1-C4 et
  SOUND / FILTER / MOD / FX ; EXIT, TEMPO, CLIP, SEQ, NOTE, SCATTER a droite ; 16 pads sur 2 rangees de 8.
- Ecran principal agrandi + ecran de detail au-dessus de la facade (4 pistes, listes completes, cases PARTIAL / WAVE).
- Menus a la Roland : pages de 4 reglages tournes avec C1-C4, < > pour les pages, SHIFT + < > pour les sections.
- VALUE choisit directement le son ou le kit de la piste ; SHIFT + VALUE saute de categorie ; tes sons et kits
  enregistres (Documents/MCR7) apparaissent dans la liste.
- Clavier du mode NOTE comme sur les pads : C D E F G A B C, dieses au-dessus, OCT- / OCT+, REST/TIE.
- Enregistrement pas a pas (REC a l'arret en mode NOTE).
- Bouton VOLUME, LED de mesure.
- 9 kits ANKS : ANKS, 808 STYLE, 909 STYLE, ELECTRO, INDUS, LO-FI, PERCUSSION, GLITCH, MINIMAL.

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
- v0.10 : import des projets MC-101 (.mpj), d'autres MFX ZEN-Core.
- v1.0 : finitions et reglages compares a l'oreille.
- v2.0 : version 8 pistes.
