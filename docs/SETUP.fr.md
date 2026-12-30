# Installation de l’environnement de développement

[English](SETUP.md) | [Français](SETUP.fr.md)

Ce guide explique comment installer tout ce qu’il faut pour **prévisualiser, développer et compiler pour QNX SH-4** les applications BMW CIC CFW sur votre machine.

---

## 1. Prérequis

| Outil | Rôle | Où le récupérer |
| --- | --- | --- |
| **Python 3.10+** | Lance `setup_sdk.py`, `preview.py` et `build_app_sh4.py` | [python.org](https://www.python.org/downloads/) |
| **w64devkit** (Windows) ou `gcc` (MinGW) | Prévisualisation desktop LVGL 8.3.11 instantanée (`< 1 s`) | [skeeto/w64devkit](https://github.com/skeeto/w64devkit/releases) |
| **Compilateur croisé SH-4** (`sh4-elf-gcc` ou `sh4-linux-gnu-gcc`) | Génère les vrais binaires `app.so` pour QNX SH-4 | `apt install gcc-sh4-linux-gnu` (Linux/WSL), Docker ou build MinGW SH-4 |
| **IDEmu** *(optionnel)* | Émulateur BMW CIC QNX SH-4 complet avant test sur véhicule | Release IDEmu (nécessite votre propre dump CIC ou PSdZData) |

---

## 2. Cloner le dépôt & récupérer le SDK officiel

Ce dépôt **ne redistribue pas** les headers CFW (licence PolyForm Noncommercial 1.0.0) ni les sources de LVGL. Lancez `setup_sdk.py` une seule fois pour remplir le dossier `.sdk/` (ignoré par Git) :

```bash
git clone https://github.com/f65q4fffs/cic-bmw-apps.git
cd cic-bmw-apps

# Téléchargement automatique depuis les dépôts GitHub officiels
python tools/setup_sdk.py
```

### Import hors ligne (si vous avez déjà les fichiers)
```bash
python tools/setup_sdk.py \
  --cfw-dir /chemin/vers/cfw-sdk-decompresse \
  --lvgl-tar /chemin/vers/lvgl-74d0a81.tar.gz
```

> **À propos de `symbols.txt`** : l’audit strict de l’ABI SH-4 a besoin de `symbols.txt` contenu dans l’archive zip de **release du SDK CFW** (`lib/app/symbols.txt`). En cas de repli sur l’archive Git, téléchargez le zip depuis [CFW Releases](https://github.com/josemalm32/cic-plugin-framework/releases) et relancez avec `--cfw-dir`.

---

## 3. Prévisualisation instantanée sur PC (sans émulateur !)

Sous Windows, ajoutez `w64devkit\bin` au `PATH` (ou définissez `W64DEVKIT_DIR`) :

```powershell
$env:W64DEVKIT_DIR = "C:\outils\w64devkit"

# Une seule fois : compiler LVGL 8.3.11 -> tools/host_preview/build/liblvgl.a (~10 s)
python tools/host_preview/preview.py --build-lvgl

# Ouvrir une fenêtre interactive (< 1 s de recompilation à chaque modif !)
python tools/host_preview/preview.py --app cic-sport-gauges --live
```

### Capture PNG automatisée (headless)
```bash
python tools/host_preview/preview.py \
  --app cic-fault-memory \
  --dump verif.png \
  --steps "tick:1800,key:push,tick:400"
```

### Commandes clavier (simulation molette iDrive)
| Touche clavier | Action sur le contrôleur iDrive |
| --- | --- |
| `Haut` / `Bas` ou molette souris | Rotation molette ZBE (`CCW` / `CW`) |
| `Entrée` / `Espace` | Appui molette (`PUSH`) |
| `Gauche` / `Droite` | Inclinaison gauche / droite (`Droite` ouvre `Options`) |
| `Échap` / `Retour arrière` | Bouton `BACK` |

---

## 4. Compilation croisée QNX SH-4 (`app.so`)

Avec `sh4-elf-gcc` ou `sh4-linux-gnu-gcc` dans le `PATH` (ou `SH4_TOOLCHAIN_DIR` / `--toolchain-dir`) :

```bash
# Compiler et auditer les 6 apps
python tools/build_app_sh4.py --all

# Compiler une seule app
python tools/build_app_sh4.py cic-sport-gauges
```

Résultat attendu :
```text
[OK] cic-fault-memory     ->  23244 B | undef=51 | exp=['cfw_app_query'] | sysv=True
[OK] cic-logs             ->  22516 B | undef=50 | exp=['cfw_app_query'] | sysv=True
[OK] cic-mini-view        ->  22244 B | undef=52 | exp=['cfw_app_query'] | sysv=True
[OK] cic-perf-timer       ->  23932 B | undef=66 | exp=['cfw_app_query'] | sysv=True
[OK] cic-sport-gauges     ->  28364 B | undef=68 | exp=['cfw_app_query'] | sysv=True
[OK] cic-sysinfo          ->  21476 B | undef=60 | exp=['cfw_app_query'] | sysv=True
ALL 6 APPS BUILT & ELF-AUDITED OK.
```

Les fichiers compilés sont écrits dans `apps/<app>/build/sh4/app.so` (ignoré par Git).

---

## 5. Tester dans IDEmu (émulation QNX SH-4)

Avant de toucher à une vraie voiture, testez vos `app.so` dans **IDEmu** :
1. Récupérez une sauvegarde légale de votre propre CIC (`fs0.img`, voir [DUMP_CIC.fr.md](DUMP_CIC.fr.md)) ou un PSdZData (`swfl_000003a6` + `swfl_00000417`).
2. Injectez CFW (`v0.12.4`+) et copiez chaque dossier d’app (`app.so` + `plugin.ini`) dans le dossier plugins CFW d’`efs.ifs`.
3. Lancez un démarrage à froid IDEmu (`~100 s`), ouvrez `CD/Multimédia`, puis vérifiez `/mnt/HBpersistence/hbdebug/cicfw/logs/framework.log` et `plugin.log` (0 erreur).

---

## 6. Règles strictes SH-4 & CFW (à lire avant de coder !)

1. **Aucune division `/` ni modulo `%` sur entier variable** — sans `libgcc.a`, GCC génère `__sdivsi3_i4i` et l’édition de liens échoue. Passez par une division `double` ou un `if` de bouclage.
2. **Exporter uniquement `cfw_app_query`** — fonctions utilitaires en `static`, aucune dépendance `DT_NEEDED`.
3. **`[plugin]` obligatoire en ligne 1 de `plugin.ini`** — sinon le CIC affiche `"Not installed. See Settings > CFW"`.
4. **Pas de `&` dans les titres de menu** — le XML HMI BMW supprime le caractère `&` (`Fuel - Trips` au lieu de `Fuel & Trips`).
5. **Pas de tiret cadratin `—` (`U+2014`)** — absent de la police Montserrat LVGL ; utilisez `-`.
6. **Ordre de création = ordre Z** — `lv_obj_move_foreground` n’est pas exporté dans `symbols.txt` ; appelez `cic_shell_finalize_zorder(&g_sh, ...)` après création de vos widgets.
7. **Thème par défaut** — assortir au menu parent (`CIC_DEFAULT_THEME = 1` pour `CD/Multimédia`).

---

## 7. Créer une nouvelle app

1. Dupliquez `apps/cic-sysinfo/` vers `apps/cic-mon-app/`.
2. Mettez à jour `plugin.ini` (`id`, `name`, `version`, `section`).
3. Réutilisez `#include "cic_oem_ui.h"` pour profiter immédiatement de l’UI BMW CIC OEM, des 8 thèmes, du mode Nuit Ambre, du médaillon, des arcs et du connecteur `#E84210`.
4. Prévisualisez avec `preview.py --app cic-mon-app --live`, compilez avec `build_app_sh4.py cic-mon-app`, puis ouvrez une Pull Request !
