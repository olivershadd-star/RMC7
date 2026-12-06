# MCR7 — groovebox 4 pistes pour Ableton

**MCR7** est une groovebox en plugin (VST3) et en application autonome, gratuite, publiée par **ANKS Labs**.
Elle reprend l'organisation et la logique de navigation d'une groovebox matérielle à 4 pistes et 16 clips par piste : un bouton seul choisit ce que font les boutons ou les pads, **SHIFT + ce bouton** ouvre son menu.

La machine est livrée **sans banque de sons** : tu charges tes propres samples. Elle contient seulement un petit kit de batterie fabriqué par synthèse pour pouvoir jouer tout de suite.

[![Télécharger la dernière version](https://img.shields.io/badge/T%C3%A9l%C3%A9charger-derni%C3%A8re%20version-35d0c0?style=for-the-badge)](../../releases/latest)

---

## Installation (Windows)

1. Clique sur le bouton **Télécharger** ci-dessus, puis sur le fichier `MCR7-vX.Y.Z-Windows.zip`.
2. Fais un clic droit sur le zip → **Extraire tout**.
3. Copie le dossier **`MCR7.vst3`** dans :
   `C:\Program Files\Common Files\VST3`
   (Windows demande une confirmation d'administrateur : accepte.)
4. Ouvre Ableton Live → **Préférences** → **Plug-ins** → active **Utiliser le dossier système VST3** → clique **Rescanner**.
5. Le MCR7 apparaît dans **Plug-ins → ANKS Labs**. Glisse-le sur une piste MIDI.

Tu veux juste l'essayer sans Ableton ? Lance **`MCR7.exe`** (application autonome). Choisis ta carte son dans **Options → Audio/MIDI Settings**.

> Windows peut afficher « Windows a protégé votre ordinateur » au premier lancement de `MCR7.exe` : clique **Informations complémentaires → Exécuter quand même**. Le programme n'est pas signé, c'est tout.

---

## Prise en main en 2 minutes

| Tu veux… | Fais… |
| --- | --- |
| Lancer / arrêter | **PLAY** (ou barre d'espace). Dans Ableton, le transport d'Ableton pilote la machine. |
| Choisir une piste | **TRACK 1-4**. Clic droit sur TRACK = arrêter / relancer la piste. |
| Programmer un rythme | Piste 1 (DRUM) → **SEQ** → touche les pads (1 pad = 1 pas). **VALUE** choisit l'instrument. |
| Jouer des notes | **NOTE** → les pads deviennent un clavier (piste TONE) ou les 16 instruments (piste DRUM). |
| Enregistrer en jouant | **REC** puis **PLAY**, et joue sur les pads ou ton clavier MIDI. |
| Changer de clip | **CLIP** → touche un pad. Le changement se fait à la mesure suivante. |
| Régler le son | **SOUND / FILTER / MOD / FX** choisissent ce que font les boutons **C1-C4**. |
| Changer de son | **SHIFT + SOUND** → onglet **LIBRARY** → choisis un son ANKS (clic sur VALUE pour valider). |
| Effet global | **MULTI FX** allume/éteint l'effet global, **FX PRM** / **FX DEPTH** le pilotent. **SHIFT + MULTI FX** choisit l'effet. |
| Effet d'une piste | Bouton **FX** : C1 / C2 = les 2 réglages principaux de l'effet du son, C3 / C4 = envois Reverb et Delay. |
| Enregistrer des mouvements | **REC** puis **PLAY**, et tourne C1-C4 : c'est MOTION. **SHIFT + MOD** pour le DESIGNER ou pour effacer. |
| Éditer un pas | **SHIFT + pad** en mode SEQ → C1-C4 = NOTE / VEL / STA / LEN (TONE) ou VEL / STA / MTE / SUB (DRUM). |
| Charger un sample | Piste DRUM : glisse un fichier WAV sur un pad. Ou **SHIFT + SOUND** → LOAD SAMPLE. |
| Enregistrer le projet | **SHIFT + TEMPO** (WRITE). Le projet est aussi sauvé avec ton set Ableton. |

**SHIFT** se clique une fois puis on clique le bouton voulu (ou on tient la touche Maj du clavier).
Dans un menu : **VALUE** change la valeur, la molette sur l'écran déplace le curseur, un clic sur VALUE valide une action, **EXIT** ferme.

### Les raccourcis SHIFT

| Bouton | Seul | SHIFT + bouton |
| --- | --- | --- |
| SOUND | C1-C4 = son | TONE EDIT / KIT EDIT |
| FILTER | C1-C4 = filtre | UTILITY |
| MOD | C1-C4 = modulation | MOTION (DESIGNER, CLEAR) |
| FX | C1-C4 = effet du son + envois | COPY |
| MULTI FX | allumer / éteindre l'effet global | FX EDIT (MFX, Reverb, Delay) |
| TRACK 1-4 | choisir la piste | TRACK SETTING (type TONE/DRUM, mixage) |
| < > | changer de mesure | CLIP EDIT |
| PROJECT | menu projet | CLEAR (puis un pad) |
| TEMPO | tempo | WRITE |
| REC | armer l'enregistrement | réglages d'enregistrement |
| CLIP | mode CLIP | CLIP EDIT |
| NOTE | mode NOTE | NOTE MODE SETTING |
| EXIT | retour | TAP TEMPO |

---

## Ce que contient la machine (v0.3)

**Piste TONE : le synthé, organisé comme ZEN-Core**
- Jusqu'à **4 partials** par son. Chacun a son oscillateur (VA 9 formes, SuperSAW, NOISE ou **PCM** avec ton propre sample), son pitch, son filtre, son ampli, 2 LFO, 2 Step LFO et un EQ.
- **STRUCTURE** des paires 1-2 et 3-4 : SYNC, RING, XMOD, XMOD2.
- Filtre **TVF** (LPF, BPF, HPF, PKG) ou **VCF** (TYPE-JP, TYPE-M, TYPE-P en -12/-18/-24 dB), plus un HPF séparé.
- Enveloppes à la Roland (T1-T4, L0-L4) pour le pitch, le filtre et l'ampli.
- Unison 2 à 8 voix, zones de clavier et de vélocité par partial, Analog Feel.
- **MATRIX** : vélocité, molette, aftertouch, CC74, note ou pitch bend vers 12 destinations.
- Les boutons C1-C4 agissent sur tout le son à la fois (décalages de cutoff, résonance, enveloppes, LFO).
- **Banque ANKS** de 30 sons originaux (basses, leads, nappes, claviers, effets) + sauvegarde de tes sons (`.mcr7tone`).

**Piste DRUM : les instruments**
- 16 instruments, chacun avec **3 couches** de samples (WAVE 1-3) : fondu selon la vélocité, accord, niveau, pan, début/fin, reverse, gain.
- Enveloppes de pitch, de filtre et d'ampli, filtre multimode, Voice MULTI/SINGLE, Env Mode NO-SUS/SUSTAIN, mute groups.
- **Kit ANKS** de 16 sons fabriqués par synthèse + sauvegarde de tes kits (`.mcr7kit`).

**Effets (MULTI FX)** : 20 effets qui sculptent le son
- Filtres : SUPER FILTER, MULTI MODE FILTER, STEP FILTER, ISOLATOR
- Distorsions : OVERDRIVE, DISTORTION, FUZZ, HMS DISTORTION, SATURATOR, WARM SATURATOR
- Lo-fi : BIT CRUSHER, LOFI COMPRESS
- Delays : DELAY, TAPE ECHO, REVERSE DELAY
- Répétitions : DJFX LOOPER, BPM LOOPER (beat repeat), SLICER, RING MODULATOR
- Un effet par son (TONE EDIT → MFX), un par kit (KIT EDIT → MFX) et un global sur le bouton **MULTI FX**, piloté par **FX PRM** et **FX DEPTH**.

**MOTION** : les mouvements des boutons C1-C4 s'enregistrent pas à pas (REC + PLAY, puis tourne un bouton). Le **MOTION DESIGNER** (SHIFT + MOD) dessine une courbe (SIN, TRI, SAW, SQR, RND, COS) sur un bouton.

**Séquenceur et projet**
- 4 pistes, 16 clips par piste, jusqu'à 128 pas (Scale, Mode, Shuffle, Transpose).
- STEP EDIT : probabilité (MTE), sous-pas (SUB), décalage (STA), longueur.
- Enregistrement en direct quantifié, Reverb et Delay globaux, suivi du tempo d'Ableton.

**Glisser-déposer** : un WAV sur un pad de batterie le charge ; sur une piste TONE il devient l'oscillateur PCM du partial choisi. Les fichiers `.mcr7`, `.mcr7tone` et `.mcr7kit` se chargent aussi en les glissant sur la machine.

La suite est prévue dans [CHANGELOG.md](CHANGELOG.md) : v0.4 (Looper, Scatter, accords, arpégiateur), v0.5 (reste des effets, compresseur, EQ), puis v1.0 et une version 8 pistes.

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
