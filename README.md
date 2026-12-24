# RMC7 — groovebox 6 pistes pour Ableton

**RMC7** (anciennement MCR7) est une groovebox en plugin (VST3) et en application autonome, gratuite, publiée par **ANKS Labs**.
6 pistes, 16 clips par piste, un séquenceur pas à pas développé (réglages par pas, conditions, LOCKS, générateur), tout le son sur une seule page, 8 potards qui suivent ce que tu règles et un vrai support de contrôleur MIDI, l'habit commun des machines ANKS Labs.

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

![La RMC7, onglet SON](docs/rmc7-son.png)

| Zone | Ce qu'on y fait |
| --- | --- |
| **Barre du haut** | STOP, PLAY, REC, **BPM** (glisser ou molette), TAP, niveau, messages de la machine, ANNULER / REFAIRE, OUVRIR / SAUVER, PROJET, **CONTROLEUR**. |
| **À gauche** | Les 6 pistes : clic = choisir, **clic droit = type** (TONE, DRUM, SAMPLER, LOOPER pour les pistes 4 à 6), **S** = seule, **M** = coupée. Dessous, les 16 **clips** de la piste, les 16 **scènes** et leur enchaînement. |
| **Grand écran** | Quatre onglets : **SEQUENCE**, **SON**, **MIXER**, **FICHIERS** (touches F1 à F4). |
| **K1 à K8** | Les 8 potards. **Clique sur un bloc de l'écran : ils prennent ses réglages**, et ceux de ton contrôleur aussi. Les cases au-dessus font la même chose. |
| **Bande de jeu** | Un clavier de 3 octaves pour les synthés, 16 pads pour la batterie et les tranches, ou les 10 effets **SCATTER**. À droite : arpège, accord, vélocité. |
| **Ligne d'aide** (tout en bas) | Dit ce que fait l'élément sous la souris. |

### Régler un potard
Glisser haut/bas ou molette = régler. **Maj** = réglage fin. **Double-clic** = valeur d'origine. **Clic droit** = l'assigner au contrôleur, dessiner un mouvement (vague, triangle, montée, descente, carré, hasard) ou effacer ce mouvement.

### Onglet SON : tout sur une page
Les blocs suivent le trajet du son : **oscillateur → hauteur → filtre → 3 enveloppes → LFO → voix → effet**. Rien n'est caché dans une liste.
- **Les courbes se tirent à la souris** : le point du filtre (gauche/droite = cutoff, haut/bas = résonance), les points des enveloppes (temps et niveau), les 16 pas des LFO à pas, le début et la fin d'un sample.
- Un son de synthé a 4 couches, les **partiels** (en haut à droite) : clic = régler cette couche, pastille = l'allumer, clic droit = copier ses réglages.
- Bloc **VOIX** : SON (volume, octave, mono/poly, glissé…), UNISON (et EQ), MELANGE (SYNC, RING, XMOD entre partiels), MATRICE, ZONES (clavier et vélocité), TOUT (les réglages qui agissent sur tous les partiels à la fois).
- Batterie : les 16 instruments en haut, puis le sample et ses 3 couches, le son du pad, l'enveloppe, la chute de hauteur, le filtre, l'effet.

### Onglet SEQUENCE
- **Batterie** : une ligne par pad. **Clic = poser un coup**, **clic droit = l'effacer**, **glisser = peindre ou gommer**, molette = vélocité. Clic sur un nom = choisir l'instrument et l'entendre. **VIDER** efface la ligne.
- **Synthé / sampler** : un piano roll. **Clic = poser une note**, tire vers la droite pour la rallonger, clic droit = l'effacer.
- En haut : choisis sur quoi tu agis (**PAS**, **LIGNE**, **PISTE**, **SCENE**), puis COPIER, COLLER, EFFACER, décaler, INVERSER, DOUBLER, VIDER LE CLIP, **GENERER**, **FILL**.
- **Le pas choisi** se règle à droite : vélocité, probabilité, condition, décalage, roulement, et note / durée / glissé (synthé) ou pitch / decay / gain (batterie).
- **Conditions** : TOUJOURS, **FILL** (joue quand FILL est tenu), **!FILL**, **1ER** (seulement au premier passage), **!1ER**, et **A:B** (joue au passage A d'un cycle de B boucles : 1:2, 3:4, 2:8…).
- **LOCKS** : allume LOCKS, puis tourne **n'importe quel potard**, à l'écran ou sur ton contrôleur : il ne change que le pas choisi (point doré dans la grille). Jusqu'à 16 réglages par clip.
- **CLIP** : longueur (jusqu'à 128 pas), départ, vitesse, sens, shuffle, transpose, mouvements, et un son par piste ou **un son par clip**.
- **REC à l'arrêt = pas à pas** : chaque note jouée sur la bande de jeu s'écrit sur le pas suivant.

### Onglet MIXER
Pour chaque piste : pan, reverb, delay, scatter, compresseur, fader, niveau, SOLO, MUTE. À droite : effet général, reverb, delay, compresseur et EQ sur toute la sortie, volume master.

### Onglet FICHIERS : écouter avant de garder
Clique sur un son : il change tout de suite, même pendant la lecture. **2e clic, ENTRÉE ou GARDER** = tu le prends. Si tu changes d'onglet ou de piste sans le garder, la piste reprend son son d'avant. Tourner un potard pendant l'écoute = le garder. Les flèches ◄ ► de l'onglet SON font la même chose sans quitter la page.

### Clavier de l'ordinateur
| Touche | Effet |
| --- | --- |
| Espace | Lecture / arrêt |
| 1 à 6 | Choisir la piste |
| F1 à F4 | SEQUENCE, SON, MIXER, FICHIERS |
| Flèches | SEQUENCE : changer de pas et d'instrument ou de note. SON et FICHIERS : son précédent / suivant (haut/bas). FICHIERS : banque (gauche/droite). |
| Entrée | Garder le son écouté |
| Ctrl+Z / Ctrl+Y | Annuler / refaire dans le séquenceur (64 fois) |
| Ctrl+C / Ctrl+V / Suppr | Copier / coller / effacer |
| Ctrl+S / Ctrl+O | Sauver / ouvrir |
| Échap | Annuler l'écoute, éteindre LOCKS, fermer CONTROLEUR |

---

## Brancher un contrôleur MIDI

Dans Ableton : la piste de la RMC7 doit recevoir ton contrôleur (MIDI From) et être armée ou en Monitor **In**. En application autonome : **Options → Audio/MIDI Settings**.

**MPK Mini (MK4 ou autre) et tout contrôleur à 8 potards**
1. Bouton **CONTROLEUR** → **APPRENDRE LES 8 POTARDS**.
2. Tourne tes 8 potards un par un, dans l'ordre. C'est fini : ils suivent le bloc sur lequel tu cliques.
3. Si tes potards sont réglés en mode relatif, allume **SANS FIN** sur leurs lignes.

**Akai MIDImix** : bouton **CONTROLEUR** → **REGLAGE TOUT FAIT**. Rangée du haut = K1 à K8 ; colonnes 1 à 6 = reverb, delay, volume, MUTE, SOLO et choix de la piste ; colonnes 7 et 8 = effet général, reverb et delay, PLAY, STOP, FILL, REC ; BANK = page de potards ; dernier fader = master.

**N'importe quelle commande** : clic droit sur un potard, un fader, un bouton, un clip, une scène ou un effet SCATTER → **Assigner au contrôleur**, puis bouge la commande.

- **Pas de saut** : un potard ne prend la main qu'en passant sur la valeur affichée. En attendant, un petit rond montre où il est.
- **Pads** : sur le canal 10, ils jouent toujours la batterie (piste 1) pendant que ton clavier joue la piste choisie. Ça se coupe dans CONTROLEUR.
- Tes commandes sont gardées dans `Documents/RMC7/controleur.xml` et valent pour tous tes projets. Elles marchent aussi quand la fenêtre est fermée.

---

## Ce que contient la machine

**Piste TONE : le synthé, organisé comme ZEN-Core**
- Jusqu'à **4 partials** par son. Chacun a sa source, son pitch, son filtre, son ampli, 2 LFO, 2 Step LFO et un EQ.
- **8 sources** : VA (9 formes), SuperSAW, NOISE (blanc, rose, brun, crépitant, métallique), **PCM** (ton sample), **FM** (2 opérateurs, feedback, enveloppe d'index), **WAVETABLE** (12 tables calculées, position modulable), **STRING** (corde pincée, frottée ou raclée) et **METAL** (8 modèles de résonateurs : cloche, gong, plaque, tuyau, barre, cloche fêlée, tôle, enclume).
- **DRIVE** par partial, avant le filtre : SOFT, HARD, FOLD (repliement), BIT.
- **STRUCTURE** des paires 1-2 et 3-4 : SYNC, RING, XMOD, XMOD2.
- Filtre **TVF** (LPF, BPF, HPF, PKG, **COMB** métallique, **FORMANT** voyelles) ou **VCF** (TYPE-JP, TYPE-M, TYPE-P en -12/-18/-24 dB), plus un HPF séparé.
- Enveloppes à la Roland (T1-T4, L0-L4) pour le pitch, le filtre et l'ampli.
- Unison 2 à 8 voix, zones de clavier et de vélocité par partial, Analog Feel.
- **MATRIX** : vélocité, molette, aftertouch, CC74, note ou pitch bend vers 12 destinations.
- La page de potards PRINCIPAL agit sur tout le son à la fois (cutoff, résonance, enveloppes, drive, tone).
- **Banque ANKS de 328 sons** : d'abord 200 sons sombres pour la techno lourde, l'industriel et l'ambient (DARK BASS, INDUS, DRONE, METAL, DIST LEAD, FM DARK, ATMOS, ORGANIC), puis les 128 sons de base. Sauvegarde de tes sons (`.mcr7tone`).
- **CHORD** (14 accords, renversements) et **ARPEGGIO** (UP, DOWN, UP&DOWN, RANDOM, AS PLAYED, 1 à 4 octaves) par piste : à droite du clavier.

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
- Un sample par piste, pris dans `Documents/RMC7/Samples` (ou tes boucles de `Documents/RMC7/Loops`) depuis l'onglet FICHIERS, ou glissé sur la machine.
- **KEY** : le sample se joue au clavier, **NOTE ORIG.** = la note où il sonne à sa hauteur d'origine. BOUCLE, ENVERS, début et fin.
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
- Un effet par piste (onglet **SON**, bloc EFFET) et un effet général (onglet **MIXER**), avec tous leurs réglages.

**MASTER** (onglet MIXER) : EQ 3 bandes et compresseur sur toute la sortie (ils s'appliquent aussi aux boucles en RESAMPLE).

**Compresseur par piste** (onglet MIXER) : seuil, ratio, attaque, relâchement, gain. Idéal pour tasser une batterie.

**Un son par clip** (onglet SEQUENCE, bloc CLIP → SON PAR : CLIP) : chaque clip garde son propre son (Tone ou kit) ; changer de clip change le son. Au passage en CLIP, tous les clips partent du son actuel de la piste.

**SCATTER** : 10 effets de lecture calés sur le tempo (STUTTER, REPEAT, REVERSE, GATE, TAPE STOP, HALF SPEED, ROLL, BREAK, GLITCH, CHAOS). Bouton **SCATTER** de la bande de jeu, puis un des 10 effets (re-clic = arrêt) ; la profondeur se règle à droite, les pistes concernées dans le MIXER.

**Piste LOOPER** : une piste peut devenir LOOPER (clic droit sur la piste, pistes 4 à 6). Elle enregistre en boucle la sortie de la machine (RESAMPLE) ou l'entrée audio (INPUT), calée sur le tempo.
- Onglet **SON** : longueur (1 à 16 mesures), source, charger, effacer, dossier, découpage, effet.
- **REC** arme l'enregistrement, qui démarre à la mesure suivante ; la boucle se rejoue toute seule ensuite.
- Glisse un WAV sur la machine pour le charger dans le clip en cours : la longueur en mesures est devinée.
- Chaque boucle enregistrée est gardée en WAV 24 bits dans `Documents/RMC7/Loops` (nom = projet, piste, tempo, mesures).
- **LECTURE** : STRETCH (par défaut) garde la hauteur quand le tempo change ; TAPE fait comme une bande (la hauteur suit le tempo). **HAUTEUR** transpose la boucle de -12 à +12 demi-tons en STRETCH.
- **ENREG.** : OVERDUB (par défaut) enregistre par-dessus la boucle existante, REPLACE la remplace.
- **DECOUPER** : coupe la boucle en 16 tranches posées sur les pads d'une autre piste (qui devient DRUM), avec le motif qui la rejoue. Tu peux ensuite déplacer, couper ou répéter les tranches dans l'onglet SEQUENCE. Les tranches sont aussi gardées en WAV dans `Documents/RMC7/Loops/Slices`.

**SCENES** : 16 cases à gauche, sous les clips. **Clic sur une case vide** = mémoriser les clips en cours et le tempo ; **clic sur une scène** = la rappeler à la mesure suivante ; **clic droit** = la durée en mesures, l'effacer, la mémoriser à nouveau. **ENCHAINER** joue les scènes à la suite, de la première à la dernière choisie : c'est le mode morceau.

**Mouvements** : REC + PLAY, puis tourne n'importe quel potard de son ou de mixage : le geste s'enregistre pas à pas et se rejoue. Un petit trait rouge marque les potards qui ont un mouvement. Ou clic droit → **Dessiner un mouvement**.

**Séquenceur et projet**
- 6 pistes, 16 clips par piste, jusqu'à 128 pas.
- Enregistrement en direct quantifié, Reverb et Delay globaux, suivi du tempo d'Ableton.

**Glisser-déposer** : un WAV (ou plusieurs) sur un pad de batterie le charge ; sur une piste TONE il devient l'oscillateur PCM du partial choisi. Les fichiers `.rmc7`, `.mcr7`, `.mcr7tone` et `.mcr7kit` se chargent aussi en les glissant sur la machine.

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
