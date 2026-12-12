# Journal de l'agent Évol (branche `evol`)

### 2026-12-12 23:57:33 — 1. Conduite : plus de « crabe » contre la glissière (ANO-318) (agent evol)
- Cause trouvée (reproduction sans GPU, Corniche, GT5, volant tenu à 60 % jusqu'au bord puis frein) : le cap n'était redressé
  que pendant le pas où la voiture dépassait le bord ; plaquée contre la glissière par ses pneus, elle n'en dépassait presque
  plus et restait en travers : **52° entre le cap et la trajectoire pendant plus d'une seconde**, frein tenu (la « glisse en crabe
  vers le trottoir » de la vidéo). En pleine route, le modèle de conduite est sain : coup de volant G/D à 55 km/h, dérive ≤ 3°.
- Correction (`src/game/player.cpp`) : contact gardé 0,3 s tant que la voiture frotte (à moins de 40 cm du bord) ; la caisse
  pivote jusqu'à s'aligner sur la glissière, d'autant plus vite qu'elle roule vite.
- Accident avec le trafic (`src/game/player.h`, `accident`) : en conduite dans le monde, le choc donne une vraie vitesse de
  lacet (0,3 à 1,2 rad/s) au lieu d'un tête-à-queue seulement dessiné (jusqu'à 290°) pendant que la trajectoire allait tout droit.
- Vérifié : nouveau test `test_evol_glissiere` (avant : 31 à 52° ; après : 6 à 7°, accident : dérive max 22°, 0 rotation
  dessinée) ; 161 tests CPU verts ; banc `WFS_BANC=evol-crabe` (captures avant / après dans la vraie partie).

### 2026-12-12 23:57:33 — 2. Son : le moteur s'efface sous un choc (ANO-310) (agent evol)
- Constat (recette VABF) : le son d'un choc culmine vers −20 dBFS, sous le moteur. Skill `audio-design` (« ducking »).
- `src/audio/baisse_choc.h` + accroche dans `audio_system.cpp` : le bus du moteur baisse de −3 à −6 dB (petit choc, selon la
  vitesse d'impact) ou −9 dB (accident), attaque 8 ms, tenue 0,12 s, relâche 0,45 s ; le coup sourd et le son de l'obstacle ne
  bougent pas : ils ressortent de 6 à 9 dB. Thread audio sans allocation ni verrou (demande atomique).
- Vérifié : test `test_evol_baisse` (profondeurs, aucun clic : < 0,01 dB par échantillon, retour à −0,05 dB en 0,8 s).
