# Dumper un BMW CIC & déployer les apps CFW

[English](DUMP_CIC.md) | [Français](DUMP_CIC.fr.md)

> [!CAUTION]
> **Avertissements Sécurité & Légalité**
> - **Ne partagez et ne publiez JAMAIS** votre `fs0.img`, `flash.img`, `efs.ifs`, `ifs.bin`, vos certificats FSC, clés MFi ou VIN : ce sont des firmwares BMW protégés et des données liées à votre véhicule.
> - **Effectuez ces manipulations uniquement sur votre propre unité**, avec un **mainteneur de charge stable (13,5–14,2 V)** (ne travaillez jamais uniquement sur la batterie).
> - **Sauvegarde en lecture seule d’abord !** Vérifiez toujours la taille exacte et la somme de contrôle avant toute modification.

---

## 1. Les 2 méthodes pour tester dans IDEmu

| Méthode | Idéal pour | Fichiers obtenus |
| --- | --- | --- |
| **Méthode A — Dump NOR brut (`fs0.img`) de votre CIC** | Correspondance exacte avec votre unité et vos menus | Image NOR brute de **128 Mo** (`134 217 728 octets`) : `IFS`, `IFS2`, `EFS_RO` |
| **Méthode B — BMW PSdZData (`swfl_*`)** | Développer dans IDEmu sans toucher à la voiture | `swfl_000003a6.bin.008_090_002` + `swfl_00000417.bin.008_090_002` |

---

## 2. Matériel nécessaire (Méthode A — CIC réel)

- **Adaptateur USB-Ethernet D-Link DUB-E100** (rev B1/C1/D1 — puce ASIX) branché sur le **port USB de la boîte à gants** (expose le réseau QNX du CIC sur `169.254.199.99`).
  - *Alternative* : faisceau de banc avec Ethernet / ICOM / ENET selon l’installation.
- **PC Windows/Linux** + câble Ethernet configuré en IP fixe `169.254.199.100` (masque `255.255.0.0`).
- **Câble K+DCAN** *(optionnel)* : utile pour le codage (`REMOTE_HMI`), lire l’I-Level ou utiliser E-Sys/ISTA/Tool32.
- **Alimentation stabilisée 13,8 V** (banc ou véhicule).

---

## 3. Méthode A — Sauvegarder son propre CIC (lecture seule)

### Étape 1 : Connexion USB-Ethernet
1. Branchez le **D-Link DUB-E100** dans le port USB de la boîte à gants puis sur votre PC.
2. Configurez la carte Ethernet du PC :
   - Adresse IP : `169.254.199.100`
   - Masque de sous-réseau : `255.255.0.0`
3. Patientez ~30 secondes après le démarrage du CIC et vérifiez la connexion :
   ```bash
   ping 169.254.199.99
   ```

### Étape 2 : Accéder au FTP / shell QNX
Selon la version du firmware CIC et si le shell/SSH/FTP est déjà activé (patcher communautaire / accès debug) :
- **FTP** (`ftp://169.254.199.99`, utilisateur `root`, mot de passe d’origine courant `Hm83stN` selon firmware/région) : sauvegardez vos fichiers persistants (`HBpersistence`, `mnt/efs`, certificats FSC si besoin).
- **SSH / Telnet** vers le shell QNX (invite `# `) : permet d’effectuer un dump brut **strictement en lecture seule**.

> **Important** : lisez **uniquement** depuis `/dev/fs0` (`if=/dev/fs0`). **N’écrivez jamais** directement sur `/dev/fs0` !

### Étape 3 : Dump NOR brut (`fs0.img`, 128 Mo)
1. Vérifiez le périphérique flash et l’espace libre sur une clé USB FAT32 (`/fs/usb0`) :
   ```sh
   ls -l /dev/fs0*
   df -h
   ```
2. Copiez la NOR en lecture seule vers la clé USB :
   ```sh
   dd if=/dev/fs0 of=/fs/usb0/fs0.img bs=65536
   sync
   ```
   *(Vérifiez bien la structure de votre firmware avant d’exécuter toute commande `dd`.)*
3. Contrôlez l’intégrité sur votre PC :
   - Taille exacte attendue : **`134 217 728` octets** (128 Mio pile).
   - Calculez et conservez un hash SHA-256 local + une deuxième copie hors ligne.

---

## 4. Méthode B — Utiliser un PSdZData pour IDEmu (sans voiture)

Si vous souhaitez simplement développer et tester dans **IDEmu** sur PC sans dumper votre voiture :
1. Récupérez légalement un **PSdZData Full** contenant les fichiers `swfl` du BMW CIC.
2. Localisez les deux fichiers demandés par IDEmu :
   - **Système CIC (applications & HMI)** : `swfl_000003a6.bin.008_090_002`
   - **Données CIC (cartes, voix & ressources)** : `swfl_00000417.bin.008_090_002`
3. Indiquez ces deux fichiers (ou le dossier parent PSdZData) dans l’assistant de configuration d’IDEmu.

---

## 5. Déployer CFW & les apps sur un CIC physique *(Avancé — non encore testé !)*

> [!WARNING]
> **Ces 6 applications (`R01`–`R06`) n’ont PAS encore été testées sur un CIC physique.**  
> Testez-les une par une (idéalement sur banc d’abord) et conservez une sauvegarde complète de vos fichiers d’origine pour pouvoir revenir en arrière immédiatement.

1. Suivez le guide officiel **CFW (`josemalm32/cic-plugin-framework`)** pour installer CFW `v0.12.4`+ sur votre CIC (nécessite le codage `REMOTE_HMI` actif).
2. Compilez les applications :
   ```bash
   python tools/build_app_sh4.py --all
   ```
3. Copiez **un dossier d’app à la fois** dans le répertoire des apps CFW du CIC (par exemple `cic-sport-gauges/app.so` + `cic-sport-gauges/plugin.ini`).
4. Redémarrez proprement le CIC, allez dans `CD/Multimédia` et ouvrez l’app.
5. En cas de souci, consultez les journaux via SSH/FTP :
   - `/mnt/HBpersistence/hbdebug/cicfw/logs/framework.log`
   - `/mnt/HBpersistence/hbdebug/cicfw/logs/<app-id>/plugin.log`
6. **Partagez votre retour !** Ouvrez une issue [Test sur véhicule réel](../.github/ISSUE_TEMPLATE/real-vehicle-test.md) — chaque retour aide toute la communauté à fiabiliser le projet.
