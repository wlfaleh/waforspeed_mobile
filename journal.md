# WaForSpeed Mobile — journal

Journal du projet (tickets WFS-XX de `TACHES.md`) : une entrée par étape (début, construction, PR, verdict QA, fin…) avec
fait / fichiers / vérification / limites. **Nouvelles entrées à la fin du fichier.** Toujours partir de la dernière version de
`main` (`git pull`), ajouter seulement ses entrées, puis envoyer tout de suite ; ne jamais écraser le fichier.
**Chaque entrée commence par la date et l’heure UTC complètes, jusqu’à la seconde** : `### AAAA-MM-JJ hh:mm:ss — titre (auteur)`, heure obtenue avec `date -u "+%Y-%m-%d %H:%M:%S"` au moment d’écrire, jamais devinée ni recopiée (une date seule, sans heure, est refusée).
Exemple : `### 2026-11-03 19:43:10 — WFS-58 construit, essai simulateur lancé (Claude, session trafic)`.
> **Archive (règle de l'utilisateur, 2026-11-06)** : ce fichier ne garde que les **2 derniers jours**. Les entrées plus anciennes sont dans `journal/archive/AAAA-MM-JJ.md` (un fichier par jour) ; ne les relire qu'en cas de besoin précis. Le PO déplace chaque jour les entrées de plus de 2 jours.

### 2026-11-29 11:48:55 — Archives automatiques (robot archives)
- Journal : 7 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-11-27).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-11-29 16:53:03 — Messages de l'utilisateur sur l'APK d'essai, WFS-615 créé et attribué (po-scrum-master)
- Messages de l'utilisateur (2026-11-29, APK d'essai WFS-611 à 614) : « Toujours KO », « Toujours qualité zéro ». Notés dans `tache utilisateur.md` (demande ouverte).
- Constat du lead dev : en Basse, scène à 45 % de l'écran (S21 FE ≈ 1080 × 486) agrandie en bilinéaire dans `post.frag` : flou.
- **WFS-615** créé (P1, E4, `[TECHNIQUE]`) : agrandissement bicubique Catmull-Rom, sans halo (valeur bornée par les voisins), identique à 100 % ; règles dans `regles-de-gestion/WFS-615.md`.
- Attribué à Claude, lead dev (01UY1Vv1NH) (session_01UY1Vv1NH1rKiiKnxJVinu2), ordre de l'utilisateur (« tout faire dans cette session ») : 🔧 En cours, branche `feature/waforspeed-615` partie de `feature/waforspeed-614`, pas de PR ni de fusion avant la levée du blocage ; ensuite 🟡 À valider (utilisateur).


### 2026-11-29 17:12:15 — WFS-615 : APK d'essai (agrandissement net), CI lancée sur la branche (Claude, lead dev (01UY1Vv1NH))
- `feature/waforspeed-615` (27698134, contient 611 à 614) : passe finale, scène agrandie en Catmull-Rom borné quand elle est plus petite que l'écran ; test test_agrandissement_net OK ; zooms avant / après à 45 % dans `qa/pr/WFS-615/` : lignes et bords un peu plus nets, aucun anneau ; gain modeste (45 % reste flou).
- Correction de ma réponse à l'utilisateur : WFS-424 (route précuite) est déjà fait en Basse (annulé le 11/11, sans objet) : ce n'est pas le levier ; le coût restant est à chercher entre décor et voitures (banc de WFS-614).
- Lancement à la main de `build.yml` (US technique) : run #1169 (46286770321) ; APK publié dans la Release `apercu-waforspeed-615` à 17:05 UTC. Aucune PR, aucune fusion (blocage de l'utilisateur).

### 2026-11-30 13:22:46 — Archives automatiques (robot archives)
- Journal : 1 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-11-28).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-12-01 18:11:38 — Statuts automatiques, bancs du matin #106 (robot statuts)
- Run rouge (schedule, commit 2bf5dc4), aucun statut changé. Job(s) en échec : heure.
- Tickets 🟣 contenus dans ce run : aucun.
