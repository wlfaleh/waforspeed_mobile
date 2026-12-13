# WaForSpeed Mobile — moteur natif C++20 / Vulkan
cmake_minimum_required(VERSION 3.22)
project(WaForSpeed LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# ---------- shaders GLSL -> SPIR-V (inclus dans le binaire) ----------
if(ANDROID)
  # glslc est fourni par le NDK (shader-tools/<hôte>/glslc)
  file(GLOB GLSLC_FOUND "${ANDROID_NDK}/shader-tools/*/glslc")
  list(LENGTH GLSLC_FOUND GLSLC_N)
  if(GLSLC_N EQUAL 0)
    message(FATAL_ERROR "glslc introuvable dans ${ANDROID_NDK}/shader-tools")
  endif()
  list(GET GLSLC_FOUND 0 GLSLC)
else()
  find_program(GLSLC glslc REQUIRED)
endif()
message(STATUS "Compilateur de shaders : ${GLSLC}")
set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(SHADER_OUT ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${SHADER_OUT})
set(SHADER_INCS)
file(GLOB SHADER_GLSL CONFIGURE_DEPENDS ${SHADER_DIR}/*.glsl)   # WFS-149 (RG-05) : route, vehicule, decor, eclairage
foreach(S scene.vert scene.frag sky.vert sky.frag post.vert post.frag ui.vert ui.frag shadow.vert shadow.frag scene_skin.vert shadow_skin.vert scene_skin.frag prepasse.frag plein_ecran.vert passe_essai.frag scene_copie.frag)   # WFS-150 : pré-passe, passe d'essai ; WFS-425 : copie de la scène ×1
  add_custom_command(
    OUTPUT ${SHADER_OUT}/${S}.inc
    COMMAND ${GLSLC} -O --target-env=vulkan1.0 -mfmt=num -I ${SHADER_DIR} -o ${SHADER_OUT}/${S}.inc ${SHADER_DIR}/${S}
    DEPENDS ${SHADER_DIR}/${S} ${SHADER_DIR}/common.glsl ${SHADER_GLSL}   # WFS-149 : fichiers inclus par domaine
    COMMENT "Shader ${S}")
  list(APPEND SHADER_INCS ${SHADER_OUT}/${S}.inc)
endforeach()
add_custom_target(shaders DEPENDS ${SHADER_INCS})

# sources du moteur : tous les .cpp des dossiers du jeu sont pris automatiquement (WFS-30) —
# un nouveau module = un nouveau fichier, sans modifier ce fichier
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/src/core/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/render/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/world/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/audio/*.cpp)
list(APPEND ENGINE_SOURCES src/platform/manette.cpp src/platform/manette_jeu.cpp)   # WFS-22 : manettes (Android, banc)
list(APPEND ENGINE_SOURCES src/platform/retour_systeme.cpp)   # WFS-116 : touche Retour du téléphone (Android ; compilé aussi au banc)
list(APPEND ENGINE_SOURCES src/platform/chauffe.cpp src/platform/chauffe_systeme.cpp)   # WFS-123 : chauffe, 30 / 60 images/s
list(APPEND ENGINE_SOURCES src/platform/plantage.cpp)   # WFS-126 : rapport de plantage (Android, banc)
# WFS-279 : version de l'écran de chargement : versionName de android/app/build.gradle (seule source, -DWFS_VERSION) ;
# PC, bancs et tests : « dev » (captures identiques d'un run à l'autre) ; seuls chargement.cpp et son test la reçoivent
set(WFS_VERSION "dev" CACHE STRING "Version de l'APK affichée à l'écran de chargement (WFS-279)")
set_source_files_properties(src/ui/ecrans/chargement.cpp tests/test_version_chargement.cpp PROPERTIES COMPILE_DEFINITIONS "WFS_VERSION=\"${WFS_VERSION}\"")

if(MSVC)
  set(WARN /W3)
else()
  set(WARN -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

if(ANDROID)
  add_library(native_app_glue STATIC ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)
  target_include_directories(native_app_glue PUBLIC ${ANDROID_NDK}/sources/android/native_app_glue)
  add_library(waforspeed SHARED ${ENGINE_SOURCES} src/platform/android_main.cpp src/platform/manette_android.cpp)
  add_dependencies(waforspeed shaders)
  target_include_directories(waforspeed PRIVATE ${SHADER_OUT})
  target_compile_options(waforspeed PRIVATE ${WARN})
  set_target_properties(waforspeed PROPERTIES LINK_FLAGS "-u ANativeActivity_onCreate")
  target_link_libraries(waforspeed native_app_glue android log vulkan aaudio)   # aaudio : son (WFS-10)
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  include(ios/ios.cmake)   # WFS-22 : application iOS (MoltenVK), voir ios/ios.cmake et .github/workflows/ios.yml
elseif(WIN32)
  # WFS-602 : version PC Windows (compilation croisée MinGW, tools/pc/mingw-w64.cmake ; installateur : tools/pc/construire_installateur.sh).
  # WFS_VULKAN_INCLUDE : dossier qui contient vulkan/ (en-têtes seuls) ; vulkan-1.dll vient du pilote de la carte graphique.
  set(WFS_VULKAN_INCLUDE "" CACHE PATH "Dossier des en-têtes Vulkan (contient vulkan/vulkan.h)")
  set(VULKAN_IMPORT ${CMAKE_CURRENT_BINARY_DIR}/libvulkan-1.a)
  add_custom_command(OUTPUT ${VULKAN_IMPORT}
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tools/pc/vulkan-1.sh ${WFS_VULKAN_INCLUDE} ${VULKAN_IMPORT}
    COMMENT "Bibliothèque d'importation vulkan-1.dll")
  add_custom_target(vulkan_import DEPENDS ${VULKAN_IMPORT})
  add_executable(WaForSpeed WIN32 ${ENGINE_SOURCES} src/platform/windows_main.cpp src/platform/reseau_windows.cpp tools/pc/waforspeed.rc)   # WFS-604 : duel par WinHTTP
  add_dependencies(WaForSpeed shaders vulkan_import)
  target_include_directories(WaForSpeed PRIVATE ${SHADER_OUT} ${WFS_VULKAN_INCLUDE})
  target_compile_definitions(WaForSpeed PRIVATE NOMINMAX _USE_MATH_DEFINES)
  target_compile_options(WaForSpeed PRIVATE ${WARN} -include ${CMAKE_CURRENT_SOURCE_DIR}/tools/pc/compat_windows.h)
  # programme autonome : bibliothèques de MinGW liées dans le .exe (aucune DLL à livrer à côté)
  target_link_options(WaForSpeed PRIVATE -static -static-libgcc -static-libstdc++)
  target_link_libraries(WaForSpeed ${VULKAN_IMPORT} ws2_32 winhttp)
else()
  find_package(Vulkan REQUIRED)
  find_package(Threads REQUIRED)
  add_executable(wfs_bench ${ENGINE_SOURCES} src/platform/desktop_main.cpp src/platform/endurance_banc.cpp)   # WFS-91 : banc d'endurance
  add_dependencies(wfs_bench shaders)
  target_include_directories(wfs_bench PRIVATE ${SHADER_OUT})
  target_compile_options(wfs_bench PRIVATE ${WARN})
  target_link_libraries(wfs_bench Vulkan::Vulkan Threads::Threads)
  add_executable(test_track tests/test_track.cpp src/game/track.cpp src/game/player.cpp)
  add_executable(test_systems tests/test_systems.cpp)
  add_executable(test_traffic tests/test_traffic.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)
  add_executable(test_cartes tests/test_cartes.cpp src/game/track.cpp)   # WFS-14 : tracé des cartes = jeu web
  target_link_libraries(test_traffic Threads::Threads)
  add_executable(test_course tests/test_course.cpp tests/test_commandes.cpp src/game/course.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)
  target_link_libraries(test_course Threads::Threads)
  add_executable(test_duel tests/test_duel.cpp src/game/duel.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-21
  add_executable(test_binarypack tests/test_binarypack.cpp src/game/binarypack.cpp)   # WFS-89 : messages de PeerJS
  target_link_libraries(test_duel Threads::Threads)
  add_executable(test_relais tests/test_relais.cpp src/game/reseau_relais.cpp src/game/duel.cpp src/game/player.cpp src/game/track.cpp)   # WFS-112 : relais du duel entre amis
  target_link_libraries(test_relais Threads::Threads)
  target_compile_definitions(test_relais PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_effets tests/test_effets.cpp src/render/effets_particules.cpp)   # WFS-65
  add_executable(test_roues tests/test_roues.cpp src/game/roues.cpp)   # WFS-60
  add_executable(test_trafic_vivant tests/test_trafic_vivant.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-67
  add_executable(test_trafic_duree tests/test_trafic_duree.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-281 : trafic stable sur 10 min
  target_link_libraries(test_trafic_duree Threads::Threads)
  add_executable(test_roues_suivies tests/test_roues_suivies.cpp src/game/roues.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-452 : roues qui tournent et braquent
  target_link_libraries(test_roues_suivies Threads::Threads)
  target_link_libraries(test_trafic_vivant Threads::Threads)
  add_executable(test_qualite tests/test_qualite.cpp src/render/qualite_auto.cpp)   # WFS-15
  add_executable(test_cache_pipelines tests/test_cache_pipelines.cpp src/render/cache_pipelines.cpp)   # WFS-262 (RG-01)
  add_executable(test_shader_leger tests/test_shader_leger.cpp)   # WFS-264 (RG-06)
  add_executable(test_lod_distance tests/test_lod_distance.cpp)   # WFS-265 (RG-01)
  add_executable(test_chauffe tests/test_chauffe.cpp src/platform/chauffe.cpp src/render/qualite_auto.cpp)   # WFS-123 : chauffe
  add_executable(test_appui tests/test_appui.cpp)   # WFS-113 : un doigt = un appui
  add_executable(test_petit_ecran tests/test_petit_ecran.cpp)   # WFS-147 : téléphone couché en dp
  add_executable(test_version_chargement tests/test_version_chargement.cpp)   # WFS-279 : version de l'écran de chargement
  add_executable(test_fond_chargement tests/test_fond_chargement.cpp)   # WFS-597 : image de fond de l'écran de chargement
  add_executable(test_minicarte tests/test_minicarte.cpp)   # WFS-173 : place et projection de la mini-carte
  add_executable(test_course5 tests/test_course5.cpp src/game/course5.cpp tests/test_poursuite.cpp src/game/poursuite.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/track.cpp src/game/player.cpp)   # WFS-110 : course à 5 voitures ; WFS-111 : poursuite ; WFS-119 : sauvegarde (mode gardé) ; WFS-189 : player.cpp (courses simulées)
  add_executable(test_course5_ordinateurs tests/test_course5_ordinateurs.cpp src/game/course5.cpp src/game/duel.cpp src/game/traffic.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/core/jobs.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-327 : adversaires sur une vitesse de virage possible, course disputée
  target_link_libraries(test_course5_ordinateurs Threads::Threads)
  add_executable(test_voitures_retirees tests/test_voitures_retirees.cpp src/game/course5.cpp src/game/poursuite.cpp src/game/duel.cpp src/game/traffic.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/core/jobs.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-404 : voitures retirées (licence NC)
  target_link_libraries(test_voitures_retirees Threads::Threads)
  add_executable(test_retour_systeme tests/test_retour_systeme.cpp)   # WFS-116 : touche Retour du téléphone
  add_executable(test_reglages_appui tests/test_reglages_appui.cpp)   # WFS-290 : cible de 48 dp, anti-rebond des réglages
  add_executable(test_credits tests/test_credits.cpp src/ui/credits_texte.cpp)   # WFS-406 : écran Crédits (lecture de CREDITS.txt, noms, RG-06)
  add_executable(test_cgu_appui tests/test_cgu_appui.cpp)   # WFS-355 : appuis des CGU (destination, cible de 48 dp, pose ou lever perdu)
  add_executable(test_reglages_onglets tests/test_reglages_onglets.cpp)   # WFS-291, WFS-318 : lignes et onglets des réglages
  add_executable(test_reglages_etoiles tests/test_reglages_etoiles.cpp src/game/boutique.cpp src/game/boutique_banc.cpp src/game/score_course.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-546 : mode testeur, bouton étoile (+2500 ★) du menu caché
  add_executable(test_langue tests/test_langue.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/track.cpp)   # WFS-504 : tables FR / EN, langue du téléphone, clé langue=
  add_executable(test_messages tests/test_messages.cpp)   # WFS-567 : messages de course (place, couleurs, contraste, titres courts)
  add_executable(test_banc_telephone tests/test_banc_telephone.cpp src/render/banc_telephone.cpp)   # WFS-420 : banc de performance du téléphone
  add_executable(test_fantome_etiquette tests/test_fantome_etiquette.cpp src/game/fantome.cpp src/game/binarypack.cpp)   # WFS-318 : réglage et étiquette du fantôme
  add_executable(test_configgame tests/test_configgame.cpp src/core/configgame.cpp)   # WFS-128 : configgame.json
  add_executable(test_manette tests/test_manette.cpp src/platform/manette.cpp)   # WFS-22 : manettes
  add_executable(test_masquage tests/test_masquage.cpp src/render/masquage.cpp)   # WFS-82
  add_executable(test_ktx2 tests/test_ktx2.cpp src/render/ktx2.cpp)   # WFS-149 (RG-01) : textures KTX2
  add_executable(test_vehicule_skin tests/test_vehicule_skin.cpp src/render/vehicule_skin_donnees.cpp src/render/ktx2.cpp)   # WFS-492 : skins (EAC, textures Rallye)
  add_executable(test_vehicule_autocollants tests/test_vehicule_autocollants.cpp src/render/vehicule_autocollants.cpp src/render/vehicule_etc2.cpp src/render/vehicule_skin_donnees.cpp)   # WFS-495 : autocollants (ETC2, cuisson)
  add_executable(test_cockpit tests/test_cockpit.cpp src/render/vehicule_cockpit_defs.cpp src/render/vehicule_cockpit_volant.cpp src/render/vehicule_cockpit_details.cpp)   # WFS-197 : intérieurs par modèle de la vue cockpit
  add_executable(test_cockpit_ferme tests/test_cockpit_ferme.cpp src/render/vehicule_cockpit_defs.cpp)   # WFS-349 : habitacle fermé sur les côtés
  add_executable(test_retroviseurs tests/test_retroviseurs.cpp src/render/retroviseurs_geo.cpp src/render/vehicule_cockpit_defs.cpp)   # WFS-324 : rétroviseurs à reflet
  add_executable(test_regard_cockpit tests/test_regard_cockpit.cpp src/core/configgame.cpp src/render/vehicule_cockpit_defs.cpp)   # WFS-235 : regard du conducteur en vue Cockpit
  add_executable(test_tangentes tests/test_tangentes.cpp src/render/mesh.cpp)   # WFS-149 (RG-04, M-02) : tangentes, .wfm versionnés
  add_executable(test_hayon_golf tests/test_hayon_golf.cpp)   # WFS-456 (RG-01, RG-02) : Golf, hayon sans emblème, phares sans liseré rouge
  add_executable(test_passes tests/test_passes.cpp src/render/qualite_auto.cpp)   # WFS-150 : faces de la cubemap, niveau Ultra
  add_executable(test_passe_scene tests/test_passe_scene.cpp)   # WFS-425 : passe de scène (×1 copiée dans la cible HDR, ×2 / ×4 inchangés)
  add_executable(test_feux_modele tests/test_feux_modele.cpp)   # WFS-109 : découpe des feux arrière, transition du stop
  add_executable(test_phares tests/test_phares.cpp)   # WFS-218 : feux de croisement du joueur (flux, coupure, portée)
  add_executable(test_phares_optiques tests/test_phares_optiques.cpp)   # WFS-413 : optiques avant mesurées (≤ 2 cm), 17 voitures
  target_compile_definitions(test_phares_optiques PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_conduite_libre tests/test_conduite_libre.cpp src/game/track.cpp src/game/player.cpp)   # WFS-90
  add_executable(test_commandes tests/test_commandes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-108 : commandes tactiles
  target_compile_definitions(test_commandes PRIVATE TEST_COMMANDES_SEUL)
  add_executable(test_audio tests/test_audio.cpp src/audio/engine_synth.cpp src/audio/trafic_sons.cpp src/game/player.cpp src/game/track.cpp)   # WFS-121 : sons du trafic
  add_executable(test_sauvegarde tests/test_sauvegarde.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/track.cpp)   # WFS-24 (std::thread : glibc ≥ 2.34)
  add_executable(test_personnalisation tests/test_personnalisation.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-487 : catalogue de personnalisation, prix, possession
  add_executable(test_atelier tests/test_atelier.cpp src/ui/ecrans/atelier_calques.cpp src/render/vehicule_autocollants.cpp src/render/vehicule_etc2.cpp src/render/vehicule_skin_donnees.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-496 : atelier d'autocollants (calques, annuler / refaire, sauvegarde)
  add_executable(test_boutique tests/test_boutique.cpp src/game/boutique.cpp src/game/boutique_banc.cpp src/game/score_course.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-498 : portefeuille d'étoiles, prix des voitures, essai gratuit, équilibrage, WFS-536 : étoiles du score, joueurs simulés
  add_executable(test_garage_achat tests/test_garage_achat.cpp src/ui/garage_achat_prix.cpp src/game/pret.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-489 : prix des pastilles du garage, ce qui manque, achat refusé ou fait
  add_executable(test_garage_finition tests/test_garage_finition.cpp src/ui/garage_achat_prix.cpp src/game/pret.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-491 : ordre, prix et rendu des finitions, ce qui manque, achat refusé ou fait
  add_executable(test_garage_skin tests/test_garage_skin.cpp src/game/skin_offerte.cpp src/game/market.cpp src/ui/garage_achat_prix.cpp src/game/pret.cpp src/game/cadeau.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-494 : skins du garage, skin offerte, donnerSkin, bon de skin, ce qui manque
  add_executable(test_garage_voitures tests/test_garage_voitures.cpp src/ui/garage_achat_prix.cpp src/game/pret.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/ui/garage_achat_texte.cpp src/ui/langue.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-499 : voitures bloquées, achat, essai, prix en texte FR / EN ; WFS-502 : voiture prêtée, durée en texte
  target_compile_definitions(test_garage_voitures PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_score_course tests/test_score_course.cpp src/game/score_course.cpp src/core/configgame.cpp)   # WFS-535 : score d'une course et conversion en étoiles
  add_executable(test_score_fin tests/test_score_fin.cpp)   # WFS-537 : compte « +N ★ » et nombres d'étoiles FR / EN
  add_executable(test_market tests/test_market.cpp src/game/market.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-510 : market (packs, livre des achats, ×2, boutique simulée)
  add_executable(test_cadeau tests/test_cadeau.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/game/pret.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-500 : cadeau du jour (100 000 tirages, garantie, jour, heure reculée, sauvegarde)
  add_executable(test_cadeau_ecran tests/test_cadeau_ecran.cpp src/ui/ecrans/cadeau_jour_calculs.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/game/pret.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-501 : écran du cadeau (compte à rebours, chances, garantie)
  add_executable(test_market_ecran tests/test_market_ecran.cpp)   # WFS-513 : écran Market (boutons, ordre des cartes, solde qui monte, restauration)
  add_executable(test_pret tests/test_pret.cpp src/game/pret.cpp src/game/cadeau.cpp src/game/skin_offerte.cpp src/game/boutique.cpp src/game/personnalisation.cpp src/game/sauvegarde.cpp src/game/profil.cpp src/game/track.cpp src/core/configgame.cpp)   # WFS-502 : voiture prêtée (24 h pour activer, 3 h, heure reculée, course commencée, relance)
  add_executable(test_profil tests/test_profil.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/track.cpp)   # WFS-480 : profil du joueur (pseudo, plaque, mots interdits, statistiques, 20 dernières courses)
  add_executable(test_paquets tests/test_paquets.cpp src/ui/ecrans/paquets_etape.cpp src/core/carte_cuite.cpp src/ui/langue.cpp)   # WFS-306 : étape « Mise à jour et installation des paquets » (machine d'états) ; WFS-507 : messages par ui::tr
  target_compile_definitions(test_paquets PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_carte_cuite tests/test_carte_cuite.cpp src/core/carte_cuite.cpp)   # WFS-301 : paquets de cartes (format, vérification, 2e source)
  add_executable(test_batiments_cuits tests/test_batiments_cuits.cpp src/world/archi_cuit.cpp src/world/archi_kit.cpp src/world/archi_geo.cpp src/world/archi_details.cpp src/world/archi_ouvertures.cpp src/core/carte_cuite.cpp)   # WFS-416 : bâtiments du kit cuits dans le paquet (3 niveaux, recopie, zéro construction, blocs refusés)
  add_executable(test_cartes_v2_donnees tests/test_cartes_v2_donnees.cpp src/world/cartes_v2/carte_donnees.cpp src/core/carte_cuite.cpp src/game/track.cpp src/game/trace_cartes.cpp)   # WFS-343 : cartes 100 % dynamiques
  target_compile_definitions(test_cartes_v2_donnees PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_sols tests/test_sols.cpp src/world/sols.cpp src/world/cartes_v2/carte_donnees.cpp src/core/carte_cuite.cpp src/game/track.cpp src/game/trace_cartes.cpp)   # WFS-383 : sols des cartes
  target_compile_definitions(test_sols PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_cartes_v2_saison tests/test_cartes_v2_saison.cpp src/world/cartes_v2/carte_donnees.cpp src/core/carte_cuite.cpp src/game/track.cpp src/game/trace_cartes.cpp src/game/player.cpp src/render/route_revetements_defs.cpp)   # WFS-346 : saison (neige, flocons, adhérence)
  target_compile_definitions(test_cartes_v2_saison PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_cartes_v2_abris tests/test_cartes_v2_abris.cpp src/world/cartes_v2/carte_donnees.cpp src/core/carte_cuite.cpp src/game/track.cpp src/game/trace_cartes.cpp src/render/route_revetements_defs.cpp)   # WFS-392 : tunnels (chaussée sèche, luminaires)
  target_compile_definitions(test_cartes_v2_abris PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_creation_profil tests/test_creation_profil.cpp src/ui/ecrans/creation_profil_saisie.cpp src/game/profil.cpp)   # WFS-481 : saisie de l'écran « Crée ton pilote » (claviers, plaque proposée, erreurs, textes FR / EN)
  add_executable(test_cgu tests/test_cgu.cpp src/ui/ecrans/cgu_texte.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/track.cpp)   # WFS-308 : CGU (texte, version, clé cgu=)
  add_executable(test_records tests/test_records.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/game/fantome.cpp src/game/binarypack.cpp src/game/track.cpp)   # WFS-125 : records par mode, fantôme
  add_executable(test_plantage tests/test_plantage.cpp src/platform/plantage.cpp)   # WFS-126 : anneau du journal, rapport de plantage
  add_executable(test_fidelite_soleil tests/fidelite_soleil.cpp)   # WFS-148 (RG-02) : soleil (NOAA) contre 10 valeurs de contrôle
  add_executable(test_fidelite tests/fidelite_referentiel.cpp src/game/roues.cpp)   # WFS-148 (RG-01, RG-05) : référentiel du réel, mesures géométriques
  add_executable(test_fidelite_humains tests/fidelite_humains.cpp)   # WFS-209 : humains réalistes (M-01, M-02, squelette du jeu)
  target_compile_definitions(test_fidelite_humains PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_fidelite_voitures tests/fidelite_voitures.cpp src/game/roues.cpp)   # WFS-158 : audit des 20 voitures (mesure « fiche »)
  target_compile_definitions(test_fidelite_voitures PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_fidelite_voitures_finitions tests/fidelite_voitures_finitions.cpp)   # WFS-490 : finitions de la peinture (codage, valeurs du shader)
  target_compile_definitions(test_fidelite_voitures_finitions PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_police_bandes tests/test_police_bandes.cpp src/game/roues.cpp)   # WFS-460 : bandes « POLICE » posées sur la tôle
  target_compile_definitions(test_police_bandes PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_plaque_joueur tests/test_plaque_joueur.cpp src/render/vehicule_plaque_defs.cpp src/render/vehicule_plaque_geo.cpp src/render/vehicule_plaque_image.cpp src/game/roues.cpp)   # WFS-483 : plaque 3D du joueur
  target_compile_definitions(test_plaque_joueur PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_plaques_autres tests/test_plaques_autres.cpp src/render/vehicule_plaques_tirage.cpp src/render/vehicule_plaque_image.cpp src/game/profil.cpp)   # WFS-484 : plaques au hasard des autres voitures
  target_compile_definitions(test_plaques_autres PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_peinture2 tests/test_peinture2.cpp src/render/vehicule_peinture2.cpp)   # WFS-488 : couleur secondaire (toit, rétroviseurs)
  target_compile_definitions(test_peinture2 PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_camion_542 tests/test_camion_542.cpp src/game/poursuite.cpp src/game/track.cpp)   # WFS-542 : vrai camion de la Poursuite (mesures, file libre, retrait)
  target_compile_definitions(test_camion_542 PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_vehicule_lod tests/test_vehicule_lod.cpp)   # WFS-158 (RG-04) : 4 niveaux de détail des voitures
  target_compile_definitions(test_vehicule_lod PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_conducteurs tests/conducteurs_test.cpp)   # WFS-73 : conducteurs (pavillon mesuré, placement)
  add_executable(test_fond_fige tests/test_fond_fige.cpp)   # WFS-329 : fond figé des écrans hors course (ANO-178)
  add_executable(test_verre tests/test_verre.cpp)   # WFS-548 : dégradé de la marque, couleurs d'état, sur-titres gris (interface R19)
  add_executable(test_jauges tests/test_jauges.cpp)   # WFS-550 : cadrans, anneaux, segments et étapes des jauges (interface R19)
  add_executable(test_menu_parking tests/test_menu_parking.cpp src/ui/menu_parking_cadrage.cpp)   # WFS-552 : caméra rapprochée du menu (RG-04)
  add_executable(test_tableau_led tests/test_tableau_led.cpp src/ui/tableau_led.cpp src/ui/resultats_parking_calc.cpp)   # WFS-561 : tableau LED des résultats (police, mise en page, cadrage, reflet)
  add_executable(test_salon_digicode tests/test_salon_digicode.cpp src/ui/salon_digicode.cpp)   # WFS-558 : digicode du duel (RG-05, RG-06)
  add_executable(test_apparition_pietons tests/apparition_pietons_test.cpp)   # WFS-257 : apparition naturelle des personnes (ANO-130)
  add_executable(test_fidelite_routes tests/fidelite_routes.cpp src/render/ktx2.cpp src/render/route_revetements_defs.cpp src/render/route_mesures.cpp)   # WFS-205 : revêtements de route (M-01, M-02)
  target_compile_definitions(test_fidelite_routes PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(corriger_voitures tools/corriger_voitures.cpp src/game/roues.cpp)   # WFS-158 (ST-2) : échelle et roues d'après le référentiel
  target_compile_definitions(corriger_voitures PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(redresser_roues tools/redresser_roues.cpp src/game/roues.cpp)   # WFS-479 : roues braquées dans le modèle source remises droites
  target_compile_definitions(redresser_roues PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_compile_definitions(test_fidelite_soleil PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_compile_definitions(test_fidelite PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_archi_kit tests/archi_kit.cpp src/world/archi_kit.cpp)   # WFS-161 (ST-1) : kit d'architecture, M-01 et règles des ouvertures
  target_compile_definitions(test_archi_kit PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_decor_campagne tests/test_decor_campagne.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp)   # WFS-372 : objets agricoles de la Campagne (mesures ±1 %, budget, qualité)
  add_executable(test_muret_campagne tests/test_muret_campagne.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp src/game/chocs_declaration.cpp src/world/ville_quartiers.cpp src/world/zones.cpp src/world/giratoire.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-387 (RG-11) : la voiture s'arrête au parapet visible des épingles de la Campagne
  add_executable(test_decor_grandprix tests/test_decor_grandprix.cpp src/world/decor_grandprix_modeles.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp)   # WFS-373 : objets du Grand Prix (mesures ±1 %, budget, qualité)
  add_executable(test_portique_depart tests/test_portique_depart.cpp src/world/portique_depart_modele.cpp src/world/decor_grandprix_modeles.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp src/game/course.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-559 : portique de départ (mesures ±1 %, qualité, feux du décompte)
  target_link_libraries(test_portique_depart Threads::Threads)
  add_executable(test_portique_checkpoint tests/test_portique_checkpoint.cpp src/world/portique_checkpoint_modele.cpp src/world/portique_depart_modele.cpp src/world/decor_grandprix_modeles.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp)   # WFS-562 : portique de checkpoint (mesures ±1 %, qualité, budget, sans cyan)
  add_executable(test_decor_corniche tests/test_decor_corniche.cpp src/world/decor_corniche_modeles.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp)   # WFS-371 : objets de la plage de la Corniche (mesures ±1 %, budget, qualité)
  add_executable(test_marina_bateaux tests/test_marina_bateaux.cpp src/world/marina_bateaux.cpp)   # WFS-376 : bateaux de la marina (mesures RG-04 / RG-05, budget RG-10, aucune voile hissée)
  add_executable(test_eau tests/test_eau.cpp src/render/eau_rivage.cpp)   # WFS-380 : vagues de la Méditerranée (RG-01, RG-07), pierres du rivage (RG-09)
  target_compile_definitions(test_eau PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_mobilier_ville tests/test_mobilier_ville.cpp src/world/mobilier_ville.cpp)   # WFS-369 : mobilier urbain de la Ville (mesures, vide des grilles, aucune forme nue, faces)
  add_executable(test_archi_geo tests/archi_geo.cpp src/world/archi_kit.cpp src/world/archi_geo.cpp src/world/archi_details.cpp src/world/archi_ouvertures.cpp)   # WFS-161 (ST-1) : géométrie du kit (trous, sens des triangles, M-01, LOD) ; WFS-402 : ouvertures
  target_compile_definitions(test_archi_geo PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_tours_ville tests/test_tours_ville.cpp src/world/archi_kit.cpp src/world/archi_geo.cpp src/world/archi_details.cpp src/world/archi_ouvertures.cpp)   # WFS-571 (ANO-280) : tours en tronçons, toits équipés
  add_executable(test_archi_lieux tests/test_archi_lieux.cpp src/world/archi_lieux.cpp src/world/archi_kit.cpp src/world/archi_geo.cpp src/world/archi_details.cpp src/world/archi_ouvertures.cpp src/world/decor_campagne_eglise.cpp src/world/decor_campagne_modeles.cpp src/world/marina_bateaux.cpp)   # WFS-410 : façades percées des lieux hors kit, menuiseries réelles, arcs en plein cintre, église de la Campagne
  add_executable(test_fluidite_reference tests/test_fluidite_reference.cpp)   # WFS-293 (RG-10) : l'indicateur à 10-20 img/s voit les sauts
  add_executable(test_fidelite_lumiere_precalcule tests/fidelite_lumiere_precalcule.cpp src/render/eclairage_precalcule.cpp src/core/jobs.cpp)   # WFS-269 : occlusion du décor fixe précalculée
  target_link_libraries(test_fidelite_lumiere_precalcule Threads::Threads)
  add_executable(test_nuit_qualite tests/test_nuit_qualite.cpp)   # WFS-421 : plus de disque au sol des lampadaires, tête gardée
  target_compile_definitions(test_nuit_qualite PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_eclairement_voiture tests/test_eclairement_voiture.cpp)   # WFS-423 : éclairement autour des voitures (CPU)
  target_compile_definitions(test_eclairement_voiture PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_tuiles_lumieres tests/test_tuiles_lumieres.cpp)   # WFS-613 : lumières de nuit par tuile d'écran, aucune lumière à portée perdue
  target_compile_definitions(test_tuiles_lumieres PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_familles_pipeline tests/test_familles_pipeline.cpp)   # moteur 40 img/s : shader de scène par famille d'objets
  target_compile_definitions(test_familles_pipeline PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_halo_reduit tests/test_halo_reduit.cpp)   # WFS-612 : halo de la passe finale à demi-définition, même halo
  target_compile_definitions(test_halo_reduit PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_agrandissement_net tests/test_agrandissement_net.cpp)   # WFS-615 : agrandissement net de la scène (Catmull-Rom borné)
  target_compile_definitions(test_agrandissement_net PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_post_wfs214 tests/post_wfs214.cpp src/game/roues.cpp)   # WFS-214 : tramage du ciel (RG-01), vision de nuit loin des lumières (RG-05)
  target_compile_definitions(test_post_wfs214 PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_fidelite_lumiere tests/fidelite_lumiere.cpp)   # WFS-151 (ST-1) : photométrie, exposition, ciel, IBL
  target_compile_definitions(test_fidelite_lumiere PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_fidelite_lumiere_ombres tests/fidelite_lumiere_ombres.cpp)   # WFS-227 : cascades d'ombre, M-01, M-02
  target_compile_definitions(test_fidelite_lumiere_ombres PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_pluie tests/test_pluie.cpp src/render/vehicule_cockpit_defs.cpp)   # WFS-334 : pluie sous un toit, vue Cockpit, gouttes inclinées par la vitesse
  add_executable(test_ville_lieux tests/test_ville_lieux.cpp src/world/ville_quartiers.cpp src/world/zones.cpp src/game/track.cpp)   # WFS-137 : lieux de la Ville au tracé 2
  add_executable(test_ville_sol tests/test_ville_sol.cpp src/world/ville_quartiers.cpp src/world/zones.cpp src/game/track.cpp)   # WFS-305 : sol fermé côté intérieur des courbes serrées (ANO-171)
  add_executable(test_trace tests/test_trace.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-136
  add_executable(test_aide_direction tests/test_aide_direction.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-217 : aide à la direction
  add_executable(test_conduite tests/test_conduite.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-241 : banc de conduite sans GPU (fiches, 6 virages, RG-07, déterminisme)
  add_executable(test_evol_glissiere tests/test_evol_glissiere.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # Évol (ANO-318) : pas de crabe contre la glissière
  target_link_libraries(test_evol_glissiere Threads::Threads)
  add_executable(test_evol_ciel_nuit tests/test_evol_ciel_nuit.cpp)   # Évol (ANO-308) : voile lumineux du ciel de nuit des villes
  target_compile_definitions(test_evol_ciel_nuit PRIVATE WFS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(test_evol_sonde_ciel tests/test_evol_sonde_ciel.cpp)   # Évol (ANO-311) : sonde du ciel refaite seulement sur un vrai changement
  add_executable(test_evol_baisse tests/test_evol_baisse.cpp)   # Évol (ANO-310) : le moteur s'efface sous un choc
  add_executable(test_sons_conduite tests/test_sons_conduite.cpp src/audio/engine_synth.cpp)   # WFS-255 : sons et vibrations liés aux forces
  add_executable(test_audio_lieux tests/test_audio_lieux.cpp src/audio/ambiance_lieux.cpp src/game/track.cpp src/game/player.cpp)   # WFS-261 : son des lieux
  add_executable(test_audio_voitures tests/test_audio_voitures.cpp src/audio/voitures_sons.cpp src/audio/ambiance_lieux.cpp src/audio/engine_synth.cpp src/game/track.cpp src/game/player.cpp)   # WFS-272 : son des autres voitures
  add_executable(test_audio_parois tests/test_audio_parois.cpp src/audio/parois_sons.cpp src/audio/ambiance_lieux.cpp src/game/track.cpp src/game/player.cpp)   # WFS-275 : écho des murs, sons masqués
  add_executable(test_audio_pluie tests/test_audio_pluie.cpp src/audio/pluie_sons.cpp src/audio/engine_synth.cpp src/game/track.cpp src/game/player.cpp)   # WFS-288 : son de la pluie
  add_executable(test_audio_chocs tests/test_audio_chocs.cpp src/audio/chocs_sons.cpp src/audio/voitures_sons.cpp src/audio/ambiance_lieux.cpp src/audio/engine_synth.cpp src/game/track.cpp src/game/player.cpp)   # WFS-298 : son des chocs
  add_executable(test_chocs tests/test_chocs.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-256 : chocs avec le décor (poteau, mur, test continu)
  add_executable(test_virages_fleches tests/test_virages_fleches.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-295 : rayon juste partout, épingles aux flèches, réponse après un choc
  add_executable(test_direction_anneau tests/test_direction_anneau.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-316 : volant tenu, anneau et virages serrés à 20 et 60 img/s
  add_executable(test_direction_vitesse tests/test_direction_vitesse.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-258 (point 3) : direction moins vive au-dessus de 100 km/h
  add_executable(test_aide_ralentit tests/test_aide_ralentit.cpp src/game/course5.cpp src/game/duel.cpp src/game/traffic.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/core/jobs.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)
  target_link_libraries(test_aide_ralentit Threads::Threads)   # WFS-258 : aide activée, la voiture ralentit à temps (1er virage du GP à 228 km/h, tours des 4 cartes)
  add_executable(test_evol_adherence tests/test_evol_adherence.cpp src/game/course5.cpp src/game/duel.cpp src/game/traffic.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/core/jobs.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)
  target_link_libraries(test_evol_adherence Threads::Threads)   # Évol : adhérence réaliste (≈ 1 g) de la conduite du jeu
  add_executable(test_chocs_cartes tests/test_chocs_cartes.cpp src/game/chocs_declaration.cpp src/world/ville_quartiers.cpp src/world/zones.cpp src/world/giratoire.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-256 : obstacles de la Ville et des îlots, aucun mur invisible
  add_executable(test_enseignes_retirees tests/test_enseignes_retirees.cpp src/game/chocs_declaration.cpp src/world/ville_quartiers.cpp src/world/zones.cpp src/world/giratoire.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-590 (RG-01) : caissons sur mâts retirés, aucun obstacle invisible
  add_executable(test_pilote_file tests/test_pilote_file.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp)   # WFS-339 : pilote des bancs, changement de file sans sortir de la chaussée
  add_executable(test_chocs_voitures tests/test_chocs_voitures.cpp src/game/duel.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/game/traffic.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-256 : jamais deux voitures l'une dans l'autre
  target_link_libraries(test_chocs_voitures Threads::Threads)
  add_executable(test_trafic_chocs541 tests/test_trafic_chocs541.cpp src/game/traffic.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-541 : trafic de la Poursuite après les chocs
  target_link_libraries(test_trafic_chocs541 Threads::Threads)
  add_executable(test_penetration_voitures tests/test_penetration_voitures.cpp src/game/duel.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/game/traffic.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-333 : aucune voiture dans celle du joueur
  target_link_libraries(test_penetration_voitures Threads::Threads)
  add_executable(test_police_461 tests/test_police_461.cpp src/game/poursuite.cpp src/game/duel.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/game/traffic.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-461 : police plafonnée à sa fiche, contacts sans glisse
  target_link_libraries(test_police_461 Threads::Threads)
  add_executable(test_police_540 tests/test_police_540.cpp src/game/poursuite.cpp src/game/duel.cpp src/game/reseau_udp.cpp src/game/reseau_peerjs.cpp src/game/binarypack.cpp src/game/traffic.cpp src/game/trace_cartes.cpp src/game/track.cpp src/game/player.cpp src/core/jobs.cpp)   # WFS-540 : police = vraie voiture, arrestation, plus de « R » sans frein
  target_link_libraries(test_police_540 Threads::Threads)
  add_executable(test_rien_sur_chaussee tests/test_rien_sur_chaussee.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-212 : rien sur la chaussée (rond-point, épingles)
  add_executable(test_hud_lisible tests/test_hud_lisible.cpp)   # WFS-245 : textes du HUD lisibles (tailles, surfaces, contrastes)
  add_executable(test_hud_boutons tests/test_hud_boutons.cpp)   # WFS-429 : boutons Menu et Caméra à côté du score, +5 %, sans recouvrement ; WFS-549 : × 1,5
  add_executable(test_boutons tests/test_boutons.cpp)   # WFS-549 : contour arrondi des boutons R19
  add_executable(test_icones_r19 tests/test_icones_r19.cpp)   # WFS-551 : goutte, masques du pistolet, part du cadenas-jauge
  add_executable(test_bandeau_gps tests/test_bandeau_gps.cpp)   # WFS-245 (RG-09) : textes du bandeau de la carte GPS (tailles, place, toutes les consignes et rues)
  add_executable(test_lots_decor tests/lots_decor_test.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-268 : passage d'un tour au suivant (décor préparé au chargement)
  add_executable(test_navigation tests/test_navigation.cpp src/game/trace_cartes.cpp src/game/duel.cpp src/game/traffic.cpp src/game/track.cpp src/game/player.cpp src/game/sauvegarde.cpp src/game/personnalisation.cpp src/game/boutique.cpp src/game/profil.cpp src/core/jobs.cpp)   # WFS-234 : carte de navigation (prochain virage, distance)
  add_executable(test_memoire tests/test_memoire.cpp)   # WFS-297 : compteurs de mémoire et de chargement
  add_executable(test_repli_memoire tests/test_repli_memoire.cpp)   # WFS-418 : voie de repli de la mémoire graphique (en-tête vk.h seul)
  target_include_directories(test_repli_memoire PRIVATE ${Vulkan_INCLUDE_DIRS})
  add_executable(test_brume tests/test_brume.cpp)   # WFS-381 : brume au loin (contraste à 200 m, 1 km, 5 km ; hauteur ; réglage par carte)
  # WFS-136 (accroche) : tout test qui lie track.cpp lie aussi le tracé 2 (trace::construire, sans dépendance au moteur)
  get_property(cibles_wfs DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(cible IN LISTS cibles_wfs)
    get_target_property(sources_cible ${cible} SOURCES)
    if(sources_cible MATCHES "src/game/track.cpp" AND NOT sources_cible MATCHES "trace_cartes")
      target_sources(${cible} PRIVATE src/game/trace_cartes.cpp)
    endif()
  endforeach()
endif()
