// WaForSpeed — Évol, WFS-601 (ANO-319) : banc WFS_BANC=evol-voiture : « la voiture de la course est celle du garage ».
// Parcours réel du joueur, par de vrais touchers (comme garage_skin_banc.cpp), avec une vraie sauvegarde (fichier du banc, effacé) :
//   partie lancée sur la Corniche (carte « plage ») → garage → onglet « Skins » → skin touchée (aperçu posé sur la voiture du garage) → « Choisir »
//   → écran Terrain (Corniche déjà chargée : pas de reconstruction, le chemin de la vidéo de l'utilisateur) → « Rouler » → course.
// 1. 4 voitures en images (GT5 Camouflage sur vert, comme la vidéo ; 208 Rallye sur rouge ; Golf Drift Tokyo sur blanc ; M4 jaune sans
//    skin) : garage, puis course de dos (poursuite), de 3/4 arrière et gros plan de la lunette (caméra de vitrine) ; GT5 de nuit aussi ;
// 2. les 17 voitures (RG-04 de WFS-601) : même parcours, contrôle chiffré (skin posée sur la voiture de la course = skin choisie).
// Captures evol-voiture-*.png ; chaque contrôle au journal (« evol-voiture (WFS-601) : OK / ÉCART ») ; rend le nombre d'écarts.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../core/log.h"
#include "../core/platform.h"
#include "../game/cars.h"
#include "../game/game.h"
#include "../game/sauvegarde.h"
#include "../render/renderer.h"
#include "../render/vehicule_skin.h"
#include "ecrans/terrain.h"
#include "garage.h"
#include "garage_commun.h"
#include "garage_skin.h"
#include "langue.h"
#include "text.h"

namespace wfs::ecrans {
using namespace garage;

int benchEvolVoiture(Game& g, Renderer& r, const std::string& out) {
    ui::chargerPolice(r);
    ui::langue::choisir(ui::langue::Choix::Francais);
    int ecarts = 0;
    auto verifier = [&](bool ok, const std::string& quoi) { WFS_LOG("evol-voiture (WFS-601) : %s : %s", ok ? "OK" : "ÉCART", quoi.c_str()); if (!ok) ecarts++; };
    const std::string chemin = out + "/evol-voiture-sauvegarde-banc.txt";
    std::remove(chemin.c_str());
    Sauvegarde& s = sauvegarde();
    s.charger(chemin);
    double t = 5000;
    auto image = [&]() { g.update(1.0 / 60); t += 1.0 / 60; g.render(t); };
    auto images = [&](int n) { for (int i = 0; i < n; i++) image(); };
    auto etatSkin = [&]() { const vehicule_skin::Etat e = vehicule_skin::etat(); return e.voiture + "/" + (e.id.empty() ? "aucune" : e.id); };
    auto capture = [&](const std::string& nom, const char* quoi) {
        g.render(t); g.render(t + 0.01); r.capturePng(out + "/evol-voiture-" + nom + ".png");
        WFS_LOG("capture evol-voiture-%s : %s (skin posée %s)", nom.c_str(), quoi, etatSkin().c_str());
    };
    int doigt = 70;
    auto toucher = [&](float x, float y) { const int id = doigt++; g.onTouch({id, x, y, true}); image(); g.onTouch({id, x, y, false}); images(3); };
    auto toucherZone = [&](Zone z) { if (z.w > 0) toucher(z.x + z.w / 2, z.y + z.h / 2); return z.w > 0; };
    auto bouton = [&](const char* nom) { float x, y; if (!garageBouton(nom, x, y)) return false; toucher(x, y); images(4); return true; };
    auto ordre = [](const char* id) { for (int o = 1; o < SkinGarage::NB; o++) if (std::strcmp(BOUTIQUE_SKINS_IDS[SkinGarage::catalogue(o)], id) == 0) return o; return 0; };
    auto montrer = [&](const char* id) {   // bouton de la skin, amené par les chevrons si la rangée défile
        const int o = !*id ? 0 : ordre(id);
        for (int i = 0; i < 6 && g_z.skins[o].w <= 0 && g_z.chevronsSkin[0].w > 0; i++) toucherZone(g_z.chevronsSkin[0]);
        for (int i = 0; i < 6 && g_z.skins[o].w <= 0 && g_z.chevronsSkin[1].w > 0; i++) toucherZone(g_z.chevronsSkin[1]);
        if (!toucherZone(g_z.skins[o])) { WFS_ERR("evol-voiture : bouton de skin %s introuvable", *id ? id : "aucune"); return false; }
        images(8);
        return true;
    };
    // la texture d'habillage posée habille-t-elle la voiture de la COURSE (et c'est bien la skin voulue) ?
    auto skinCourse = [&](const char* car, const char* skin) {
        const vehicule_skin::Etat e = vehicule_skin::etat();
        if (!*skin) return e.skin == vehicule_skin::AUCUNE;
        return e.voiture == car && e.id == skin && e.textures == 1;
    };
    // possession : voiture, skin et peinture (comme après un achat), choix gardés dans la sauvegarde
    auto posseder = [&](const char* car, const char* skin, const char* peinture) {
        s.voituresPossedees.insert(car);
        if (*skin) { s.possede[car].insert(skin); s.skin[car] = skin; } else s.skin.erase(car);
        s.paint[car] = peinture; s.car = car; s.map = "plage";
    };
    // parcours garage → « Choisir » → Terrain → « Rouler » ; garage ouvert sur la voiture de la partie
    auto parcours = [&](const char* car, const char* skin, const std::string& nom, bool photos) {
        g.allerA(Ecran::Garage); images(45);
        choisirOnglet(ONGLET_VOITURE); images(2);
        for (int i = 0; i < CAR_COUNT && garageVoitureAffichee() && std::strcmp(garageVoitureAffichee(), car) != 0; i++) { bouton("suivant"); images(45); }
        verifier(garageVoitureAffichee() && std::strcmp(garageVoitureAffichee(), car) == 0, nom + " : garage sur la voiture");
        choisirOnglet(ONGLET_SKINS); images(2);
        if (*skin) montrer(skin);
        images(30);
        if (photos) capture(nom + "-1-garage", "garage : la voiture choisie (skin en aperçu, peinture de la sauvegarde)");
        float x, y;
        if (!bouton("choisir")) { verifier(false, nom + " : bouton « Choisir »"); return; }
        images(20);
        { const char* m = std::getenv("WFS_MOMENT"); choisirCarte("plage", m && std::strcmp(m, "nuit") == 0); }   // carte et moment de la partie : pas de reconstruction
        images(2); g.render(t);
        if (centreRouler(x, y)) toucher(x, y); else verifier(false, nom + " : « Rouler » absent");
        for (int i = 0; i < 120 && g.ecran() != Ecran::Course; i++) image();
        verifier(g.ecran() == Ecran::Course, nom + " : en course");
        if (g.ecran() != Ecran::Course) { g.allerA(Ecran::Course); images(10); }   // reprise après un écart (la suite reste contrôlée)
        g.setAutopilot(true); g.camMode = 0; images(240);
        verifier(skinCourse(car, skin), nom + " : skin de la course = skin du garage (" + std::string(*skin ? skin : "aucune") + "), posée : " + etatSkin());
        if (!photos) { g.setAutopilot(false); return; }
        capture(nom + "-2-course-dos", "course, caméra de poursuite");
        g.setAutopilot(false); images(90);   // voiture arrêtée pour les vues de près
        const Game::Vue v = g.calculerVue(t);
        const float arriere = std::atan2(-v.fwd.x, -v.fwd.z);   // caméra de vitrine : angle 0 = derrière la voiture
        g.camMode = 2; g.orbitRecul = 6.0f; g.orbitHauteur = 2.0f; g.orbit = arriere + 0.75f; images(3);
        capture(nom + "-3-course-34", "course, 3/4 arrière (caméra de vitrine)");
        g.orbitRecul = 3.4f; g.orbitHauteur = 2.4f; g.orbit = arriere + 0.25f; images(3);
        capture(nom + "-4-course-lunette", "course, gros plan de la lunette arrière et des vitres");
        g.orbitRecul = 5.0f; g.orbitHauteur = 1.5f; g.orbit = arriere + 1.57f; images(3);
        capture(nom + "-5-course-cote", "course, de côté (vitres latérales)");
        g.camMode = 0; g.orbitRecul = 6.5f; g.orbitHauteur = 1.7f; images(3);
    };

    struct Cas { const char* car; const char* skin; const char* peinture; const char* moment; };
    const Cas PHOTOS[] = {{"mustang", "camouflage", "vert", "jour"}, {"mustang", "camouflage", "vert", "nuit"},
                          {"p208", "rallye", "rouge", "jour"}, {"golf", "drifttokyo", "blanc", "jour"}, {"m4", "", "jaune", "jour"}};
    const bool rapide = std::getenv("WFS_EVOL_VOITURE_RAPIDE") != nullptr;   // essai local : GT5 de jour seulement
    for (const Cas& c : PHOTOS) {
        if ((rapide && &c != &PHOTOS[0]) || std::getenv("WFS_EVOL_VOITURE_17")) break;   // WFS_EVOL_VOITURE_17 : contrôle des 17 voitures seul
        posseder(c.car, c.skin, c.peinture); s.tod = c.moment;
        setenv("WFS_MOMENT", c.moment, 1);
        if (!g.init(r, c.car, "plage")) { verifier(false, std::string("chargement ") + c.car); continue; }
        g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 30; i++) g.update(1.0 / 60);
        g.allerA(Ecran::Course); images(10);
        parcours(c.car, c.skin, std::string(c.car) + "-" + (*c.skin ? c.skin : c.peinture) + "-" + c.moment, true);
        g.shutdown();
    }
    // 2. les 17 voitures : une partie, le même parcours pour chacune (skin quand la voiture en a, sinon aucune)
    setenv("WFS_MOMENT", "jour", 1); s.tod = "jour";
    posseder(CARS[0].id, "", "blanc");
    if (rapide || std::getenv("WFS_EVOL_VOITURE_SANS17")) {} else if (g.init(r, CARS[0].id, "plage")) {
        g.allerA(Ecran::Course); images(10);
        const VoituresPermises& vp = voituresPermises();   // les 17 voitures du garage (sans les voitures retirées, WFS-404)
        verifier(vp.n == 17, std::to_string(vp.n) + " voitures permises (17 attendues)");
        for (int p = 0; p < vp.n; p++) {
            const char* car = CARS[vp.idx[p]].id;
            std::string fichier = std::string("cars/skins/") + car + "-camouflage.etc2.ktx2";
            std::vector<uint8_t> octets;
            const char* skin = readAsset(fichier, octets) ? "camouflage" : "";
            posseder(car, skin, "rouge");
            parcours(car, skin, std::string("toutes-") + car, false);
        }
        g.shutdown();
    } else verifier(false, "chargement (17 voitures)");
    unsetenv("WFS_MOMENT");
    ui::langue::choisir(ui::langue::Choix::Automatique);
    s.attendre(); s.desactiver(); std::remove(chemin.c_str());
    WFS_LOG("evol-voiture (WFS-601) : %d écart(s)", ecarts);
    return ecarts;
}

} // namespace wfs::ecrans
