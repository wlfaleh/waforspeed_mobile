# Skills « gamedev » ajoutés (branche `evol`, 2026-12-12)

Source : dépôt public `gamedev-skills/awesome-gamedev-agent-skills` (capture d'écran de l'utilisateur), dossier
`skills/disciplines/`, commit `38c4a02`, licence **Apache 2.0** (autorisée par `regles-reseau.md` § 4) :
texte et NOTICE dans `assets/licences/awesome-gamedev-agent-skills.txt`. Copiés **sans modification** (en anglais).

**Règle d'usage dans WaForSpeed** : ces skills sont « engine-neutral ». On en garde la **méthode** ; les exemples
Godot, Unity, Unreal ou Python ne s'appliquent pas (moteur maison C++20 / Vulkan, aucun moteur tiers). En cas de
conflit, les règles du dépôt passent avant : `CLAUDE.md`, `waforspeed-natif`, `expert-conduite`, `expert-realisme-3d`
(99 % de réalisme, aucune forme géométrique nue), `design-street-racing` (interface).

| Skill | À quoi il sert pour WaForSpeed | À charger avec |
|---|---|---|
| `game-feel` | sensations : secousse de caméra par « trauma », retours d'impact, vibrations, options « réduire les secousses » | `expert-conduite` |
| `camera-systems` | caméra de poursuite et cockpit : retard, tremblement, traversée des murs, indépendance à la fréquence d'image | `expert-conduite` |
| `physics-tuning` | pas de temps fixe et interpolation, voitures qui traversent les murs (CCD), amortissement | `expert-conduite` |
| `input-systems` | commandes tactiles et manette : zones mortes, actions nommées, réaffectation | `agent-developer` |
| `game-ai` | adversaires, trafic, police : perception, pilotage (steering), choix de trajectoire | `expert-conduite` |
| `ai-behavior-trees-utility-ai` | décisions de la police et des adversaires (arbre de comportement, score d'utilité) | `expert-conduite` |
| `performance-optimization` | images par seconde sur le téléphone : CPU ou GPU, appels de dessin, à-coups | `waforspeed-natif` |
| `shader-programming` | effets de shader (Fresnel, post-traitement, scintillement sur mobile) | `expert-realisme-3d` |
| `audio-design` | mixage moteur / musique / effets, volumes en décibels, sons qui se répètent | `agent-developer` |
| `game-ui-ux` | HUD et menus : zones sûres du téléphone, échelle, accessibilité | `design-street-racing` |
| `level-design` | rythme d'un circuit, lisibilité, points de passage | `expert-cartes` |
| `procedural-gen` | génération reproductible (graine) du décor ou du trafic | `expert-cartes` |
| `create-game-assets` | suivi des actifs : guide de style, contrôle, licences | `artiste-3d` |
| `save-systems` | sauvegarde : écriture atomique, versions, migration | `agent-developer` |

Non repris : `dialogue-systems` (pas de dialogues dans le jeu), skills de moteurs tiers (Unity, Godot, Unreal,
web, autres), genres et workflows (Steam, itch, game jam).
