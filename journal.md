# WaForSpeed Mobile — journal

Journal du projet (tickets WFS-XX de `TACHES.md`) : une entrée par étape (début, construction, PR, verdict QA, fin…) avec
fait / fichiers / vérification / limites. **Nouvelles entrées à la fin du fichier.** Toujours partir de la dernière version de
`main` (`git pull`), ajouter seulement ses entrées, puis envoyer tout de suite ; ne jamais écraser le fichier.
**Chaque entrée commence par la date et l’heure UTC complètes, jusqu’à la seconde** : `### AAAA-MM-JJ hh:mm:ss — titre (auteur)`, heure obtenue avec `date -u "+%Y-%m-%d %H:%M:%S"` au moment d’écrire, jamais devinée ni recopiée (une date seule, sans heure, est refusée).
Exemple : `### 2026-11-03 19:43:10 — WFS-58 construit, essai simulateur lancé (Claude, session trafic)`.
> **Archive (règle de l'utilisateur, 2026-11-06)** : ce fichier ne garde que les **2 derniers jours**. Les entrées plus anciennes sont dans `journal/archive/AAAA-MM-JJ.md` (un fichier par jour) ; ne les relire qu'en cas de besoin précis. Le PO déplace chaque jour les entrées de plus de 2 jours.






### 2026-12-19 09:03:18 — Archives automatiques (robot archives)
- Journal : 1 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-12-17).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-12-20 09:15:03 — Archives automatiques (robot archives)
- Journal : 1 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-12-18).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-12-21 08:06:09 — Arrêt de toute la CI automatique, sur ordre de l'utilisateur (agent expert ci cd)
- Ordre de l'utilisateur : « stop tous les bancs du matin et toutes les CI automatiques, je ne veux plus de ça ».
- Run en cours des bancs du matin 50755675550 annulé (forcé).
- Workflows désactivés sur GitHub (API, réversible, fichiers inchangés) : `matin.yml`, `build.yml`, `archives.yml`, `statuts.yml`, `ios.yml`, `godot-prototype.yml`.
- Restent actifs, car seulement lancés à la main : `apercu-place.yml`, `paquets.yml`, `simulateur.yml`.
- Conséquences : plus d'APK automatique à la fusion, plus de captures du matin ni de « 🧪 Recette QA prête » (donc plus de recette QA de 07:00), plus de passage automatique 🟣 → ✅ ni d'archivage automatique. Réactivation : seulement sur ordre de l'utilisateur.
