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

### 2026-12-13 00:17:00 — 3. Découverte : le jeu roule avec l'ANCIENNE conduite ; corrections dans ce modèle (agent evol)
- `g_conduiteMonde = false` (WFS-258, repli demandé par l'utilisateur) : sur le téléphone, la voiture suit l'ancien modèle
  « arcade » (cap compté par rapport à la route). La correction n° 1 (glissière) ne vaut que pour la conduite dans le monde,
  gardée en réserve ; elle ne change rien sur le téléphone. Mesure dans le vrai jeu (banc `WFS_BANC=evol-crabe`, GT5, Corniche,
  aide coupée, 57 km/h, consigne 0,6) : **cap +30° en 0,5 s, +65° en 1,1 s** (limite latérale de l'ancien modèle : Phys::grip 18 ×
  handling ≈ 2 g, deux fois une vraie voiture) : c'est le « pivot » de la vidéo.
- **Accident** (ancienne conduite, joueur) : la rotation du choc tourne la vraie caisse (la voiture va où elle pointe) au lieu
  d'un tête-à-queue seulement dessiné (jusqu'à 290°) pendant que la trajectoire allait tout droit : plus de « crabe » après un choc.
- **Courbe de réponse du pouce** (skill input-systems ; `direction.h`, `courbePouce`) : consigne = signe · |x|^1,5, zone morte
  3 % : pouce à 10 % → 2 % de volant, 30 % → 15 %, 60 % → 45 %, au bout → 100 %. Un petit coup de pouce fait tourner 2 fois
  moins (au-dessous de la limite d'adhérence, le lacet suit la consigne) ; le braquage maximal ne change pas.
- Essayé puis **retiré** : limite latérale réaliste (≈ 1 g) et volant plus lent à haute vitesse : 5 tests de conduite en échec
  (aide qui ne passe plus certains virages, pilotes des bancs, adversaires) ; l'ancien modèle est réglé autour de 2 g partout.
  Vraie solution à mener : revenir à la conduite dans le monde (WFS-241) une fois réglée, ou régler l'ancien modèle et ses aides
  ensemble (chantier à part).
- Vérifié : 12 tests de conduite, police, trafic et pilotes verts ; banc evol-crabe (captures avant / après).

### 2026-12-13 00:18:48 — 4. Caméra de poursuite qui suit mieux le cap (agent evol)
- Skill camera-systems. `camera_vue.cpp` : suivi du cap 3,4 → 5,5 /s. Avec 3,4, la caméra restait 15 à 18° derrière une voiture
  qui tourne vite : la caisse paraissait en travers de sa route (le « crabe » vu sur la vidéo). Retard ≈ 0,18 s au lieu de 0,29 s.
- Vérifié : test_systems, test_regard_cockpit, test_fluidite_reference verts ; captures avant / après (pouce à 60 %, GT5, Corniche,
  0,5 s après le coup de volant) dans `qa/evol/pivot-avant-apres-*.jpg` (gauche : avant, droite : après) : cap +29,8° → +23,8°,
  voiture moins tournée dans l'image.

### 2026-12-13 01:24:38 — APK de evol (agent evol)
- CI `build.yml` lancée à la main sur `evol` (commit ea15b6c2, synchronisée avec main) : **run n° 1170 (id 49044955880) vert**
  (compilation, tests, banc texte, parcours menu1-2400, endurance, APK). APK dans la Release `apercu-evol` (WaForSpeed.apk,
  « construction 1170 (ea15b6c) »), copié localement dans `apk-evol/WaForSpeed-evol.apk` (non commité),
  SHA-256 52221403eb80abcdc58888c8b9913a08f83614d668829aca377a45724d9593c5.
- 161 tests CPU verts en local avant le lancement.

### 2026-12-13 02:16:01 — 5. Fluidité : reprise des travaux de performance WFS-611 à 615 (agent evol, chantier fluidité et nuit)
- Constat : ces 5 tickets (faits par le lead dev sur `feature/waforspeed-611` à `615`, bloqués côté `main`) n'étaient pas dans `evol`.
  Fusion de `feature/waforspeed-615` (qui contient 612, 613, 614 et la reprise de 611) dans `evol`, sans conflit (commit 08c55ed6) :
  shader de scène spécialisé par famille d'objets (route ≈ 7 400 instructions SPIR-V, décor ≈ 4 000 au lieu de ≈ 20 000), écran
  en 120 Hz quand il le permet (une image de 20 ms s'affiche à 40 img/s au lieu de 30), halo de la passe finale à demi-définition,
  lumières de nuit limitées par tuile d'écran, agrandissement net (Catmull-Rom borné) quand la scène est rendue à 45 %, interrupteurs
  de diagnostic du banc du téléphone.
- Mesures déjà faites par le lead dev (journal de `feature/waforspeed-615`) : téléphone S21 FE, Ville Basse 45 % : nuit 62 → 42,5 ms,
  jour 24,1 ms ; banc PC : passe finale 54,6 → 22,9 ms ; images identiques au pixel près (familles, tuiles).
- Vérifié ici : compilation complète, 166 tests CPU (test_familles_pipeline, test_halo_reduit, test_tuiles_lumieres,
  test_agrandissement_net compris) ; test_audio_chocs n'échoue que sur sa mesure de temps quand la machine est chargée (vert seul).

### 2026-12-13 02:16:01 — 6. Image de nuit : ciel des villes et vraie nuit à la campagne (ANO-308) (agent evol)
- Ciel : la nuit, le ciel valait partout celui d'une nuit sans ville (0,000 6 cd/m²) : aplat noir au-dessus de la Ville.
  Nouveau `src/render/ciel_nuit.h` : voile lumineux des villes (Falchi 2016, Kyba 2011) ; Ville sous la pluie (ciel couvert) :
  0,11 cd/m² au zénith, 2,5 fois plus à l'horizon, teinte chaude des rues ; Corniche : 2,7 mcd/m², 6 fois plus à l'horizon ;
  circuit éclairé : 6,8 mcd/m², blanc. Même profil dans le ciel du GPU (`eclairage_ciel.glsl`, cielP.x < 0 la nuit) et dans la sonde
  du ciel du processeur ; luminance de skyTop / skyHorizon gardée (reflets inchangés). Ville : brume lointaine de la même teinte.
- Campagne (« fausse nuit grise ») : l'exposition suivait le seul clair de lune (EV −2,9) : paysage aussi clair que la tache des
  phares, voiture grise, aucun faisceau. L'œil du conducteur s'adapte aussi à la route sous ses phares : +1 lx d'éclairement
  équivalent (`E_PHARES_ADAPTATION`, CIE 191) → EV ≈ −0,9 ; rue éclairée (≥ 20 lx) : presque rien ne change.
- Vérifié : nouveau test `test_evol_ciel_nuit` ; captures du banc `WFS_BANC=perf WFS_MOMENT=nuit` (dernière image) avant
  (`WFS_EVOL_NUIT=0`) / après, regardées : `qa/evol/nuit-*-avant-apres.jpg` (haut : avant, bas : après). Ville : ciel brun-orangé
  derrière les immeubles (ciel 5 → 16 /255), silhouettes lisibles ; Campagne : route sous les phares, paysage sombre et bleuté, voiture
  bleue (route hors phares 62 → 29 /255) ; Corniche : dégradé vers l'horizon, un peu plus sombre ; circuit : ciel gris sombre éclairé.
  Essais retirés : teinte chaude à la Corniche (toute la côte virait à l'orange), 1,5 lx de phares (Corniche trop sombre).
