# WaForSpeed Mobile — journal

Journal du projet (tickets WFS-XX de `TACHES.md`) : une entrée par étape (début, construction, PR, verdict QA, fin…) avec
fait / fichiers / vérification / limites. **Nouvelles entrées à la fin du fichier.** Toujours partir de la dernière version de
`main` (`git pull`), ajouter seulement ses entrées, puis envoyer tout de suite ; ne jamais écraser le fichier.
**Chaque entrée commence par la date et l’heure UTC complètes, jusqu’à la seconde** : `### AAAA-MM-JJ hh:mm:ss — titre (auteur)`, heure obtenue avec `date -u "+%Y-%m-%d %H:%M:%S"` au moment d’écrire, jamais devinée ni recopiée (une date seule, sans heure, est refusée).
Exemple : `### 2026-11-03 19:43:10 — WFS-58 construit, essai simulateur lancé (Claude, session trafic)`.
> **Archive (règle de l'utilisateur, 2026-11-06)** : ce fichier ne garde que les **2 derniers jours**. Les entrées plus anciennes sont dans `journal/archive/AAAA-MM-JJ.md` (un fichier par jour) ; ne les relire qu'en cas de besoin précis. Le PO déplace chaque jour les entrées de plus de 2 jours.






### 2026-12-11 19:21:04 — Archives automatiques (robot archives)
- Journal : 1 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-12-09).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-12-12 23:35:08 — WFS-616 créé : évolution globale du jeu sur la branche `evol` (po-scrum-master)
- Demande de l'utilisateur (2026-12-12, transmise par l'agent smartbrain 01UY1Vv4Kx) : branche à part `evol` avec les skills de sa capture, une seule tâche pour toute amélioration du jeu.
- Fait : épic **E26** « Évol » ; **WFS-616** (P1, ⏳ Prêt, nouvelle session `@dev`), branche `evol` (ordre de l'utilisateur, au lieu de `feature/waforspeed-616`) ; règles `regles-de-gestion/WFS-616.md` : 10 parties dans l'ordre (sauvegarde, caméra et sensations, commandes, IA, son, HUD en course, physique après WFS-600, performance sans refaire WFS-611 à 615, shaders avec avis `@3d`, rythme des circuits sans changer le décor cuit), une PR par partie, fusion par le lead dev seulement, statut final 🟡.
- L'ordre « une seule tâche » passe avant la règle « un ticket = au plus une journée ». Aucune attribution : le ticket ira à la prochaine session `@dev` qui le demande. Réponse dans `tache utilisateur.md`.

