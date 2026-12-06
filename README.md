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
| MOD | C1-C4 = modulation | MOTION (v0.2) |
| FX | C1-C4 = envois d'effets | COPY |
| MULTI FX | (v0.2) | FX EDIT (Reverb, Delay) |
| TRACK 1-4 | choisir la piste | TRACK SETTING (type TONE/DRUM, mixage) |
| < > | changer de mesure | CLIP EDIT |
| PROJECT | menu projet | CLEAR (puis un pad) |
| TEMPO | tempo | WRITE |
| REC | armer l'enregistrement | réglages d'enregistrement |
| CLIP | mode CLIP | CLIP EDIT |
| NOTE | mode NOTE | NOTE MODE SETTING |
| EXIT | retour | TAP TEMPO |

---

## Ce que contient la v0.1

- 4 pistes, 16 clips par piste, jusqu'à 128 pas par clip (Scale, Mode, Shuffle, Transpose).
- Piste **TONE** : synthé analogique virtuel (9 formes d'onde, SuperSAW, bruit), filtre LPF/BPF/HPF/PKG en -12 ou -24 dB, enveloppes, LFO, portamento, mono/poly.
- Piste **DRUM** : 16 instruments à samples, accord, decay, filtre, mute groups.
- Séquenceur avec probabilité (MTE), sous-pas (SUB), décalage (STA), enregistrement en direct quantifié.
- Reverb et Delay globaux en envoi.
- Suivi du tempo et du transport d'Ableton.

La suite est prévue dans [CHANGELOG.md](CHANGELOG.md) : v0.2 (moteur complet à 4 partials, premiers effets), v0.3 (Looper, Scatter, accords, arpégiateur), v0.4 (tous les effets), v1.0, puis une version 8 pistes.

---

## Compiler soi-même (pour les curieux)

Il faut CMake 3.22+ et Visual Studio 2022 (ou GCC/Clang sous Linux). JUCE est téléchargé automatiquement.

```
cmake -S . -B build
cmake --build build --config Release --target MCR7_VST3 MCR7_Standalone
```

Une nouvelle version publiée = changer le numéro dans `CMakeLists.txt` et pousser sur `main` : GitHub compile et met le zip dans **Releases**.

## Licence

Code sous licence **AGPL-3.0** (le framework JUCE utilisé est distribué sous cette licence pour les projets libres).
MCR7 n'est ni affilié à Roland ni approuvé par Roland. Les noms de fabricants servent uniquement à décrire l'inspiration.
