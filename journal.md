# WaForSpeed Mobile — journal

Journal du projet (tickets WFS-XX de `TACHES.md`) : une entrée par étape (début, construction, PR, verdict QA, fin…) avec
fait / fichiers / vérification / limites. **Nouvelles entrées à la fin du fichier.** Toujours partir de la dernière version de
`main` (`git pull`), ajouter seulement ses entrées, puis envoyer tout de suite ; ne jamais écraser le fichier.
**Chaque entrée commence par la date et l’heure UTC complètes, jusqu’à la seconde** : `### AAAA-MM-JJ hh:mm:ss — titre (auteur)`, heure obtenue avec `date -u "+%Y-%m-%d %H:%M:%S"` au moment d’écrire, jamais devinée ni recopiée (une date seule, sans heure, est refusée).
Exemple : `### 2026-11-03 19:43:10 — WFS-58 construit, essai simulateur lancé (Claude, session trafic)`.
> **Archive (règle de l'utilisateur, 2026-11-06)** : ce fichier ne garde que les **2 derniers jours**. Les entrées plus anciennes sont dans `journal/archive/AAAA-MM-JJ.md` (un fichier par jour) ; ne les relire qu'en cas de besoin précis. Le PO déplace chaque jour les entrées de plus de 2 jours.






### 2026-12-12 23:35:08 — WFS-616 créé : évolution globale du jeu sur la branche `evol` (po-scrum-master)
- Demande de l'utilisateur (2026-12-12, transmise par l'agent smartbrain 01UY1Vv4Kx) : branche à part `evol` avec les skills de sa capture, une seule tâche pour toute amélioration du jeu.
- Fait : épic **E26** « Évol » ; **WFS-616** (P1, ⏳ Prêt, nouvelle session `@dev`), branche `evol` (ordre de l'utilisateur, au lieu de `feature/waforspeed-616`) ; règles `regles-de-gestion/WFS-616.md` : 10 parties dans l'ordre (sauvegarde, caméra et sensations, commandes, IA, son, HUD en course, physique après WFS-600, performance sans refaire WFS-611 à 615, shaders avec avis `@3d`, rythme des circuits sans changer le décor cuit), une PR par partie, fusion par le lead dev seulement, statut final 🟡.
- L'ordre « une seule tâche » passe avant la règle « un ticket = au plus une journée ». Aucune attribution : le ticket ira à la prochaine session `@dev` qui le demande. Réponse dans `tache utilisateur.md`.

### 2026-12-12 23:38:40 — WFS-616 corrigé : la branche `evol` reste à part (po-scrum-master)
- Correction de l'utilisateur (2026-12-12, transmise par l'agent smartbrain) : « Non non on va utiliser dans la branche evol les skills de la photo. »
- Fait : `regles-de-gestion/WFS-616.md` (RG-01, RG-04 à RG-06), ligne de `TACHES.md`, bandeau et épic E26 : travail et skills **seulement sur `evol`** ; synchronisation `main` → `evol` uniquement ; **aucune PR ni fusion vers `main`** sans ordre de l'utilisateur.
- Relecture choisie (la plus simple, sans risque de fusion par le lead dev automatique) : **sans PR** ; le lead dev relit `git diff <début>..<fin>` sur `evol` et les captures `qa/pr/WFS-616/<partie>/`, verdict dans `revue.md` sur `evol` et une ligne au journal.
- APK : exception à la règle « pas de CI de branche » à cause de cet ordre : `workflow_dispatch` de `build.yml` sur `evol`, une fois par partie validée, un run à la fois. Avant le 1er lancement, cas `evol) tag="apercu-evol"` ajouté sur `evol` dans `tools/qa/publier_apercu.sh` (sinon l'APK de `evol` écraserait la Release `apercu` de `main`). Statut final : 🟡 sur l'APK de la Release `apercu-evol`.
- Réponse sous la demande dans `tache utilisateur.md`.


### 2026-12-13 17:25:39 — Archives automatiques (robot archives)
- Journal : 1 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-12-11).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.
