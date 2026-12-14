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
### 2026-12-13 02:47:25 — 7. Conduite : adhérence réaliste (≈ 1 g) dans la conduite du téléphone (agent evol, 2e agent)
- Choix : régler l'ANCIENNE conduite (celle du téléphone, `g_conduiteMonde = false`) et ses aides vers ≈ 1 g, plutôt que de remettre
  la conduite « monde » en service (refusée par l'utilisateur en WFS-258). Skills expert-conduite, physics-tuning, camera-systems, game-feel.
- `player.h` / `player.cpp` : limite en virage de la voiture du joueur = `adherenceJeu` = 0,92 × μ du pneu de série
  (physique::adherencePneu) × g, soit 0,91 g (SUV) à 1,01 g (sportive) ; avant : Phys::grip × handling = 1,8 à 2,3 g.
  Direction (`Player::roueMax`) : à toute vitesse, le volant à fond demande au plus 1,2 × cette adhérence (avant : seulement
  au-dessus de 100 km/h) : le pouce garde toute sa course (avant, à 90 km/h, un quart de volant demandait déjà 1,5 g).
  `braquagePour` (pilotes des bancs) suit la même direction. Ordinateurs (Aide::Web) : conduite inchangée.
- Aide à la direction : vitesse permise calculée à 0,85 × cette adhérence (marge : voiture hors de l'axe, force centrifuge du jeu web).
  `vitesseVirageAide` regarde chaque segment (1,2 m) au lieu d'un point tous les 4 m (le segment le plus serré était vu ou manqué
  selon la position : vitesse permise en dents de scie, ordinateurs jusqu'à 11 % au-dessus) ; la police garde ses points de 4 m (WFS-540).
- Course à 5 : les ordinateurs prennent les virages à la même adhérence réaliste que le joueur (avant 1,8 g : 35 % plus vite que lui).
  Nitro sans trafic : recharge 0,015 → 0,012 par seconde (courses plus longues : 3 à 6 s de nitro sur 4 km gardés, RG-06 de WFS-189).
- Crissement des pneus (ancienne conduite) : au-delà de 92 % de la nouvelle adhérence (avant : jamais audible à 1 g).
- Tests adaptés (ils figeaient la limite de 2 g) : `test_direction_vitesse` (règles de WFS-258 vérifiées avec l'ancienne limite,
  volant à fond = adhérence réaliste), `test_course5` (recharge lue dans configgame), pilote des bancs `limiterPilote` (lacet voulu
  converti par braquagePour au lieu d'un gain réglé sur 2 g). Nouveau test `test_evol_adherence`.
- Mesures (`test_evol_adherence`, avant → après) : volant à fond, Golf 2,11 → 0,97 g, Corvette 2,11 → 0,97 g, Gallardo 2,20 → 0,99 g,
  Compass 1,83 → 0,91 g ; coup de pouce à 60 % à 57 km/h : cap +22° → +8° en 0,5 s ; à 90 km/h, quart / moitié / trois quarts /
  fond de volant : 1,50 / 2,11 / 2,11 / 2,11 g → 0,29 / 0,58 / 0,87 / 0,97 g ; un tour aide activée volant lâché (Golf) : Ville
  136 → 155 s, Corniche 100 → 118 s, Campagne 144 → 157 s, Grand Prix 138 → 162 s, 0 image sur le bas-côté.
  Banc `WFS_BANC=evol-crabe` (vraie partie, Corvette, Corniche) : cap gagné 0,5 s après le coup de volant 29,8° → 8,0°, 1,1 s après
  64,7° → 16,6° (avant : sur le trottoir de la plage à 1,1 s ; après : simple changement de file). Images `qa/evol/adherence-avant-apres-0.5s.jpg`
  et `-1.1s.jpg` (gauche avant, droite après). Course à 5 : aide activée dans les 3 premiers 7 à 8 fois sur 8, sans aide au moins
  1 victoire sur 8 par carte, ordinateurs jamais au-dessus de leur vitesse permise.
- Vérifié : 162 tests CPU verts (`tools/qa/tests_cpu.sh build`). Limites : non essayé sur téléphone ; voitures plus lentes en virage
  (tours 9 à 18 % plus longs, records anciens plus durs à battre) ; la force centrifuge du jeu web (poussée vers l'extérieur au-dessus
  de 70 km/h) est gardée.

### 2026-12-13 02:56:59 — 8. Fluidité : plus d'arrêt du GPU à chaque image (sonde du ciel) ni à chaque morceau de rue (ANO-311) (agent evol)
- Cause trouvée (journal du banc, compteur provisoire) : la sonde du ciel (cube 6 × 32 × 32 calculé sur le processeur, puis envoyé
  par une commande « one shot » qui ATTEND la fin du travail du GPU) était refaite à **chaque image**, de jour comme de nuit, sur
  toutes les cartes : sa signature contient la direction de la lune / du soleil, qui avance un peu à chaque image (heure du jeu).
  Mesuré : 40 recalculs sur 40 images (Ville et Campagne de nuit), 8 à 17 ms de processeur chacun au banc, plus l'attente du GPU :
  le processeur ne préparait jamais l'image suivante pendant que le GPU dessinait la précédente.
- Correction : `src/render/sonde_ciel.h` : sonde refaite seulement si une luminance / couleur change de plus de 3 % ou si l'astre
  tourne de plus de ≈ 0,3° (référence = dernière sonde faite : une dérive lente la refait quand même). Le ciel visible reste exact.
  `WFS_SONDE_CIEL_EXACTE=1` (banc) remet l'ancien comportement.
- Morceaux de décor construits pendant la course (commerces et terrasses de la Ville et de la Corniche, optiques des feux tricolores) :
  maillages en mémoire visible du processeur (`makeMesh(..., true)`, comme la route, la ville et l'architecture) au lieu d'un envoi par
  tampon de transfert : chaque envoi attendait le GPU (≈ 25 attentes par morceau de commerces) : saccade à chaque nouveau morceau.
- Vérifié : test `test_evol_sonde_ciel` (une image de lune : sonde gardée ; 1 000 images de dérive : 3 recalculs au lieu de 1 000) ;
  images identiques au pixel près avant / après (Ville et Campagne de nuit, Haute et Basse : écart moyen 0,000 à 0,001 /255) ;
  banc PC (lavapipe, machine partagée, ±25 % de bruit) : processeur moyen Campagne Basse 11,5 → 5,8 ms, Haute 25,0 → 15,3 ms,
  Ville Basse 10,8 → 7,8 ms (Ville Haute : dans le bruit) ; image complète Campagne Basse 792 → 516 ms (lavapipe) ; 167 tests CPU verts.
- Limite : le gain réel se mesure sur le téléphone (banc du téléphone des Réglages) ; les pics restants du banc PC viennent du
  traitement synchrone des sondes locales propre au banc (`synchrone()`), asynchrone sur le téléphone.

### 2026-12-13 03:19:24 — 9. La voiture de la course est celle du garage (WFS-601, ANO-319) (agent evol, chantier voiture du garage)
- **Cause trouvée** (reproduite sur le banc PC, parcours réel du joueur par touchers : partie sur la Corniche → garage → onglet
  « Skins » → Camouflage → « Choisir » → Terrain → « Rouler » sur la carte déjà chargée) :
  1. « Choisir » demande la voiture (`GameView::choisirVoiture`) ; au changement d'écran suivant, `Game::appliquerEcran` lance
     d'abord `Game::setCar`, qui pose la skin possédée sur la voiture de la course, **puis** prévient les écrans (`onEcran`) ;
     le garage, en partant (`SkinGarage::quitter`), rendait alors « son » aperçu en libérant l'unique texture d'habillage…
     qui était déjà celle de la voiture de la course ; et il ne la reposait pas (« Game::setCar s'en charge » : faux, il était
     passé avant). Résultat : voiture nue, c'est-à-dire **la peinture choisie sous la skin** (ici « Vert ») : la GT5 verte unie de
     la vidéo. Même chose pour toutes les voitures à skin.
  2. Le défaut ne se voyait pas sur le banc d'avant (garage-skins) parce que sa course changeait de carte : la partie était
     reconstruite (`Game::init` → `setCar`) et la skin reposée. Sur le téléphone, on repart sur la carte déjà chargée
     (« déjà chargée, pas de reconstruction ») : la skin restait perdue.
  3. Le « trou noir » de la lunette : le modèle d'origine de la GT5 (Corvette C7, CC BY) n'a **rien sous le hayon vitré** : à
     travers le verre on voyait 85 cm de vide jusqu'au soubassement, bordé des faces internes grises des panneaux. Avec la
     skin camouflage (claire) autour, ce vide sautait aux yeux ; au garage (plateau sombre), il passait inaperçu.
  - Ni le modèle, ni son niveau de détail ne changent entre garage et course : même fichier `cars/mustang.wfm`, voiture du
    joueur toujours dessinée complète (`dessinJoueur`, WFS-265). Les vitres sont bien dessinées (verre teinté) : ce qu'on
    voyait « sans vitres » était le pilote à travers les vitres latérales (normal) et ce coffre vide.
- **Corrections** :
  - `src/ui/garage_skin.cpp` (`quitter`) : si la texture posée habille déjà la voiture de la course, le garage n'y touche plus ;
    sinon il rend son aperçu et **repose toujours** l'habillage de la course.
  - `src/game/game.cpp` : `Game::habillerJoueur` (choix unique de la skin et des autocollants, utilisé par `setCar`) et **filet
    de sécurité à l'entrée en course** : si l'habillage voulu n'est pas sur la voiture du joueur (n'importe quel chemin : garage,
    atelier, salon, menu), il est reposé (hors course, une fois, journal « WFS-601 : entrée en course… »).
  - `tools/coffre_voitures.mjs` (nouveau) : bac de coffre moquetté sous la lunette de la GT5 (fond à 0,50 m, parois arrondies,
    cloison avant basse, 202 triangles, moquette noire), ajouté en dernier au `.wfm` et à chaque niveau du `.lod` ;
    `correctifs_voitures.h` : la GT5 a 33 matériaux (optiques avant inchangées) ; crédit complété dans `assets/licences/mustang.txt`.
  - Verre des voitures (`shaders/vehicule.glsl`, `vitre`) : le reflet vient de l'environnement de la pièce (sonde de la course,
    comme la peinture) et s'ajoute à ce qu'on voit au travers (il était multiplié par l'opacité) : la lunette renvoie un peu
    plus le décor (mesure au centre du hayon, vue de dessus : 0,040 → 0,051 en sRGB, gain faible à cet angle, Fresnel ≈ 5 %).
  - Variable de banc `WFS_AVANT_601=1` : comportement d'avant (captures avant / après seulement).
- **Vérifié** : nouveau banc `WFS_BANC=evol-voiture` (`src/ui/evol_voiture_banc.cpp`) : 5 parcours en images (GT5 Camouflage sur
  vert de jour et de nuit, 208 Rallye sur rouge, Golf Drift Tokyo sur blanc, M4 jaune sans skin : garage, course de dos, 3/4
  arrière, lunette, côté) et contrôle chiffré des 17 voitures (skin posée sur la voiture de la course = skin choisie) ;
  avant : « ÉCART … posée : aucune » ; après : OK. Tests CPU (dont `test_phares_optiques`).
- **17 voitures** (2026-12-13 05:26:46, `WFS_EVOL_VOITURE_17=1`, voitures du garage `voituresPermises()`, peinture rouge, skin
  Camouflage pour les 7 voitures qui l'ont : golf, p208, abarth, giulia, gt86, mustang, sf90 ; sans skin pour les 10 autres) :
  **après : 0 écart (52 contrôles OK)** ; avant (`WFS_AVANT_601=1`, arrêté après 9 voitures) : écart sur golf, p208 et abarth
  (« posée : aucune »), c'est-à-dire chaque voiture à skin.
- **Captures** (`qa/evol/wfs601/`, planches garage | avant | après) : GT5 Camouflage sur vert de jour et de nuit (dos, 3/4 arrière),
  lunette et côté de la GT5 avant / après, gros plan de la lunette sans / avec le bac de coffre, 208 Rallye, Golf Drift Tokyo,
  M4 jaune sans skin (témoin : identique avant et après).
- **Limites** : bac de coffre = gain modeste (la lunette reste un coffre sombre, comme une vraie C7 au coffre moquetté noir) ;
  banc sur la Corniche seulement (Duel, Course à 5 et Poursuite passent par le même `setCar` et le même filet d'entrée en course,
  non photographiés à part) ; pas d'essai sur téléphone.

### 2026-12-13 09:33:16 — Basse plus rapide et plus belle (retour du téléphone : « qualité et performance, même en Basse ») (agent evol)
- **Lecture de la ligne de perf du téléphone** : « 30 img/s » = cadence mesurée au moment de l'affichage, « cadence 60 » = cible
  de `qualite::cadenceCourse` ; « chauffe 1 » = chauffe modérée (bloque la remontée de résolution) ; « 0 appel · fond figé » =
  mesure prise en pause. Le coût vient surtout des pixels (essai couleur unie du lead dev : 37 → 12 ms sur S21 FE).
- **Changé (Basse seulement, `WFS_EVOL_BASSE_COMPLETE=1` = Basse d'avant)** :
  - `shaders/common.glsl`, `scene.frag`, `renderer.cpp` (`spotN.z` + 0,25) : Basse rapide = éclairage léger (`kL = 1`) pour tout
    sauf la route et ce qui est marqué complet ; petits défauts fins de la chaussée sautés (`route.glsl`).
  - `post.frag` / `renderer.cpp` (`postRapide`) : pas de halo en Basse, agrandissement de l'image sans les 4 lectures de bornage.
  - `lots_decor.h` (`lots::lodLoin`) : décor détaillé jusqu'à 60 m en Basse (200 m sinon), Ville, Plage et cartes à décor.
  - Feuillage et grilles : **alpha-to-coverage** sous MSAA (constante de spécialisation `A2C`, bord net à la Golus) au lieu du
    `discard` dur → moins d'escalier et de scintillement des arbres et des grilles (`WFS_EVOL_A2C=0` pour couper).
  - Ville : pelouses des parcs avec le vrai matériau de gazon texturé (`sols::materiau`, gazon tempéré) au lieu d'un vert uni.
  - Ciel : seuil des nuages recalé sur les quantiles mesurés du bruit (l'ancien seuil 0,75 n'était presque jamais atteint :
    ciel plat) → nuages visibles selon la couverture de chaque carte.
  - `bench_perf.cpp` : `WFS_PERF_SCENE_MOMENT=jour` possible (mesure de jour, comme la capture de l'utilisateur).
- **Vérifié** (banc PC lavapipe, Ville de jour, Mimosas, Basse 60 %, 1200x540, 20 images) : avant 132,0 / 131,4 ms GPU,
  411 026 triangles, CPU 407 ms → après 127,2 ms, 345 384 triangles (−16 %), CPU 384 ms. Lavapipe calcule surtout les sommets :
  le gain réel du téléphone (pixels) n'est pas mesurable ici, à confirmer sur l'APK. Tests CPU : 168 OK (test_agrandissement_net : signature de sceneNette gardée). Captures regardées : pelouse texturée,
  nuages, arbres lointains en LOD.
- **Limites** : la grille du parc n'est plus dessinée dans les blocs en LOD (60–150 m) en Basse ; pas d'essai sur téléphone.

### 2026-12-14 10:22:42 — Basse du téléphone refaite + mesures en course (retour : « Toujours catastrophique ») (agent evol)
- **Constat** : APK du run 1172 jugé « catastrophique » (S21 FE, Basse, Ville de jour : médiane 26,6 ms, 95 % 35,1 ms, 7 images
  > 50 ms en 20 s, post 5,2 ms, 954 Mo). Le banc PC (lavapipe) est limité par les sommets, le téléphone par les pixels, la bande
  passante et la chaleur : on change d'approche (pixels et octets d'abord) et on fait mesurer le vrai téléphone EN COURSE.
- **Mesures en course** (`src/ui/mesures_course.cpp`, réglage Affichage → « Mesures en course : Affichées / Cachées », affichées
  par défaut dans cet APK, clé `mesures` de reglages.txt) : img/s, durée d'image, temps CPU (android_main : mise à jour + rendu
  sans l'attente du GPU), attente du GPU, cadence ; GPU par passe (horodatages Vulkan : 6e horodatage = fin de la scène, d'où
  ombre · reflet · scène · bloom · finale+UI · total) ; écran / fenêtre / part de la scène / MSAA / format / qualité / chauffe ;
  appels, triangles, mémoire GPU (textures, maillages, cibles, puis détail par format) ; 20 s (médiane, 95 %, 99 %, > 33, > 50) ;
  dernier à-coup > 50 ms avec ce qui a été créé pendant l'image (maillages, matériaux, pipelines, Mo envoyés) ; appareil et pilote.
- **Basse du téléphone (tout le reste inchangé ; `WFS_EVOL_BASSE_COMPLETE=1` = Basse d'avant)** :
  1. Swapchain à 75 % de la fenêtre (1800 × 810 sur le S21 FE), agrandie par Android à l'affichage (compositeur, hors GPU du jeu) ;
     scène à 100 % de la swapchain : la passe finale et l'interface passent de 2,6 à 1,46 Mpx (−44 %) et la lecture de la scène
     passe de 9 lectures (bicubique) à 1. `vk.cpp` : `fenetre` (taille de la fenêtre) séparée de `swapExtent` ; `surfaceChanged`
     compare la fenêtre ; un « sous-optimal » seul ne recrée plus la swapchain (sinon boucle).
  2. Couleur de la scène en R11G11B10F (4 octets au lieu de 8) : moitié moins de mémoire de tuile, de résolution MSAA et de lecture
     par la passe finale (repli RGBA16F si le GPU ne le permet pas). MSAA ×2 gardé (feuillage anticrénelé par alpha-to-coverage) :
     avec ce format, la mémoire de tuile est celle d'un RGBA16F ×1.
  3. Passe finale rapide de jour : tramage par bruit entrelacé (plus de 2 sinus par pixel), agrandissement bilinéaire si la
     résolution dynamique réduit encore la scène.
  4. Cadence : en Basse, passage automatique à 30 img/s régulières (grille fixe d'android_main) quand 95 % des images dépassent
     20 ms pendant 6 s, retour à 60 quand le GPU a de la marge (< 11 ms pendant 10 s) : plus d'oscillation 30 / 40 / 60.
  5. Mémoire : textures des modèles plafonnées en Basse (512 ; voiture du joueur, garage, vitrine : 1024), KTX2 : niveaux trop
     grands sautés. Banc : textures 564 → 287 Mo, mémoire GPU 948 → 671 Mo (maillages 354 Mo inchangés).
  6. Nuages : 2 octaves de bruit au lieu de 4 en Basse.
- **Vérifié** (banc PC lavapipe, Ville de jour, Mimosas, Basse 60 %, 1200 × 540, 20 images, mesures affichées par `WFS_MESURES=1`) :
  avant (Basse complète d'avant) GPU 208 ms (scène 203, bloom 2,7, finale+UI 26,5) → après 127,6 ms (scène 125, bloom 0,1,
  finale+UI 6,5) ; la baisse de la scène vient surtout des textures plus petites (lavapipe lit les textures sur le processeur).
  La swapchain réduite ne se voit pas au banc (rendu hors écran) : son gain sur le téléphone est estimé, pas mesuré.
  Captures `qa/evol/basse-telephone/ville-jour-basse-avant.png` / `-apres.png` (image très proche ; tableau des mesures en haut
  à gauche). Tests CPU (test_reglages_onglets : 8 lignes dans Affichage ; test_agrandissement_net : condition de la Basse rapide).
- **Ce qui devrait gagner sur le téléphone, honnêtement** : passe finale + interface ≈ 5,2 → 1,5 à 2 ms (moins de pixels, 1 lecture,
  pas de sinus) ; scène : moins d'octets par pixel (format, textures) : gain de quelques ms, non chiffrable ici ; cadence : 30 img/s
  régulières au lieu d'à-coups si 60 n'est pas tenu. Les à-coups > 50 ms ne sont pas encore expliqués : la ligne « à-coups »
  du tableau dira à la prochaine capture s'ils viennent du CPU (créations) ou du GPU.
- **Limites** : rien d'essayé sur un vrai GPU mobile ; l'interface est rendue à 75 % puis agrandie (texte un peu moins fin) ;
  textures des voitures du trafic à 512 en Basse.

### 2026-12-14 10:58:07 — Moyenne du téléphone allégée, A2C coupée au téléphone, mesures GPU gardées en pause (agent evol)
- **Mesures de l'utilisateur (APK du run 1172)** : Basse Ville jour avec police : méd. 31,2 ms, 235 images > 33 ms ; Moyenne Ville
  avenue : méd. 56,3 ms, 95 % 128 ms (≈ 18 img/s), MSAA ×4, 1083 Mo.
- **Compteurs GPU « 0,0 »** : pas cassés : la ligne était lue dans les Réglages en pause, où le fond est figé (ombre, reflet et
  scène ne sont pas dessinés, donc 0 ms). Corrigé : les images au fond figé ne mettent à jour que la passe finale ; les valeurs de
  la course sont gardées (renderer.cpp, tsFige_). Le tableau en course (mesures_course.cpp) les donne en direct.
- **Moyenne du téléphone** (vrai GPU seulement, banc PC inchangé) : même chemin que la Basse pour les pixels : swapchain à 75 %
  agrandie par Android, scène en R11G11B10, MSAA ×2 au lieu de ×4, passe finale légère de jour (bloom gardé), cadence 60 sinon 30
  régulières, textures plafonnées à 1024 (voiture du joueur 2048). Ombres, bloom, ombrage complet et décor de la Moyenne gardés.
- **Alpha to coverage** coupée au téléphone (Basse, Moyenne) par prudence ; gardée en Haute et au banc PC.
- **Sols procéduraux** (pelouse du parc, prés) : 2 octaves de bruit en Basse au lieu de 4.
- Vérifié : compilation PC, 168 tests (test_course5 relancé seul : OK, lent dans la boucle). Rien de mesurable au banc PC pour ces
  changements (chemin du vrai GPU) : à confirmer sur le téléphone avec le tableau des mesures en course.
- APK : run 1174 de `build.yml` sur `evol` (commit e8c4dca2) vert, publié dans la Release `apercu-evol` (run 1173, commit 7779e08a, vert aussi).
