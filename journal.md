# WaForSpeed Mobile — journal

Journal du projet (tickets WFS-XX de `TACHES.md`) : une entrée par étape (début, construction, PR, verdict QA, fin…) avec
fait / fichiers / vérification / limites. **Nouvelles entrées à la fin du fichier.** Toujours partir de la dernière version de
`main` (`git pull`), ajouter seulement ses entrées, puis envoyer tout de suite ; ne jamais écraser le fichier.
**Chaque entrée commence par la date et l’heure UTC complètes, jusqu’à la seconde** : `### AAAA-MM-JJ hh:mm:ss — titre (auteur)`, heure obtenue avec `date -u "+%Y-%m-%d %H:%M:%S"` au moment d’écrire, jamais devinée ni recopiée (une date seule, sans heure, est refusée).
Exemple : `### 2026-11-03 19:43:10 — WFS-58 construit, essai simulateur lancé (Claude, session trafic)`.
> **Archive (règle de l'utilisateur, 2026-11-06)** : ce fichier ne garde que les **2 derniers jours**. Les entrées plus anciennes sont dans `journal/archive/AAAA-MM-JJ.md` (un fichier par jour) ; ne les relire qu'en cas de besoin précis. Le PO déplace chaque jour les entrées de plus de 2 jours.

### 2026-11-28 11:37:34 — Archives automatiques (robot archives)
- Journal : 2 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-11-26).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-11-29 11:48:55 — Archives automatiques (robot archives)
- Journal : 7 entrée(s) de plus de 2 jours déplacée(s) vers `journal/archive/` (2026-11-27).
- TACHES.md : 0 ligne(s) de ticket terminé, annulé ou abandonné déplacée(s) vers `archive/taches-terminees.md`.

### 2026-11-29 16:53:03 — Messages de l'utilisateur sur l'APK d'essai, WFS-615 créé et attribué (po-scrum-master)
- Messages de l'utilisateur (2026-11-29, APK d'essai WFS-611 à 614) : « Toujours KO », « Toujours qualité zéro ». Notés dans `tache utilisateur.md` (demande ouverte).
- Constat du lead dev : en Basse, scène à 45 % de l'écran (S21 FE ≈ 1080 × 486) agrandie en bilinéaire dans `post.frag` : flou.
- **WFS-615** créé (P1, E4, `[TECHNIQUE]`) : agrandissement bicubique Catmull-Rom, sans halo (valeur bornée par les voisins), identique à 100 % ; règles dans `regles-de-gestion/WFS-615.md`.
- Attribué à Claude, lead dev (01UY1Vv1NH) (session_01UY1Vv1NH1rKiiKnxJVinu2), ordre de l'utilisateur (« tout faire dans cette session ») : 🔧 En cours, branche `feature/waforspeed-615` partie de `feature/waforspeed-614`, pas de PR ni de fusion avant la levée du blocage ; ensuite 🟡 À valider (utilisateur).

