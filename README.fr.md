# Applications BMW CIC OEM (`cic-bmw-apps`)

[English](README.md) | [Français](README.fr.md)

**Collection de 6 applications BMW CIC au style OEM authentique**, conçues pour **CFW (`cic-plugin-framework` API V1 / LVGL 8.3.11)**, avec un **shell graphique multi-thèmes partagé (`cic_oem_ui.h`)**, un **prévisualiseur PC instantané (`< 1 s`)** et un **compilateur croisé QNX SH-4 autonome avec audit ELF**.

> [!WARNING]
> **Applications NON encore testées sur un BMW CIC physique.**  
> Les 6 apps ont été vérifiées visuellement dans le **simulateur desktop LVGL 8.3.11** (`tools/host_preview/preview.py`), compilées et auditées ELF pour **QNX SH-4**, puis testées en **émulation QNX SH-4 via IDEmu** (`Sport Gauges` et `Fault Memory` en live, zéro erreur dans `framework.log` / `plugin.log`). **Aucun test sur voiture/banc physique n’a encore été réalisé** — si vous testez sur un vrai CIC, votre retour est précieux !

> [!TIP]
> **Projet communautaire — les contributions sont vivement appréciées !**  
> Le but de `cic-bmw-apps` est d’**évoluer grâce à la communauté BMW CIC**. Développeurs comme passionnés, **vos propositions sont les bienvenues** :
> - Tester les apps sur un **BMW CIC physique** (Séries E / F) et ouvrir un [rapport de test véhicule réel](.github/ISSUE_TEMPLATE/real-vehicle-test.md)
> - Améliorer la lecture réelle des données **ECU / CAN / KWP / UDS** selon les moteurs
> - Proposer des **correctifs, améliorations UI, nouveaux thèmes, traductions ou nouvelles apps**
>
> Consultez [CONTRIBUTING.md](CONTRIBUTING.md) pour participer.

---

## Comment ça fonctionne ?

Chaque app compile en une seule **bibliothèque partagée QNX SH-4 isolée (`app.so`)** exécutée par **CFW (`cicfw-app`)** dans son propre processus : `HmiMain` n’exécute jamais le code des apps et reste protégé en cas de bug.

```text
  apps/common/cic_oem_ui.h          (Shell OEM partagé : 8 thèmes, Jour/Nuit Ambre,
           │                         arcs métalliques, anneaux concentriques, médaillon 88px,
           │                         barre de défilement courbée, connecteur #E84210)
           ▼
  apps/cic-<nom>/app.c + plugin.ini
     ├──► tools/host_preview/preview.py  ──► Aperçu Windows LVGL 8.3.11 instantané (< 1 s)
     └──► tools/build_app_sh4.py         ──► app.so QNX SH-4 + audit ABI ELF strict
                                                └──► IDEmu / BMW CIC physique (CFW v0.12.4+)
```

- **Thème par défaut assorti au menu parent** : les 6 apps étant montées dans **`CD/Multimédia`**, leur thème par défaut est **`Multimedia` (Champagne / Or-Bronze `#CEBA8F`)** — les **8 thèmes OEM + Nuit Ambre** restent sélectionnables dans le panneau `Options`.
- **Zéro fichier propriétaire BMW ni header CFW inclus** : le script `python tools/setup_sdk.py` télécharge proprement les dépendances officielles (CFW et LVGL 8.3.11) dans `.sdk/` (ignoré par Git).

---

## Galerie des applications (`R01`–`R06`)

### `R01` — Sport Gauges (`cic-sport-gauges`)
Double compteur analogique Puissance (`ch`/`kW`) & Couple (`Nm`), vue Turbo Boost & Température d’huile, mémorisation des pics, barres Split-Screen (`Eau`, `Huile`, `Turbo`, `Régime`, `Batterie`) et bascule `Simulation / ECU réel`.

| Puissance & Couple (Vue 0) | Turbo Boost & Temp. Huile (Vue 1) |
| :---: | :---: |
| ![Sport Gauges Vue 0](docs/screenshots/apps/r01_sport_gauges_v0.png) | ![Sport Gauges Vue 1](docs/screenshots/apps/r01_sport_gauges_v1.png) |

### `R02` — System Info (`cic-sysinfo`)
Vue OEM épurée : modèle de headunit, version CFW, résolution active, état du codage `REMOTE_HMI`, capacités HMI, état du bus et stockage.

![System Info](docs/screenshots/apps/r02_sysinfo.png)

### `R03` — Fault Memory (`cic-fault-memory`)
Synthèse multi-calculateurs (`0x12`, `0x18`, `0x29`, `0x60`, `0x63`, `0x00`) avec accès au détail des codes défauts DTC (`ACTIF` / `MEM.`) et palette sobre.

| Synthèse ECU (Vue 0) | Codes défauts Moteur `0x12` (Vue 1) |
| :---: | :---: |
| ![Fault Memory Vue 0](docs/screenshots/apps/r03_fault_memory_v0.png) | ![Fault Memory Vue 1](docs/screenshots/apps/r03_fault_memory_v1.png) |

### `R04` — Perf Timer (`cic-perf-timer`)
Grille télémétrie ouverte style BMW M (`0–50`, `0–100`, `0–150`, `80–120`, `1/4 mile`, `100–0 freinage`), barre de vitesse, records en Split-Screen et courbe / historique des runs.

| Grille Télémétrie (Vue 0) | Courbe & Historique (Vue 1) |
| :---: | :---: |
| ![Perf Timer Vue 0](docs/screenshots/apps/r04_perf_timer_v0.png) | ![Perf Timer Vue 1](docs/screenshots/apps/r04_perf_timer_v1.png) |

### `R05` — Fuel - Trips (`cic-logs`)
Carnet de pleins et journal des trajets avec consommation moyenne (`L/100 km`), calcul de coût, fenêtre d’ajout d’un plein et export CSV sur clé USB.

| Carnet Pleins (Vue 0) | Journal Trajets (Vue 1) |
| :---: | :---: |
| ![Fuel Trips Vue 0](docs/screenshots/apps/r05_fuel_trips_v0.png) | ![Fuel Trips Vue 1](docs/screenshots/apps/r05_fuel_trips_v1.png) |

### `R06` — Mini View (`cic-mini-view`)
Bandeau compact persistant (`CICFW_NOTICE_FIXED`, style Check Control BMW) visible au-dessus des menus CIC natifs, 2 emplacements configurables et grille 2×2 crosshair.

| Configuration du bandeau (Vue 0) | Grille live 2×2 (Vue 1) |
| :---: | :---: |
| ![Mini View Vue 0](docs/screenshots/apps/r06_mini_view_v0.png) | ![Mini View Vue 1](docs/screenshots/apps/r06_mini_view_v1.png) |

---

## Vérification live QNX SH-4 (émulation IDEmu)

Captures réelles issues directement de **QNX SH-4 dans IDEmu** avec nos binaires `app.so` compilés et intégrés dans `CD/Multimédia` :

| Menu natif `CD/Multimédia` | `Sport Gauges` live SH-4 | `Fault Memory` live SH-4 |
| :---: | :---: | :---: |
| ![IDEmu Menu CD](docs/screenshots/idemu/idemu_cd_menu.png) | ![IDEmu Sport Gauges](docs/screenshots/idemu/idemu_sport_gauges_live.png) | ![IDEmu Fault Memory](docs/screenshots/idemu/idemu_fault_memory_live.png) |

- `cic-sport-gauges` (`28 364 B`) : `overlay path: direct (cpu=2 ms gf=8 ms readback=ok)`, RAM `12 876 KB` (`128 MB libres`), CPU `21,4%–29,2%`.
- `cic-fault-memory` (`23 244 B`) : `overlay path: direct (cpu=5 ms gf=6 ms readback=ok)`, RAM `12 872 KB` (`116 MB libres`), CPU au repos `0,2%–0,4%`.
- **Zéro erreur, zéro crash, zéro watchdog** dans `framework.log`.

---

## Galerie des thèmes OEM (8 thèmes + Nuit Ambre + Options)

Toutes les apps basées sur `apps/common/cic_oem_ui.h` disposent des **8 thèmes BMW CIC authentiques** et du mode **Nuit Ambre** via le panneau `Options` (inclinaison iDrive **Droite**) :

| `01` Multimedia — Champagne *(Par défaut)* | `00` Info véhicule — Titane Bleu-Gris |
| :---: | :---: |
| ![Thème Multimedia Champagne](docs/screenshots/themes/theme_01_multimedia_champagne.png) | ![Thème Info véhicule Titane](docs/screenshots/themes/theme_00_vehicle_info_titanium.png) |
| `02` Réglages — Argent Brossé | `03` Radio — Cuivre Chaud |
| ![Thème Réglages Argent](docs/screenshots/themes/theme_02_reglages_silver.png) | ![Thème Radio Cuivre](docs/screenshots/themes/theme_03_radio_copper.png) |
| `04` Navigation — Émeraude Sauge | `05` Téléphone — Bleu Saphir |
| ![Thème Navigation Émeraude](docs/screenshots/themes/theme_04_navigation_emerald.png) | ![Thème Téléphone Saphir](docs/screenshots/themes/theme_05_telephone_sapphire.png) |
| `06` Sport Rouge — Carbone Pourpre | `07` Sport Bleu — BMW M Estoril |
| ![Thème Sport Rouge](docs/screenshots/themes/theme_06_sport_red.png) | ![Thème Sport Bleu M](docs/screenshots/themes/theme_07_sport_blue_m.png) |
| `08` Mode Nuit Ambre | Panneau latéral `Options` |
| ![Thème Nuit Ambre](docs/screenshots/themes/theme_08_night_amber.png) | ![Panneau Options](docs/screenshots/themes/options_drawer.png) |

---

## Démarrage rapide

```bash
# 1. Cloner le dépôt
git clone https://github.com/f65q4fffs/cic-bmw-apps.git
cd cic-bmw-apps

# 2. Télécharger les headers CFW + LVGL 8.3.11 dans .sdk/ (ignoré par Git)
python tools/setup_sdk.py

# 3. Compiler LVGL une fois pour la preview instantanée (nécessite w64devkit / MinGW gcc)
python tools/host_preview/preview.py --build-lvgl

# 4. Lancer n'importe quelle app en < 1 seconde (sans QEMU / IDEmu !)
python tools/host_preview/preview.py --app cic-sport-gauges --live

# 5. Compiler et auditer les 6 apps pour QNX SH-4
python tools/build_app_sh4.py --all
```

### Guides détaillés
- **[Guide d’installation (`docs/SETUP.fr.md`)](docs/SETUP.fr.md)** — prérequis, SDK, commandes de preview, règles SH-4 et création de nouvelles apps
- **[Guide Dump CIC & déploiement (`docs/DUMP_CIC.fr.md`)](docs/DUMP_CIC.fr.md)** — sauvegarde `fs0.img` en lecture seule (D-Link DUB-E100), option PSdZData pour IDEmu et déploiement CFW
- **[Contribuer (`CONTRIBUTING.md`)](CONTRIBUTING.md)** — comment aider, checklist PR et règles ABI SH-4

---

## Architecture du dépôt

```text
cic-bmw-apps/
├── apps/
│   ├── common/cic_oem_ui.h         # Shell UI BMW CIC OEM multi-thèmes partagé
│   ├── cic-sport-gauges/           # R01 — Affichages Sport & Turbo/Thermique
│   ├── cic-sysinfo/                # R02 — Infos Système CIC
│   ├── cic-fault-memory/           # R03 — Mémoire Défauts multi-ECU (DTC)
│   ├── cic-perf-timer/             # R04 — Chrono Perf & Courbe de vitesse
│   ├── cic-logs/                   # R05 — Carnet Pleins & Trajets
│   └── cic-mini-view/              # R06 — Bandeau persistant & Grille 2×2
├── tools/
│   ├── setup_sdk.py                # Récupère les headers CFW & LVGL 8.3.11 -> .sdk/
│   ├── build_app_sh4.py            # Compilateur croisé SH-4 & audit ABI ELF autonome
│   └── host_preview/               # Simulateur Windows LVGL 8.3.11 instantané
│       ├── preview.py
│       └── host_sim.c
├── docs/
│   ├── SETUP.md / SETUP.fr.md
│   ├── DUMP_CIC.md / DUMP_CIC.fr.md
│   └── screenshots/                # Captures apps, thèmes & IDEmu SH-4 live
├── CONTRIBUTING.md
└── LICENSE                         # Licence MIT (code de ce dépôt)
```

---

## Crédits & Licences

- **Code de ce dépôt** (`apps/`, `tools/`, `docs/`) : licence **[MIT](LICENSE)**.
- **Dépendances amont (NON incluses dans ce dépôt)** :
  - **[CFW (`josemalm32/cic-plugin-framework`)](https://github.com/josemalm32/cic-plugin-framework)** : **PolyForm Noncommercial 1.0.0** — requis via `setup_sdk.py` et à l’exécution sur le CIC.
  - **[LVGL 8.3.11](https://github.com/lvgl/lvgl)** : **Licence MIT**.
- **Inspiré par** la communauté BMW CIC (notamment [CIC-Hub-Ultimate](https://tbogdane.github.io/CIC-Hub-Ultimate/#apps) et IDEmu).
- *Avertissement* : ce projet n’est pas affilié à BMW AG. Toutes les marques appartiennent à leurs propriétaires respectifs.
