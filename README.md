# RMC7 — groovebox 6 pistes pour Ableton

**RMC7** (anciennement MCR7) est une groovebox en plugin (VST3) et en application autonome, gratuite, publiée par **ANKS Labs**.
6 pistes, 16 clips par piste, un séquenceur pas à pas développé (réglages par pas, conditions, LOCKS, générateur), un grand écran de travail, l'habit commun des machines ANKS Labs.

La machine comprend une **banque ANKS de 328 sons**, dont 200 presets orientés techno, industriel et ambient, ainsi que **20 kits de batterie synthétisés**. Tu peux aussi charger tes propres samples et sauvegarder tes sons et tes kits.

[![Télécharger la dernière version](https://img.shields.io/badge/T%C3%A9l%C3%A9charger-derni%C3%A8re%20version-e33d49?style=for-the-badge)](../../releases/latest)

---

## Installation (Windows)

1. Clique sur le bouton **Télécharger** ci-dessus, puis sur le fichier `RMC7-vX.Y.Z-Windows.zip`.
2. Fais un clic droit sur le zip → **Extraire tout**.
3. Copie le dossier **`RMC7.vst3`** dans :
   `C:\Program Files\Common Files\VST3`
   (Windows demande une confirmation d'administrateur : accepte.)
   Tu avais le **MCR7** ? Supprime l'ancien dossier `RMC7.vst3` : c'est la même machine, renommée. Tes sets Ableton la retrouvent.
4. Ouvre Ableton Live → **Préférences** → **Plug-ins** → active **Utiliser le dossier système VST3** → clique **Rescanner**.
5. Le RMC7 apparaît dans **Plug-ins → ANKS Labs**. Glisse-le sur une piste MIDI.

Tu veux juste l'essayer sans Ableton ? Lance **`RMC7.exe`** (application autonome). Choisis ta carte son dans **Options → Audio/MIDI Settings**.

> Windows peut afficher « Windows a protégé votre ordinateur » au premier lancement de `RMC7.exe` : clique **Informations complémentaires → Exécuter quand même**. Le programme n'est pas signé, c'est tout.

Tes fichiers sont dans **Documents/RMC7** (sons, kits, samples, boucles, projets). Au premier lancement, ton ancien dossier Documents/MCR7 y est recopié.

---

## La façade

| Zone | Ce qu'on y fait |
| --- | --- |
| **Barre du haut** | STOP, PLAY, enregistrement, **BPM** (glisser, molette, double-clic = menu), TAP, scène en cours, niveau MASTER et volume, **ANNULER / REFAIRE**, **OUVRIR / SAUVER**. |
| **PISTES** (à gauche) | Les 6 pistes : clic = choisir, **clic droit = type** (TONE, DRUM, SAMPLER, LOOPER pour les pistes 4 à 6), **S** = solo, **M** = muet. Dessous : les 16 clips de la piste (clic = lancer, re-clic = arrêter, clic droit = le choisir pour l'éditer). |
| **Grand écran** | Les onglets **SEQUENCE**, **SON**, **MIXER**, **SCENES**, **FICHIERS**, puis les menus CLIP, PISTE, NOTE/ARP, EFFETS, SCATTER, REC, PROJET. |
| **PAS CHOISI** (à droite) | Les 8 réglages du pas choisi dans la grille, ses **LOCKS**, **MOTION**, **GENERER**, **FILL**. |
| **EDITION** | Choisis sur quoi tu agis (**PAS**, **LIGNE**, **PISTE**, **SCENE**), puis COPIER, COLLER, EFFACER, VIDER LE CLIP, DÉCALER, INVERSER, DOUBLER. |
| **SON** | Les 5 rangées **SOUND / ENV / FILTER / MOD / FX** et les potards C1-C4. Dans un menu, C1-C4 règlent les 4 réglages encadrés. |
| **PADS** | **JOUER**, **PAS**, **CLIPS**, **SCÈNES**, **SCATTER** : ce que font les 16 pads. |
| **Ligne d'aide** (tout en bas) | Dit ce que fait l'élément sous la souris. |

### Le séquenceur (onglet SEQUENCE)
- **Batterie** : une ligne par pad. **Clic = poser un coup**, **clic droit = l'effacer**, **glisser = peindre ou gommer**, molette = vélocité. Clic sur un nom = choisir l'instrument et l'entendre. **VIDER** efface la ligne.
- **Synthé / sampler** : un piano roll. **Clic = poser une note**, tire vers la droite pour la rallonger, clic droit = l'effacer. Molette sur le clavier (ou OCTAVE - / +) pour monter ou descendre.
- Sous la grille : les **vélocités** (glisse la souris sur les barres), les pages de 16 pas (jusqu'à 128 pas), la **LONGUEUR** du clip (clic droit sur - / + : 16 pas d'un coup), DÉBUT/FIN.
- **Le pas choisi** (clic sur un pas, ou les flèches du clavier) s'affiche à droite :
  - batterie : PITCH, VÉLOCITÉ, DECAY, PROBABILITÉ, CONDITION, DÉCALAGE, ROULEMENT, GAIN ;
  - synthé : NOTE, VÉLOCITÉ, DURÉE, PROBABILITÉ, CONDITION, DÉCALAGE, ROULEMENT, GLISSÉ.
- **Conditions** : TOUJOURS, **FILL** (joue quand FILL est tenu), **!FILL**, **1ER** (seulement au premier passage), **!1ER**, et **A:B** (joue au passage A d'un cycle de B boucles : 1:2, 3:4, 2:8…).
- **LOCKS** : allume LOCKS, puis tourne un potard C1-C4 : il ne change que le pas choisi (point doré dans la grille). Au pas suivant, le son reprend son réglage. La liste montre les LOCKS du pas, **x** pour en retirer un.
- **GENERER** : rythme euclidien, hasard léger ou fort, accidents, vélocités, probabilités, roulements, conditions ou décalages au hasard. **Ctrl+Z** si ça ne plaît pas.

### Clavier
| Touche | Effet |
| --- | --- |
| Espace | Lecture / arrêt |
| 1 à 6 | Choisir la piste |
| Flèches | SEQUENCE : changer de pas (gauche/droite) et d'instrument ou de note (haut/bas). FICHIERS : son / banque. Menus : réglage / valeur. |
| Entrée | FICHIERS : garder le son écouté. Menus : lancer l'action. |
| Ctrl+Z / Ctrl+Y | Annuler / refaire (64 fois) |
| Ctrl+C / Ctrl+V | Copier / coller (selon PAS, LIGNE, PISTE, SCENE) |
| Suppr | Effacer |
| Ctrl+S / Ctrl+O | Sauver / ouvrir |
| Échap | Fermer le menu |

### FICHIERS : écouter avant de garder
**▲ ▼** passent au son précédent ou suivant, **◄ ►** changent de banque. Le son change tout de suite, même pendant la lecture. **ENTRÉE**, **GARDER** ou un 2e clic sur le son = je le garde. Si tu changes d'onglet ou de piste sans le garder, la piste reprend son son d'avant. Pareil pour les kits et les samples.

---

## Ce que contient la machine

**Les 5 rangées de C1-C4** (même logique pour toutes les pistes)
| Rangée | C1 | C2 | C3 | C4 |
| --- | --- | --- | --- | --- |
| SOUND | PITCH | GAIN | DRIVE | TONE (sombre ↔ brillant) |
| ENV | ATTACK | DECAY | SUSTAIN | RELEASE |
| FILTER | TYPE | CUTOFF | RESO | ENV AMOUNT |
| MOD | PITCH DROP | DROP TIME | PAN | VARIATION |
| FX | EFFET | son réglage | REVERB | DELAY |

Sur une piste TONE, FILTER et MOD pilotent le filtre et les LFO de tout le son ; sur une piste SAMPLER, MOD règle START, END, MODE et ROOT.
Batterie : en Env Mode NO-SUS, le son monte (ATTACK), descend vers SUSTAIN pendant DECAY, puis s'éteint (RELEASE) ; DECAY au maximum = tout le sample.

**Piste TONE : le synthé, organisé comme ZEN-Core**
- Jusqu'à **4 partials** par son. Chacun a sa source, son pitch, son filtre, son ampli, 2 LFO, 2 Step LFO et un EQ.
- **8 sources** : VA (9 formes), SuperSAW, NOISE (blanc, rose, brun, crépitant, métallique), **PCM** (ton sample), **FM** (2 opérateurs, feedback, enveloppe d'index), **WAVETABLE** (12 tables calculées, position modulable), **STRING** (corde pincée, frottée ou raclée) et **METAL** (8 modèles de résonateurs : cloche, gong, plaque, tuyau, barre, cloche fêlée, tôle, enclume).
- **DRIVE** par partial, avant le filtre : SOFT, HARD, FOLD (repliement), BIT.
- **STRUCTURE** des paires 1-2 et 3-4 : SYNC, RING, XMOD, XMOD2.
- Filtre **TVF** (LPF, BPF, HPF, PKG, **COMB** métallique, **FORMANT** voyelles) ou **VCF** (TYPE-JP, TYPE-M, TYPE-P en -12/-18/-24 dB), plus un HPF séparé.
- Enveloppes à la Roland (T1-T4, L0-L4) pour le pitch, le filtre et l'ampli.
- Unison 2 à 8 voix, zones de clavier et de vélocité par partial, Analog Feel.
- **MATRIX** : vélocité, molette, aftertouch, CC74, note ou pitch bend vers 12 destinations.
- Les boutons C1-C4 agissent sur tout le son à la fois (décalages de cutoff, résonance, enveloppes, LFO).
- **Banque ANKS de 328 sons** : d'abord 200 sons sombres pour la techno lourde, l'industriel et l'ambient (DARK BASS, INDUS, DRONE, METAL, DIST LEAD, FM DARK, ATMOS, ORGANIC), puis les 128 sons de base. Sauvegarde de tes sons (`.mcr7tone`).
- **CHORD** (14 accords, renversements) et **ARPEGGIO** (UP, DOWN, UP&DOWN, RANDOM, AS PLAYED, 1 à 4 octaves) par piste : onglet NOTE/ARP.

**Piste DRUM : les instruments**
- 16 instruments, chacun avec **3 couches** de samples (WAVE 1-3) : fondu selon la vélocité, accord, niveau, pan, début/fin, reverse, gain.
- Pitch drop, vraie ADSR, filtre multimode avec enveloppe, DRIVE, TONE, VARIATION, Voice MULTI/SINGLE, Env Mode NO-SUS/SUSTAIN, choke groups.
- **20 kits ANKS** fabriqués par synthèse (808, 909, 606, CR-78, TECHNO, BERLIN, DUB TECHNO, MINIMAL, EBM, INDUS, INDUS METAL, RUST, NOISE, ACID, ELECTRO, AMBIENT, LO-FI, GLITCH, DARK TECHNO, HARD TECHNO) + sauvegarde de tes kits (`.mcr7kit`).
- **Même plan de pads dans tous les kits** (comme les kits Roland) :

| 1 BASSE | 2 CLAP | 3 HAT FERMÉ | 4 HAT OUVERT | 5 CYMBALE | 6 RIDE / CLAVES | 7 SHAKER | 8 COWBELL |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **9 KICK** | **10 SNARE** | **11 TOM GRAVE** | **12 TOM MÉDIUM** | **13 TOM AIGU** | **14 CONGA AIGUË** | **15 CONGA MÉD.** | **16 CONGA GRAVE** |

Le hat fermé coupe le hat ouvert.

**Piste SAMPLER** (clic droit sur la piste → SAMPLER)
- Un sample par piste, pris dans `Documents/RMC7/Samples` (ou tes boucles de `Documents/RMC7/Loops`) depuis l'onglet SONS, ou glissé sur la machine.
- **KEY** : le sample se joue au clavier des pads, **ROOT** = la note où il sonne à sa hauteur d'origine. LOOP, REVERSE, START / END.
- **SLICE** : le sample est coupé en 4, 8 ou 16 tranches, une par pad ; le séquenceur rejoue les tranches.
- ADSR, filtre avec enveloppe, DRIVE, TONE, effet, reverb et delay comme les autres pistes. Réglages complets : onglet **SON**.

**Effets (MULTI FX)** : 30 effets qui sculptent le son
- Filtres : SUPER FILTER, MULTI MODE FILTER, STEP FILTER, ISOLATOR
- Distorsions : OVERDRIVE, DISTORTION, FUZZ, HMS DISTORTION, SATURATOR, WARM SATURATOR
- Lo-fi : BIT CRUSHER, LOFI COMPRESS
- Delays : DELAY, TAPE ECHO, REVERSE DELAY
- Répétitions : DJFX LOOPER, BPM LOOPER (beat repeat), SLICER, RING MODULATOR
- Modulation : CHORUS, FLANGER, PHASER, AUTO WAH, TREMOLO, AUTO PAN
- Dynamique et autres : COMPRESSOR, LIMITER, 3BAND EQ, PITCH SHIFTER
- Un effet par son (TONE EDIT → MFX), un par kit (KIT EDIT → MFX) et un global (onglet **MIXER** : EFFET GÉNÉRAL et ses deux potards ; onglet EFFETS pour le choisir).

**MASTER** (PROJECT → M.EQ / M.COMP) : EQ 3 bandes et compresseur sur toute la sortie (ils s'appliquent aussi aux boucles en RESAMPLE).

**Compresseur par piste** (onglet PISTE → COMP) : seuil, ratio, attaque, relâchement, gain. Idéal pour tasser une batterie.

**Un son par clip** (onglet PISTE → Sound Src CLIP) : chaque clip garde son propre son (Tone ou kit) ; changer de clip change le son. Au passage en CLIP, tous les clips partent du son actuel de la piste.

**SCATTER** : 10 effets de lecture calés sur le tempo (STUTTER, REPEAT, REVERSE, GATE, TAPE STOP, HALF SPEED, ROLL, BREAK, GLITCH, CHAOS). Bloc PADS → **SCATTER**, puis un pad 1 à 10 ; la profondeur (1 à 10) se règle dans l'onglet SCATTER, le pad 16 coupe. Onglet SCATTER : les pistes concernées.

**Piste LOOPER** : une piste peut devenir LOOPER (clic droit sur la piste, pistes 4 à 6). Elle enregistre en boucle la sortie de la machine (RESAMPLE) ou l'entrée audio (INPUT), calée sur le tempo.
- **clic droit sur ◄ ►** choisit la longueur : 1, 2, 4, 8 ou 16 mesures.
- **REC** arme l'enregistrement, qui démarre à la mesure suivante ; la boucle se rejoue toute seule ensuite.
- Glisse un WAV sur la machine pour le charger dans le clip en cours : la longueur en mesures est devinée.
- Chaque boucle enregistrée est gardée en WAV 24 bits dans `Documents/RMC7/Loops` (nom = projet, piste, tempo, mesures).
- Onglet SON : LOOPER EDIT (source, longueur, charger, effacer, ouvrir le dossier des boucles, MFX).
- **Play Mode** : STRETCH (par défaut) garde la hauteur quand le tempo change ; TAPE fait comme une bande (la hauteur suit le tempo). **Pitch** transpose la boucle de -12 à +12 demi-tons en STRETCH.
- **Rec Mode** : OVERDUB (par défaut) enregistre par-dessus la boucle existante, REPLACE la remplace.
- **SLICE** : coupe la boucle en 16 tranches posées sur les pads d'une autre piste (qui devient DRUM), avec le motif qui la rejoue. Tu peux ensuite déplacer, couper ou répéter les tranches dans le SEQ. Les tranches sont aussi gardées en WAV dans `Documents/RMC7/Loops/Slices`.

**SCENES** : bloc PADS → **SCÈNES**, les pads deviennent 16 scènes. **Clic droit sur un pad** mémorise les clips en cours et le tempo, **clic** rappelle la scène à la mesure suivante. Onglet **SCENES** : **SCENE CHAIN** joue les scènes à la suite (de Start à End), chacune pendant son nombre de mesures. C'est le mode morceau.

**FIRST/LAST STEP** (bouton DÉBUT/FIN sous la grille) : ne joue qu'une partie du clip, par exemple les pas 5 à 8.

**MOTION** : les mouvements des boutons C1-C4 s'enregistrent pas à pas (REC + PLAY, puis tourne un bouton). Le **MOTION DESIGNER** (bouton MOTION, à droite) dessine une courbe (SIN, TRI, SAW, SQR, RND, COS) sur un bouton.

**Séquenceur et projet**
- 6 pistes, 16 clips par piste, jusqu'à 128 pas (Scale, Mode, Shuffle, Transpose).
- STEP EDIT : probabilité (MTE), sous-pas (SUB), décalage (STA), longueur.
- Enregistrement en direct quantifié, Reverb et Delay globaux, suivi du tempo d'Ableton.

**Glisser-déposer** : un WAV sur un pad de batterie le charge ; sur une piste TONE il devient l'oscillateur PCM du partial choisi. Les fichiers `.mcr7`, `.mcr7tone` et `.mcr7kit` se chargent aussi en les glissant sur la machine.

La suite est prévue dans [CHANGELOG.md](CHANGELOG.md).

---

## Compiler soi-même (pour les curieux)

Il faut CMake 3.22+ et Visual Studio (ou GCC/Clang sous Linux). JUCE est téléchargé automatiquement.

```
cmake -S . -B build
cmake --build build --config Release --target MCR7_VST3 MCR7_Standalone
```

Une nouvelle version publiée = changer le numéro dans `CMakeLists.txt` et pousser sur `main` : GitHub compile et met le zip dans **Releases**.

## Licence

Code sous licence **AGPL-3.0** (le framework JUCE utilisé est distribué sous cette licence pour les projets libres).
MCR7 n'est ni affilié à Roland ni approuvé par Roland. Les noms de fabricants servent uniquement à décrire l'inspiration.

## Attribution / Paternité

**Aniki Shad / ANKS Labs — RMC7.** Si vous réutilisez les contributions originales d'ANKS Labs lorsque la licence le permet, merci de citer leur auteur et [le projet source](https://github.com/olivershadd-star/RMC7). Respectez les licences et crédits des tiers. Cette mention ne change pas la licence du dépôt.

If you reuse original ANKS Labs contributions where permitted, please credit **Aniki Shad / ANKS Labs** and link to the original project. Preserve third-party notices and applicable licences. This notice does not grant additional rights or change the project's licence.
