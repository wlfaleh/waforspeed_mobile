// WaForSpeed — carte Corniche (plage), ticket WFS-14, épic E2.
// Port du décor « beach » de js/world/decor.js et de l'ambiance envFor (js/world/maps.js) :
//   - bas-côtés par zone (GROUND.beach) : côté mer promenade, sable, sable mouillé (corniche, village), quai (marina),
//     rochers (côte rocheuse) ; côté terre dunes puis collines ; au-delà, l'océan (plan d'eau #1e7fa8 de jour) ;
//   - palmiers (vegPalm, src/world/vegetation.cpp) des deux côtés, parasols et transats sur le sable ;
//   - ambiance de la plage : brouillard 950 m de jour (#cfe3f0), nuit #141428 à 640 m (WFS_MOMENT=nuit au banc d'essai).
// Couleurs unies (sol, parasols, mâts, transats, gaines, noix) : une seule palette (texture 32 × 1) → 1 maillage par
// morceau ; avec l'océan, le stipe et les palmes : 5 appels de dessin par morceau (≤ 300 au total, journal du banc).
// Placement des objets généré par la graine de la carte (mulberry32(seed · 31 + 7)), avec les pas du jeu web.
// WFS-139 : décor posé sur les sections du tracé 2 (WFS-136) : falaise de la montée (paroi de roche côté montagne, glissière
// et chute de la falaise côté mer ; WFS-379 : les lacets et leurs terrasses entre deux branches sont retirés), tunnel taillé dans la roche (voûte brute,
// éclairage sodium renforcé à l'entrée), rond-point de la station (îlot, palmiers, ancre géante), feu tricolore et rue
// transversale du front de mer ; mer à altitude fixe ; rien sur la chaussée ni sur une autre branche de la route.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>   // WFS-426 : instance de cuisson (plage::poserVillasKit)
#include <string>
#include <unordered_map>
#include <vector>
#include "archi_carte.h"   // WFS-161 (accroche) : villas du kit d'architecture
#include "plage_villas.h"   // WFS-426 : villas posées pour la cuisson du paquet
#include "sols.h"           // WFS-383 : sols des cartes (pente, couleurs mesurées)
#include "bouchons_sol.h"   // WFS-212 / WFS-283 : disques de sol au centre des virages serrés
#include "../../third_party/stb/stb_image.h"
#include "../core/jobs.h"
#include "../core/log.h"
#include "../core/platform.h"
#include "../core/system.h"
#include "../game/game.h"
#include "../game/player.h"
#include "../game/trace_cartes.h"
#include "../game/track.h"
#include "../game/chocs_decor.h"   // WFS-256 (accroche)
#include "../render/eclairage.h"
#include "../render/eclairage_unites.h"   // WFS-410 : lampe de la pièce de nuit des vitres
#include "giratoire.h"   // WFS-248 : giratoire reconstruit
#include "marina_bateaux.h"   // WFS-376 : bateaux et pontons de la marina, modélisés
#include "decor_corniche_modeles.h"   // WFS-371 : objets de la plage modélisés (parasols, transats, bar, poste, glissière, scène…)
#include "../game/camera_vue.h"   // WFS-376 : vues Cockpit et Poursuite du banc de la marina
#include "../ui/ecrans/reglages.h"   // WFS-376 : qualité Basse du banc de la marina
#include "../render/lots_decor.h"   // WFS-268
#include "../render/renderer.h"
#include "../render/route_revetements.h"   // WFS-205 (accroche E9)
#include "enseignes.h"   // WFS-180 : vie::Baigneur (danseurs et joueurs pour les piétons), vie::hauteurSable
#include "vegetation.h"
#include "zones.h"
#include "../audio/ambiance_lieux.h"   // WFS-261 (accroche) : rivage déclaré au son des lieux
#include "../audio/parois_sons.h"      // WFS-275 (accroche) : falaise et villas (écho)
#include "../game/camera_vue.h"   // WFS-379 : banc de la montée (vues Proche et Capot, lecture seule)
#include "../game/course5.h"       // WFS-379 : banc de la montée (mode Checkpoint : mini-carte et guidage)
#include "../game/course_system.h"  // WFS-379 : banc de la montée (règles de course du banc : HUD de course)
#include "../ui/text.h"           // WFS-379 : banc de la montée (police du HUD)
#include "../render/eau_parametres.h"   // WFS-380 : vraie eau (vagues, profondeur, écume, sillages)
#include "../render/eau_rivage.h"   // WFS-380 (RG-09) : rochers et galets du rivage
#include "../render/eau_banc.h"   // WFS-380 : caméra du banc de l'eau
#include "../render/atmosphere_physique.h"   // WFS-380 : banc de la mer (couleur du soleil bas)
#include "archi_lieux.h"   // WFS-410 : façades percées des lieux, menuiseries réelles de WFS-402

namespace wfs {

// ---------------------------------------------------------------- WFS-180 : lieux de la plage (fêtes, jeux)
// Partagés avec les piétons (foule qui danse, joueurs de beach-volley) et les serviettes (pas posées dessus).
namespace plage {
struct Lieu { int64_t seg; bool fete; };   // centre du lieu (segment, sur un tour) ; côté mer, sur le sable
struct Lieux { std::vector<Lieu> lieux; std::vector<vie::Baigneur> gens; bool fait = false; };
constexpr float FETE_LAT = (float)RW + 21;   // centre de la piste de danse (sable : RW + 5 à RW + 38)
constexpr float SCENE_LAT = (float)RW + 30;  // scène de 10 × 5 m, face à la route
constexpr float VOLLEY_LAT = (float)RW + 22; // terrain de 16 × 8 m (FIVB), long côté le long de la route
// WFS-181 : établissements du front de mer (type, segment du centre sur un tour, côté, longueur le long de la route en m)
enum TypeEtab { E_BAR, E_CAFE, E_CASINO, E_GALERIE, E_SCOOTERS, E_NB };
struct Etab { int type; int64_t seg; int side; float longueur; int variante; };
constexpr float ETAB_L[E_NB] = {14.f, 12.f, 44.f, 30.f, 10.f};
constexpr float BAR_LAT = (float)RW + 11;    // centre du plancher de la paillote (sable de RW + 5 à RW + 38)
constexpr float FACADE_LAT = (float)RW + 8;  // façade des bâtiments côté terre (trottoir jusqu'à RW + 4, terrasse devant)
constexpr float DAUPHIN_P = 11.f, DAUPHIN_T = 1.1f;   // un saut toutes les 11 s, 1,1 s en l'air
// segment de plage de sable, loin des virages serrés, de la falaise, du tunnel et des places (RG-C1)
static bool plageLibre(Track& t, const MapDef& map, int64_t len, int64_t n) {
    const char* z = zoneId(map, n, len);
    if (std::strcmp(z, "corniche") && std::strcmp(z, "village")) return false;
    const trace::Section* s = trace::sectionA(t, (double)(((n % len) + len) % len) * SEG);
    if (s && (t.pose(n).y > 1 || s->type == trace::Type::Tunnel ||   // WFS-379 : plus de lacets (montée : route au-dessus d'1 m)
              s->type == trace::Type::RondPoint || s->type == trace::Type::Feux)) return false;
    return trace::rayonInterieur(t, (double)n * SEG).droite > 150;   // côté mer : pas l'intérieur d'une courbe serrée
}
const Lieux& lieux(const MapDef& map, int64_t len) {
    static std::map<std::pair<uint32_t, int64_t>, Lieux> cache;
    Lieux& L = cache[{map.seed, len}];
    if (L.fait || std::strcmp(map.id, "plage")) return L;
    L.fait = true;
    Track t; t.build(map, trace::versionCarte(map.id));
    if ((int64_t)t.segmentCount() != len) return L;
    // lieux de 60 m (±25 segments) entièrement libres, espacés d'au moins 250 m : fête, jeux, fête, jeux, fête
    int nf = 0, nj = 0;
    for (int64_t n = 40; n < len - 40 && nf + nj < 5; n++) {
        bool ok = true;
        for (int64_t k = n - 25; k <= n + 25 && ok; k += 5) ok = plageLibre(t, map, len, k);
        if (!ok) continue;
        const bool fete = (nf + nj) % 2 == 0 ? nf < 3 : nj >= 2;
        L.lieux.push_back({n, fete}); (fete ? nf : nj)++;
        n += 210;
    }
    // foule (12 danseurs devant la scène, tournés vers elle) et joueurs (2 contre 2) ; Mulberry32 : mêmes places à chaque fois
    Mulberry32 D(map.seed * 31 + 37);
    for (const Lieu& l : L.lieux) {
        if (l.fete) for (int k = 0; k < 12; k++)
            L.gens.push_back({(double)l.seg + ((k % 6) - 2.5) * 1.6 / SEG_M + (D.next() - 0.5) * 0.6 / SEG_M,
                              FETE_LAT - 3 + (k / 6) * 2.2f + (float)D.next() * 1.2f, 1.5708f + ((float)D.next() - 0.5f) * 0.8f});
        else for (int k = 0; k < 4; k++)   // une équipe de chaque côté du filet (à ±4 m le long de la route)
            L.gens.push_back({(double)l.seg + (k < 2 ? -4.0 : 4.0) / SEG_M, VOLLEY_LAT + (k % 2 ? 2.f : -2.f), k < 2 ? 0.f : 3.1416f});
    }
    WFS_LOG("Plage (WFS-180) : %d fête(s), %d terrain(s) de jeux, %zu personnes", nf, nj, L.gens.size());
    return L;
}
// danseurs et joueurs : lus par les piétons (pietons.cpp)
const std::vector<vie::Baigneur>& gens(const MapDef& map, int64_t len) { return lieux(map, len).gens; }
// ---------------------------------------------------------------- WFS-181 : établissements du front de mer (RG-05)
// bars de plage en paillote (côté mer, sur le sable), casino de station, cafés à terrasse, galerie vitrée et location de
// scooters (côté terre, façade à RW + 8 m) : posés sur les sections plates du front de mer, loin des virages serrés, des
// places et du feu, et jamais dans les 60 m qui précèdent l'un d'eux (RG-C1). Banc d'essai : WFS_PLAGE_AVANT=1 les retire
// (captures « avant » de la preuve, RG-C5).
static bool sansEtabs() { const char* e = std::getenv("WFS_PLAGE_AVANT"); return e && *e == '1'; }
static bool serre(const trace::Section* s) {
    return s && (s->type == trace::Type::Epingle || s->type == trace::Type::RondPoint ||   // WFS-379 : plus de lacets
                 s->type == trace::Type::Chicane || s->type == trace::Type::Feux || s->type == trace::Type::Tunnel ||
                 (s->type == trace::Type::Virage && s->rayon <= 100));
}
static int64_t ecart(int64_t a, int64_t b, int64_t len) { int64_t d = ((a - b) % len + len) % len; return d > len / 2 ? len - d : d; }
static bool feteA(const MapDef& map, int64_t len, int64_t n, int64_t marge) {
    for (const Lieu& l : lieux(map, len).lieux) if (ecart(n, l.seg, len) < marge) return true;
    return false;
}
// segment n libre pour un établissement du côté side : front de mer plat (corniche, village), aucune section serrée ni feu
// sous lui ou dans les 60 m qui suivent, pas l'intérieur d'une courbe de moins de 150 m de rayon
static bool etabLibre(Track& t, const MapDef& map, int64_t len, int64_t n, int side) {
    const int64_t m = ((n % len) + len) % len;
    const char* z = zoneId(map, m, len);
    if (std::strcmp(z, "corniche") && std::strcmp(z, "village")) return false;
    if (t.pose(m).y > 1) return false;
    for (int64_t k = 0; k <= 50; k += 5) if (serre(trace::sectionA(t, (double)((m + k) % len) * SEG))) return false;
    const trace::Rayon ri = trace::rayonInterieur(t, (double)m * SEG);
    return (side > 0 ? ri.droite : ri.gauche) > 150;
}
int64_t demiEtab(const Etab& e) { return (int64_t)std::ceil((e.longueur / 2 + 6) / SEG_M); }
const std::vector<Etab>& etablissements(const MapDef& map, int64_t len) {
    static std::map<std::pair<uint32_t, int64_t>, std::pair<bool, std::vector<Etab>>> cache;
    auto& [fait, E] = cache[{map.seed, len}];
    if (fait || std::strcmp(map.id, "plage")) return E;
    fait = true;
    Track t; t.build(map, trace::versionCarte(map.id));
    if ((int64_t)t.segmentCount() != len) return E;
    // ordre le long de la route : bar, café, casino, bar, galerie, café, scooters, bar ; 45 m au moins entre deux
    static const int ORDRE[] = {E_BAR, E_CAFE, E_CASINO, E_BAR, E_GALERIE, E_CAFE, E_SCOOTERS, E_BAR};
    Mulberry32 D(map.seed * 31 + 43);
    size_t i = 0;
    for (int64_t n = 60; n < len - 60 && i < std::size(ORDRE); n++) {
        const int ty = ORDRE[i], side = ty == E_BAR ? 1 : -1;
        const Etab e{ty, n, side, ETAB_L[ty], (int)(D.next() * 4)};
        const int64_t w = demiEtab(e);
        bool ok = !(side > 0 && feteA(map, len, n, w + 30));   // bars : ni sur une fête ni sur les jeux (WFS-180)
        for (int64_t k = n - w; k <= n + w && ok; k += 2) ok = etabLibre(t, map, len, k, side);
        if (!ok) continue;
        E.push_back(e); i++;
        n += 2 * w + (int64_t)(45 / SEG_M);
    }
    WFS_LOG("Plage (WFS-181) : %zu établissements du front de mer (bars, café, casino, galerie, scooters)", E.size());
    return E;
}
// segment occupé par une fête, des jeux (± 36 m) ou un bar de plage : ni serviette, ni parasol, ni objet côté mer
bool occupe(const MapDef& map, int64_t len, int64_t n) {
    if (feteA(map, len, n, 30)) return true;
    if (!sansEtabs()) for (const Etab& e : etablissements(map, len)) if (e.type == E_BAR && ecart(n, e.seg, len) < demiEtab(e) + 5) return true;
    return false;
}
} // namespace plage

namespace {

// WFS-383 (avis agent 3D) : albédo linéaire des aiguilles du pin d'Alep, appliqué à la case 3 de l'atlas des feuilles (vert saturé, moyenne
// sRGB 83 / 131 / 48) pour viser le gris-vert clair mesuré d'une couronne de pin d'Alep au soleil (#5E6A48 à #6F7A55, ≈ 0,13 / 0,17 / 0,08
// linéaire) avec la teinte moyenne des sommets (≈ 0,75) : chaque canal ramené à part (le bleu remonte, le vert baisse)
const vec3 ALEP_AIGUILLES = {4.6f, 2.25f, 6.4f};
constexpr float STIPE_K = 1.5f, STIPE_E = 0.8f;   // ANO-13 : gain d'albédo et part propre (émissive) du stipe, de jour
// P_NEON : boules des lampadaires (WFS-81) ; WFS-139 : P_ROC roche (texture), P_ACIER glissières, P_SODIUM luminaires du
// tunnel, P_ROUTE chaussée de la rue transversale du carrefour, P_VOUTE roche de la voûte (lumière du ciel masquée) ;
// WFS-180 : P_GUIRL ampoules des guirlandes, P_FILET filet de beach-volley (transparent)
enum Part { P_UNI, P_OCEAN, P_STIPE, P_PALME, P_SECHE, P_NEON, P_ROC, P_ACIER, P_SODIUM, P_ROUTE, P_VOUTE, P_GUIRL, P_FILET,
           // WFS-181 : chaume, bois, vitrages (3000 K, 4000 K la nuit), néon du casino, textes des enseignes (3 couleurs)
           P_PAILLE, P_BOIS, P_VITRINE, P_VITRINE_F, P_NEONR, P_TXT_CHAUD, P_TXT_ROSE, P_TXT_FROID,
           P_TROTTOIR, P_GIR,   // WFS-248 : trottoirs de Game redessinés ici (coupés au giratoire), asphalte de l'anneau
           P_RIVAGE,            // WFS-380 (RG-09) : blocs et galets du rivage (calcaire gris patiné)
           P_NAPPE,             // WFS-380 (D5) : nappe du ressac et sable mouillé sur la plage (transparente)
           P_TERRE,                    // WFS-383 : sol des collines, talus et rochers (sols.glsl ; part de roche de chaque sommet en uv.x)
           P_ALEP_TRONC, P_ALEP_AIG,   // WFS-383 (RG-03) : pins d'Alep : tronc et branches, aiguilles
           P_VITRE_ETAGE, P_VITRE_COMMERCE,   // WFS-410 (B1) : vitres des lieux, pièce de nuit du kit (étages 40 %, commerces 60 % allumés)
           P_SABLE,                    // WFS-594 (accroche, RG-05) : sable sec et mouillé de la plage (sols.glsl : rides, grain, couleur de la palette)
           P_COUNT };
constexpr int AHEAD = 22, BEHIND = 2;
constexpr double LOD_FAR_M = 200;     // au-delà : palmiers allégés, petits objets (parasols) non dessinés
constexpr float OCEAN_Y = -1.75f;     // niveau de la mer sous la route (le sable mouillé y plonge)
constexpr float OCEAN_W = 1400.f;     // largeur du plan d'eau (m)

// palette des couleurs unies (GCOL, GCOL2, C du jeu web) ; indice = case de la texture 32 × 1
enum Col { C_PROM, C_SABLE, C_MOUILLE, C_DUNE, C_COLLINE, C_ROCHER, C_QUAI, C_HERBE, C_MUR, C_TRANSAT, C_GAINE, C_NOIX,
           C_PARASOL0, C_POTEAU = C_PARASOL0 + 5, C_LAMPE,
           // WFS-94 : villas (C2.walls, C.roofs, glassDark), tour de sauveteur, bornes, bateaux (C2.hull, sail), rochers,
           // glissière, pins et arbres ronds (C.trunk, pine, leaf, leaf2) de decor.js
           C_MURV0, C_TOIT0 = C_MURV0 + 6, C_VITRE = C_TOIT0 + 3, C_TOUR, C_BORNE, C_COQUE0, C_VOILE = C_COQUE0 + 4, C_CABINE,
           C_MAT, C_ROC, C_ROC2, C_GLISS_P, C_GLISS, C_TRONC, C_PIN, C_FEUILLE, C_FEUILLE2,
           // WFS-139 : garrigue (maquis bas, albédo linéaire moyen 0,15 : bas de « herbe 0,15-0,25 »), caisson et mât du
           // feu (gris anthracite), ancre (acier peint), gazon
           C_GARRIGUE, C_CAISSON, C_ANCRE, C_GAZON,
           // WFS-180 : planches de la scène (bois teinté), toile noire, enceintes, mât de guirlande (pin), pierres et bûches du
           // feu, lignes du terrain (bleu FIVB), coque blanche (gelcoat), pont en teck, voile (dacron), vitres teintées, coques
           // des pédalos et du toboggan (jaune, bleu, rouge), sable mouillé du château, combinaison du pilote de jet-ski
           C_PLANCHE, C_TOILE, C_HP, C_MATBOIS, C_PIERRE, C_BUCHE, C_LIGNE, C_GELCOAT, C_TECK, C_DACRON, C_VITRE2,
           C_JAUNE, C_BLEU, C_ROUGE, C_SABLE_M, C_COMBI, C_BALLON, C_PEAU,
           // WFS-181 : enduit blanc (albédo linéaire 0,74), pierre claire des corniches (0,49 : « pierre claire 0,40-0,55 »),
           // zinc patiné, aluminium anthracite, volets, toiles des stores, bois sombre des comptoirs, rotin, coussins,
           // scooters (4 teintes), pneu (0,023 : « pneu » du référentiel), selle, dallage ; goéland leucophée : plumage
           // blanc (0,79), manteau gris (0,34), pointes noires, bec jaune ; dauphin commun : dos gris foncé, ventre blanc
           C_ENDUIT, C_PIERREB, C_ZINC, C_ALU, C_VOLET, C_STORE_B, C_STORE_R, C_TOILE_C, C_TECKF, C_ROTIN, C_COUSSIN0, C_COUSSIN1,
           C_SCOOT0, C_SCOOT1, C_SCOOT2, C_SCOOT3, C_PNEU, C_SELLE, C_DALLE, C_GOEL_BLANC, C_GOEL_GRIS, C_GOEL_NOIR, C_GOEL_BEC,
           C_DAUPH_DOS, C_DAUPH_VENTRE,
           // WFS-376 (RG-07) : gelcoat blanc cassé des coques du port (albédo linéaire ≈ 0,72, jamais un blanc pur), bleu marine
           // des coques et des toiles (≈ 0,06)
           C_GELCOAT_P, C_MARINE,
           // WFS-371 : fonte peinte des candélabres de la promenade (gris anthracite, albédo linéaire ≈ 0,035 : peinture sombre)
           C_FONTE,
           // WFS-371 (D4) : laisse de mer (banquette de posidonies sèches, brun sombre, albédo ≈ 0,06)
           C_LAISSE,
           // WFS-410 : menuiseries des lieux (mêmes albédos que le kit de WFS-402, archi_cuit.h) : bois peint blanc cassé (RAL 9001,
           // 0,70), bois teinté des portes (0,18 / 0,12 / 0,07), volets peints (0,09 / 0,20 / 0,13), aluminium laqué sombre (0,28)
           C_CHASSIS, C_MENUIS, C_VOLETK, C_METALK, C_NB };
const uint32_t PALETTE[C_NB] = {0xb8ab8c, 0xd8c8a0 /* WFS-371 (D4) : sable de plage mesuré */, 0xa38d60, 0x9aa65e, 0x7a8a4c, 0x7d7a70, 0x9a958a, 0x5f6a3a,
                                0xf2efe6, 0xf2efe6, veg::PALM_SHEATH, veg::PALM_COCO,
                                0xe2262b, 0xffd23a, 0x1d8fb8, 0xffffff, 0xff6a00,
                                0xe8e8e8, 0xffd9a8,   // WFS-81 : poteau « beach », lampWarm (decor.js)
                                0xf2e6c9, 0xe9c9a4, 0xf4dcd0, 0xd9e6ef, 0xf0e1a8, 0xe2d5c3, 0xb5532e, 0x2f5f8f, 0x6b6b6b, 0x1d2a38,
                                0xd63a2a, 0x2a2c30, 0xf2f2f0, 0x1d3f8f, 0xb8352a, 0x2f6f5f, 0xf7f5ee, 0xe9e6dc, 0xd8d8d8,
                                0x6f6b62, 0x8a857a, 0x8a8f96, 0xb8bec6, 0x6b4a2e, 0x2f5a2c, 0x3f6f2a, 0x557f34,
                                0x787850, 0x2a2d31, 0x30343a, 0x5b7a37,
                                0x6b5238, 0x161618, 0x202022, 0x8a6a48, 0x8c877c, 0x4a3426, 0x2f6fc2, 0xeeeeea, 0x9a7650, 0xf2f0ea,
                                0x24323c, 0xf2c21a, 0x1f63b8, 0xc8322a, 0xa8925f, 0x22262c, 0xf4e04a, 0xc69a76,
                                0xe0ddd4, 0xc4bba8, 0x6d767c, 0x2c3035, 0x5e8a8c, 0x1f5f8b, 0x9b2a24, 0xece6d6, 0x5a4330, 0x9c7a4e,
                                0xe9e2d0, 0x2f6f8f, 0xb3261e, 0xe8e8e4, 0x8fc9b0, 0x1c1d20, 0x2a2a2a, 0x2a2422, 0xbfb7a6,
                                0xe6e6e2, 0x9aa1a7, 0x2b2b2d, 0xe3b52a, 0x3d434b, 0xd9d7d0,
                                0xe0ded6, 0x283a5c,
                                0x34393c, 0x4b4232,
                                0xdad7ce, 0x76614b, 0x557c65, 0x8f9090};
constexpr int PAL_W = 128;   // cases de la palette (≥ C_NB) ; WFS-180 : 64 → 128
static_assert(C_NB <= PAL_W, "palette trop petite");
inline vec2 palUv(int c) { return {(c + 0.5f) / PAL_W, 0.5f}; }
// WFS-383 : bande de sol naturel (collines, talus, garrigue, dune, herbe) : dessinée avec le sol des cartes (sols.glsl) ; rocher :
// même sol, pente lue + 20° (plus de roche) ; promenade, sable, quai et roche texturée (ROC) gardent leur matériau
inline int partSol(int col) { return (col == C_ROCHER || col == C_COLLINE || col == C_DUNE || col == C_HERBE || col == C_GARRIGUE) ? P_TERRE : -1; }

using Geo = veg::Geo;

struct Palm { int64_t seg; float lat, h, lean, rot; };          // lat : signé (> 0 côté mer, à droite)
struct Umbrella { int64_t seg; float lat, along; int col; };
struct Lampe { int64_t seg; int side; };                           // WFS-81 : lampadaire « beach » (decor.js, lamp)
// WFS-94 : objets des quartiers (DECOR.villa, tower, bollard, boat, rock, guard, tree de decor.js) ; lat non signé, side ±1
enum TypeObjet { O_VILLA, O_TOUR, O_BORNE, O_BATEAU, O_ROCHER, O_GLISSIERE, O_PIN, O_ARBRE,
                 O_BATEAU_M, O_PONTON };   // WFS-376 : bateau de la marina (marina_bateaux.h), ponton flottant
// WFS-376 : bateau de la marina dans Objet : roof = modèle, h = échelle, l = longueur (m), rot = cap par rapport à r (0 : proue
// vers le large), along = décalage le long de la route, w = écart poupe / ligne d'amarrage (< 0 : au mouillage), d = hauteur du
// quai ou du ponton au-dessus de l'eau, col = coque, floors = toiles (cases de la palette)
struct Objet { int64_t seg; int t, side; float lat, w = 0, d = 0, h = 0, l = 0, rot = 0, along = 0; int col = 0, roof = 0, floors = 1; bool voile = false; };

// bande de sol : de a à b (m depuis l'axe, côté positif), hauteurs ya → yb, couleur (ROC : roche texturée, WFS-139)
struct Band { float a, b, ya, yb; int col; };
constexpr int ROC = -1;
// WFS-139 : nature du sol d'un segment, et forme d'un bas-côté
enum Sol : uint8_t { S_PLAGE, S_FALAISE, S_TUNNEL, S_PLACE };
enum Cote { K_PLAGE, K_PENTE, K_MER, K_TERRE, K_TUNNEL };

// WFS-376 (RG-01, décision du PO du 2026-11-09) : marina : le quai d'amarrage est 1,45 m au-dessus de l'eau (1,85 m avant),
// 0,40 m sous la promenade (route à 0) : deux marches de 0,20 m, bande d'amarrage de 2,1 m, bord chanfreiné, mur jusque sous l'eau
constexpr float HAUT_QUAI = 1.45f, MARINA_MUR = 7.2f;
// GROUND.beach du jeu web, à partir du bord extérieur du trottoir de Game (RW + 4 m) ; côté s = +1 mer, −1 terre ; mer : niveau de
// la mer par rapport à la route (OCEAN_Y quand la route est à 0)
int profil(const char* zone, int s, Band out[8], float mer = OCEAN_Y) {
    const float R = (float)RW, W0 = R + 4.f;
    int n = 0;
    if (s > 0) {
        // WFS-139 (RG-A, ANO-82) : après le mur du quai, l'eau du port (plus de bande de rochers sous les voiliers) ; le mur
        // descend sous la surface (OCEAN_Y = −1,75)
        const float q = mer + HAUT_QUAI, m1 = 0.1f + (q - 0.1f) * 0.5f;
        if (!std::strcmp(zone, "marina") && q < 0.05f) {   // WFS-376 : promenade, deux marches, quai d'amarrage, chanfrein, mur
            out[n++] = {W0, R + 4.6f, 0.1f, 0.1f, C_PROM}; out[n++] = {R + 4.6f, R + 4.62f, 0.1f, m1, C_QUAI};
            out[n++] = {R + 4.62f, R + 4.95f, m1, m1, C_QUAI}; out[n++] = {R + 4.95f, R + 4.97f, m1, q, C_QUAI};
            out[n++] = {R + 4.97f, R + 7.05f, q, q, C_QUAI}; out[n++] = {R + 7.05f, R + 7.1f, q, q - 0.05f, C_QUAI};
            out[n++] = {R + 7.1f, R + MARINA_MUR, q - 0.05f, mer - 0.45f, C_QUAI};
        } else if (!std::strcmp(zone, "marina")) { out[n++] = {W0, R + 7, 0.1f, 0.1f, C_QUAI}; out[n++] = {R + 7, R + 7.2f, 0.1f, -2.2f, C_QUAI}; }
        else if (!std::strcmp(zone, "rochers")) { out[n++] = {W0, R + 40, -0.18f, -1.8f, C_ROCHER}; out[n++] = {R + 40, R + 46, -1.8f, -2.4f, C_ROCHER}; }
        else { out[n++] = {W0, R + 5, 0.1f, 0.1f, C_PROM}; out[n++] = {R + 5, R + 38, 0.05f, -1.1f, C_SABLE}; out[n++] = {R + 38, R + 48, -1.1f, -1.9f, C_MOUILLE}; }
    } else {
        if (!std::strcmp(zone, "rochers")) { out[n++] = {W0, R + 40, 0.1f + (9 - 0.1f) * (1 / 37.f), 9, C_HERBE}; out[n++] = {R + 40, R + 170, 9, 45, C_ROCHER}; out[n++] = {R + 170, R + 264, 45, 52, C_ROCHER}; }
        else {
            const int c = !std::strcmp(zone, "village") || !std::strcmp(zone, "marina") ? C_PROM : C_DUNE;
            out[n++] = {W0, R + 30, 0.1f + 1.5f / 27.f, 1.6f, c}; out[n++] = {R + 30, R + 170, 1.6f, 30, C_COLLINE}; out[n++] = {R + 170, R + 264, 30, 36, C_COLLINE};
        }
    }
    return n;
}
// sandY du jeu web : hauteur du sable côté mer (corniche) à la distance lat
float sableY(float lat) {
    Band b[8] = {}; const int n = profil("corniche", 1, b);
    for (int i = 0; i < n; i++) if (lat >= b[i].a && lat <= b[i].b) return b[i].ya + (b[i].yb - b[i].ya) * (lat - b[i].a) / (b[i].b - b[i].a);
    return -1.9f;
}

// groundY du jeu web : hauteur du sol (depuis la route) à la distance lat du côté side, d'après le profil de la zone
float solY(const char* zone, int side, float lat) {
    Band b[8] = {}; const int n = profil(zone, side, b);
    if (lat < (float)RW + 4.f) return 0.15f;   // trottoir de Game
    for (int i = 0; i < n; i++) if (lat >= b[i].a && lat <= b[i].b) return b[i].ya + (b[i].yb - b[i].ya) * (lat - b[i].a) / (b[i].b - b[i].a);
    return n ? b[n - 1].yb : 0.f;
}

struct Frame { vec3 o, r, f; };
Frame frameAt(Track& t, double s) {
    TrackPoint p = t.point(s, 0);
    return {{(float)p.x, (float)p.y, (float)p.z}, {(float)std::cos(p.th), 0, (float)std::sin(p.th)}, {(float)std::sin(p.th), 0, (float)-std::cos(p.th)}};
}

void tri(Geo& g, vec3 a, vec3 b, vec3 c, vec2 uv) {
    const vec3 n = normalize(cross(b - a, c - a));
    const uint32_t k = (uint32_t)g.v.size();
    for (const vec3& p : {a, b, c}) g.v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y});
    g.i.insert(g.i.end(), {k, k + 1, k + 2});
}
void quad(Geo& g, vec3 a, vec3 b, vec3 c, vec3 d, vec2 uv) { tri(g, a, b, c, uv); tri(g, a, c, d, uv); }

// boîte orientée posée en c (axes r, f, demi-tailles hx, hz, hauteur h)
void box(Geo& g, vec3 c, vec3 r, vec3 f, float hx, float hz, float h, vec2 uv) {
    const vec3 up{0, 1, 0};
    auto P = [&](float x, float y, float z) { return c + r * x + up * y + f * z; };
    quad(g, P(-hx, 0, -hz), P(hx, 0, -hz), P(hx, h, -hz), P(-hx, h, -hz), uv);
    quad(g, P(hx, 0, -hz), P(hx, 0, hz), P(hx, h, hz), P(hx, h, -hz), uv);
    quad(g, P(hx, 0, hz), P(-hx, 0, hz), P(-hx, h, hz), P(hx, h, hz), uv);
    quad(g, P(-hx, 0, hz), P(-hx, 0, -hz), P(-hx, h, -hz), P(-hx, h, hz), uv);
    quad(g, P(-hx, h, -hz), P(hx, h, -hz), P(hx, h, hz), P(-hx, h, hz), uv);
}
// cylindre vertical, cône (parasol), boule (gaines, noix)
void cylinder(Geo& g, vec3 b, float rad, float h, int n, vec2 uv) {
    for (int k = 0; k < n; k++) {
        const float a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
        const vec3 d0{std::cos(a0), 0, std::sin(a0)}, d1{std::cos(a1), 0, std::sin(a1)};
        quad(g, b + d1 * rad, b + d0 * rad, b + d0 * rad + vec3{0, h, 0}, b + d1 * rad + vec3{0, h, 0}, uv);
    }
}
void cone(Geo& g, vec3 b, float rad, float h, int n, vec2 uv) {
    const vec3 top = b + vec3{0, h, 0};
    for (int k = 0; k < n; k++) {
        const float a0 = 2 * PI * k / n, a1 = 2 * PI * (k + 1) / n;
        const vec3 p0 = b + vec3{std::cos(a0), 0, std::sin(a0)} * rad, p1 = b + vec3{std::cos(a1), 0, std::sin(a1)} * rad;
        tri(g, p1, p0, top, uv);   // dessus
        tri(g, p0, p1, b, uv);     // dessous (ombre du parasol vue d'en bas)
    }
}
void ball(Geo& g, vec3 c, vec3 s, vec2 uv) {
    const int nu = 8, nv = 5;
    auto P = [&](int i, int j) {
        const float u = 2 * PI * i / nu, v = PI * j / nv;
        return c + vec3{std::sin(v) * std::cos(u) * s.x, std::cos(v) * s.y, std::sin(v) * std::sin(u) * s.z};
    };
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        const vec3 a = P(i, j), b = P(i + 1, j), cc = P(i + 1, j + 1), d = P(i, j + 1);
        if (j > 0) tri(g, a, b, cc, uv);
        if (j < nv - 1) tri(g, a, cc, d, uv);
    }
}

vec3 lin(vec3 c) { return {std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f)}; }
vec3 linHex(uint32_t h) { return lin(veg::hex(h)); }

// ---------------------------------------------------------------- WFS-139 : falaise, tunnel, rond-point, feu
inline vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }
inline vec2 operator/(vec2 a, float k) { return {a.x / k, a.y / k}; }
inline float length(vec2 a) { return std::hypot(a.x, a.y); }
// quadrilatère avec une coordonnée de texture par sommet (roche : uv en mètres / ROC_TUILE)
void quadUv(Geo& g, vec3 a, vec3 b, vec3 c, vec3 d, vec2 ua, vec2 ub, vec2 uc, vec2 ud) {
    auto t = [&](vec3 p, vec3 q, vec3 r, vec2 up, vec2 uq, vec2 ur) {
        const vec3 n = normalize(cross(q - p, r - p));
        const uint32_t k = (uint32_t)g.v.size();
        g.v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, up.x, up.y}); g.v.push_back({q.x, q.y, q.z, n.x, n.y, n.z, uq.x, uq.y});
        g.v.push_back({r.x, r.y, r.z, n.x, n.y, n.z, ur.x, ur.y});
        g.i.insert(g.i.end(), {k, k + 1, k + 2});
    };
    t(a, b, c, ua, ub, uc); t(a, c, d, ua, uc, ud);
}

constexpr float ROC_TUILE = 4.f;          // m couverts par une répétition de la texture de roche
constexpr float TUNNEL_W = (float)RW + 4.f;   // piédroits au bord extérieur des trottoirs de service (largeur roulable inchangée)
constexpr float TUNNEL_PIED = 3.2f, TUNNEL_H = 7.6f;   // piédroits, clé de voûte (gabarit ≥ 4,50 m + équipements, CETU)
constexpr float MASSIF_H = 16.f, MASSIF_L = 40.f;      // roche au-dessus du tunnel (m) et demi-largeur des têtes
constexpr float MASSIF_MONT = 14.f;       // le massif monte de 14 m de plus vers la montagne (côté gauche)
constexpr float VOISIN_M = 150.f;         // recherche d'une autre branche de la route sur chaque côté (m)
constexpr float GLISS_LAT = (float)RW + 4.3f;   // glissière au bord extérieur de l'accotement

// texture de roche calcaire (WFS-139). Les sites de textures libres (ambientCG, Poly Haven) sont bloqués par le réseau des
// agents : texture calculée ici (œuvre du projet, CC0), 256 × 256, répétable. Albédo moyen 0,45 en linéaire = « pierre
// claire 0,40-0,55 » (DA-realisme.md § 3), strates horizontales du calcaire, fissures sombres ; rugosité 0,85-1,0 ; normales
// tirées du relief. h : relief 0..1 (périodique) ; sorties RGBA 8 bits.
float bruitValeur(float x, float y, int periode, uint32_t graine) {
    auto h = [&](int i, int j) {
        uint32_t v = (uint32_t)(((i % periode) + periode) % periode) * 73856093u ^ (uint32_t)(((j % periode) + periode) % periode) * 19349663u ^ graine * 83492791u;
        v ^= v >> 13; v *= 0x5bd1e995u; v ^= v >> 15;
        return (v & 0xffffff) / float(0xffffff);
    };
    const int i = (int)std::floor(x), j = (int)std::floor(y);
    const float fx = x - i, fy = y - j, sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    const float a = h(i, j) + (h(i + 1, j) - h(i, j)) * sx, b = h(i, j + 1) + (h(i + 1, j + 1) - h(i, j + 1)) * sx;
    return a + (b - a) * sy;
}
void genererRoche(std::vector<uint8_t>& col, std::vector<uint8_t>& nrm, std::vector<uint8_t>& mr) {
    constexpr int N = 256;
    std::vector<float> h(N * N);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        float v = 0, a = 0.5f; int p = 4;
        for (int o = 0; o < 5; o++, a *= 0.5f, p *= 2) v += a * bruitValeur(x * p / (float)N, y * p / (float)N, p, 11 + o);
        const float strate = 0.5f + 0.5f * std::sin((y / (float)N) * 2 * PI * 7 + v * 5);   // bancs du calcaire (v = le long du relief)
        h[y * N + x] = std::clamp(0.7f * v + 0.3f * strate * v * 1.6f, 0.f, 1.f);
    }
    col.assign(N * N * 4, 255); nrm.assign(N * N * 4, 255); mr.assign(N * N * 4, 255);
    auto srgb = [](float l) { l = std::clamp(l, 0.f, 1.f); return (uint8_t)std::lround(255 * (l <= 0.0031308f ? 12.92f * l : 1.055f * std::pow(l, 1 / 2.4f) - 0.055f)); };
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        const float v = h[y * N + x];
        const float fissure = std::clamp((v - 0.22f) * 6.f, 0.f, 1.f);   // creux sombres
        const float alb = 0.53f * (0.78f + 0.44f * v) * (0.6f + 0.4f * fissure);   // moyenne mesurée : 0,45 (test local)
        const int k = (y * N + x) * 4;
        col[k] = srgb(alb * 1.04f); col[k + 1] = srgb(alb * 0.99f); col[k + 2] = srgb(alb * 0.88f);   // calcaire beige clair
        const float dx = h[y * N + (x + 1) % N] - h[y * N + (x + N - 1) % N], dy = h[((y + 1) % N) * N + x] - h[((y + N - 1) % N) * N + x];
        const vec3 n = normalize(vec3{-dx * 6.f, -dy * 6.f, 1.f});
        nrm[k] = (uint8_t)std::lround(127.5f + 127.f * n.x); nrm[k + 1] = (uint8_t)std::lround(127.5f + 127.f * n.y); nrm[k + 2] = (uint8_t)std::lround(127.5f + 127.f * n.z);
        mr[k] = 255; mr[k + 1] = (uint8_t)std::lround(255 * (0.86f + 0.14f * (1 - v))); mr[k + 2] = 0;   // g : rugosité, b : métal (0)
    }
}

// ---------------------------------------------------------------- WFS-180 : bateaux (repère local : avant vers +Z)
// coque lissée : sections de la poupe (largeur 0,85 du maître-bau) à l'étrave (pointe), bordé jusqu'au franc-bord, fond
// en V jusqu'au tirant d'eau ; pont plat. L, B : longueur, maître-bau ; franc : franc-bord ; tirant : sous la flottaison
void coque(Geo& g, float L, float B, float franc, float tirant, vec2 uvBord, vec2 uvPont) {
    constexpr int N = 14;
    auto demi = [&](float z) {   // demi-largeur à l'abscisse z (de −L/2 à +L/2)
        const float z0 = -0.1f * L, h = B / 2;
        if (z <= z0) return h * (0.85f + 0.15f * (z + L / 2) / (z0 + L / 2));
        const float u = (z - z0) / (L / 2 - z0);
        return h * std::sqrt(std::max(0.f, 1 - u * u));
    };
    for (int i = 0; i < N; i++) {
        const float za = -L / 2 + L * i / N, zb = -L / 2 + L * (i + 1) / N, wa = demi(za), wb = demi(zb);
        const float fa = franc + 0.15f * franc * (float)i / N, fb = franc + 0.15f * franc * (float)(i + 1) / N;   // tonture
        for (float sd : {-1.f, 1.f}) {
            quad(g, {sd * wa, fa, za}, {sd * wb, fb, zb}, {sd * wb * 0.8f, 0, zb}, {sd * wa * 0.8f, 0, za}, uvBord);
            quad(g, {sd * wa * 0.8f, 0, za}, {sd * wb * 0.8f, 0, zb}, {0, -tirant, zb}, {0, -tirant, za}, uvBord);
            quad(g, {0, fa, za}, {0, fb, zb}, {sd * wb, fb, zb}, {sd * wa, fa, za}, uvPont);
        }
    }
    const float w = demi(-L / 2);   // tableau arrière
    quad(g, {-w, franc, -L / 2}, {w, franc, -L / 2}, {w * 0.8f, 0, -L / 2}, {-w * 0.8f, 0, -L / 2}, uvBord);
    tri(g, {-w * 0.8f, 0, -L / 2}, {w * 0.8f, 0, -L / 2}, {0, -tirant, -L / 2}, uvBord);
}
// voilier de croisière de 10 m (Bénéteau Oceanis 30.1 : 9,6 m, bau 3,4 m ; mât ≈ 14 m au-dessus de l'eau), voiles hissées
void voilier(Geo& g) {
    coque(g, 10.f, 3.4f, 1.1f, 0.6f, palUv(C_GELCOAT), palUv(C_TECK));
    box(g, {0, 1.1f, -0.8f}, {1, 0, 0}, {0, 0, 1}, 1.1f, 1.9f, 0.6f, palUv(C_GELCOAT));   // rouf
    box(g, {0, 1.25f, 0.35f}, {1, 0, 0}, {0, 0, 1}, 1.12f, 0.6f, 0.25f, palUv(C_VITRE2));  // hublots
    cylinder(g, {0, 1.1f, 0.9f}, 0.07f, 13.f, 6, palUv(C_MAT));
    tri(g, {0, 2.1f, 0.85f}, {0, 13.6f, 0.85f}, {0, 2.1f, -3.0f}, palUv(C_DACRON));       // grand-voile
    tri(g, {0, 1.3f, 4.6f}, {0, 12.2f, 0.95f}, {0.2f, 1.6f, 1.2f}, palUv(C_DACRON));      // génois
}
// yacht à moteur de 18 m (bau 4,9 m, deux ponts)
void yacht(Geo& g) {
    coque(g, 18.f, 4.9f, 1.9f, 0.9f, palUv(C_GELCOAT), palUv(C_TECK));
    box(g, {0, 1.9f, -1.5f}, {1, 0, 0}, {0, 0, 1}, 2.1f, 5.f, 2.2f, palUv(C_GELCOAT));
    box(g, {0, 2.7f, 0.5f}, {1, 0, 0}, {0, 0, 1}, 2.13f, 2.6f, 0.9f, palUv(C_VITRE2));     // pare-brise et vitres
    box(g, {0, 4.1f, -2.4f}, {1, 0, 0}, {0, 0, 1}, 1.6f, 2.8f, 1.6f, palUv(C_GELCOAT));
    box(g, {0, 4.6f, -1.4f}, {1, 0, 0}, {0, 0, 1}, 1.62f, 1.4f, 0.7f, palUv(C_VITRE2));
}
// jet-ski (Sea-Doo GTI : 3,3 × 1,2 m, 1,1 m de haut) et son pilote (combinaison)
void jetski(Geo& g) {
    coque(g, 3.3f, 1.2f, 0.45f, 0.25f, palUv(C_GELCOAT), palUv(C_BLEU));
    box(g, {0, 0.45f, -0.4f}, {1, 0, 0}, {0, 0, 1}, 0.28f, 0.7f, 0.32f, palUv(C_COMBI));   // selle
    box(g, {0, 0.45f, 0.55f}, {1, 0, 0}, {0, 0, 1}, 0.4f, 0.35f, 0.35f, palUv(C_BLEU));    // capot
    cylinder(g, {0, 0.77f, -0.35f}, 0.2f, 0.62f, 8, palUv(C_COMBI));                       // pilote (1,75 m, accroupi)
    ball(g, {0, 1.55f, -0.25f}, {0.12f, 0.14f, 0.13f}, palUv(C_PEAU));
    box(g, {0, 0.9f, 0.6f}, {1, 0, 0}, {0, 0, 1}, 0.35f, 0.04f, 0.04f, palUv(C_CAISSON));  // guidon
}
// paquebot (≈ 290 m, 32 m de large, 60 m au-dessus de l'eau), au large
void paquebot(Geo& g) {
    coque(g, 290.f, 32.f, 14.f, 8.f, palUv(C_GELCOAT), palUv(C_TECK));
    for (int k = 0; k < 5; k++) box(g, {0, 14.f + k * 9.f, -20.f - k * 6.f}, {1, 0, 0}, {0, 0, 1}, 15.5f - k, 110.f - k * 14.f, 9.f, palUv(k % 2 ? C_VITRE2 : C_GELCOAT));
    box(g, {0, 59.f, -60.f}, {1, 0, 0}, {0, 0, 1}, 4.f, 8.f, 9.f, palUv(C_ROUGE));          // cheminée
}
// WFS-376 : pose d'un modèle de la marina (repère local x, y, z → X, haut, Z ; échelle s) ; couleurs choisies à la pose pour
// la coque et les toiles
void poser(Geo& g, const marina::Maille& m, vec3 o, vec3 X, vec3 Z, float s, int coque, int toile) {
    const vec3 Y{0, 1, 0};
    const uint32_t k0 = (uint32_t)g.v.size();
    for (const marina::Sommet& v : m.v) {
        const vec3 p = o + X * (v.p.x * s) + Y * (v.p.y * s) + Z * (v.p.z * s), n = X * v.n.x + Y * v.n.y + Z * v.n.z;
        const vec2 uv = palUv(v.couleur == marina::COUL_COQUE ? coque : v.couleur == marina::COUL_TOILE ? toile : v.couleur);
        g.v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y});
    }
    for (uint32_t i : m.i) g.i.push_back(k0 + i);
}
// cases de la palette des bateaux et du port (RG-07) : gelcoat blanc cassé, pont en teck des bateaux à moteur, vitres teintées,
// aluminium gris clair des mâts, inox des câbles, cordage blanc, ligne de mouillage sombre, béton et bois des pontons, fonte
marina::Couleurs couleursMarina() {
    marina::Couleurs c;
    c.gelcoat = C_GELCOAT_P; c.pont = C_TECK; c.vitre = C_VITRE2; c.mat = C_MAT; c.cable = C_ZINC; c.corde = C_DACRON;
    c.amarre = C_PNEU; c.beton = C_QUAI; c.bois = C_PLANCHE; c.flotteur = C_PNEU; c.fonte = C_BORNE;
    return c;
}

// sillage d'un jet-ski : écume en V (angle de Kelvin), 17,4 m derrière (repère local, posé sur l'eau) ; WFS-380 : ruban en 8 tranches
void sillage(Geo& g) { eau::sillage(g, 0.03f, 17.4f, 0.6f); }

// banc d'essai : vue de dessus de la Corniche (décor compris), réglée par benchCorniche
struct VueDessus { bool actif = false; vec3 oeil{}, cible{}, haut{0, 0, -1}; float fov = 50; vec3 soleil{}; } g_vueDessus;   // WFS-380 : soleil (nul : celui du jeu)
} // namespace
namespace plage { bool vueBanc() { return g_vueDessus.actif; } }   // WFS-216 (RG-02) : la foule reste dessinée (pietons.cpp)
namespace {
// WFS-181 : où regarder les animaux (banc d'essai) ; profondeur des bâtiments (m) ; textes des enseignes
struct OuAnimaux { int64_t dauphinSeg = -1, rocherSeg = -1; float dauphinLat = 0, rocherLat = 0, rocherY = 0; } g_animaux;
// WFS-216 (RG-02) : où regarder les bateaux (banc d'essai) : le yacht le plus proche du bord, le paquebot
// WFS-371 : banc des gros plans (WFS_CORNICHE=objets) : premier objet de chaque sorte posé sur le tour (après le 60e segment)
struct OuObjets {
    int64_t parasol = -1, poste = -1, gliss = -1, rocher = -1, lampe = -1, palmier = -1, bar = -1;
    float parasolLat = 0, parasolAlong = 0, posteLat = 0, glissLat = 0, rocherLat = 0, rocherH = 0, palmLat = 0, palmH = 0; int lampeCote = 1;
} g_objetsBanc;
struct OuBateaux { int64_t yachtSeg = -1, paquebotSeg = -1; float yachtLat = 0, paquebotLat = 0; vec3 yachtPos{}, paquebotPos{}, jetPos{}; } g_bateaux;
constexpr float PROF_ETAB[plage::E_NB] = {12.f, 9.f, 16.f, 14.f, 7.f};
const char* const TEXTES_ETAB[] = {"BEACH BAR", "CASINO", "CAFÉ DU PORT", "CAFÉ DE LA PLAGE", "GALERIE MARINE", "LOCATION SCOOTERS"};

class Plage : public System {
public:
    const char* name() const override { return "plage"; }

    void init(Renderer& r, const GameView& g) override {
        active_ = g.map && std::strcmp(g.map->id, "plage") == 0;
        if (!active_) return;
        const char* m = std::getenv("WFS_MOMENT");   // banc d'essai : WFS_MOMENT=nuit (choix à l'écran : WFS-41)
        night_ = m && std::strcmp(m, "nuit") == 0;
        // palette des couleurs unies (valeurs d'affichage du jeu web : texture sRGB)
        uint8_t px[PAL_W * 4] = {};
        for (int c = 0; c < C_NB; c++) {
            const uint32_t h = PALETTE[c];
            px[c * 4] = (h >> 16) & 255; px[c * 4 + 1] = (h >> 8) & 255; px[c * 4 + 2] = h & 255; px[c * 4 + 3] = 255;
        }
        palTex_ = r.vk().uploadTexture(px, PAL_W, 1, true);
        Material mu; mu.rough = 0.85f; mu.flags = MAT_DOUBLE;   // petits objets vus de tous les côtés
        mats_[P_UNI] = r.makeMaterial(mu, &palTex_, nullptr, nullptr);
        // WFS-383 : un seul sol naturel ; la part de roche (zone « rochers ») est portée par chaque sommet (uv.x), sans limite de bande
        mats_[P_TERRE] = r.makeMaterial(sols::materiau(sols::Climat::Mediterraneen, false, true), nullptr, nullptr, nullptr);
        mats_[P_SABLE] = r.makeMaterial(sols::materiau(sols::Climat::Mediterraneen, sols::Options{.sable = true}), &palTex_, nullptr, nullptr);   // WFS-594 (accroche)
        // WFS-380 : vraie eau (shaders/eau.glsl) : la couleur vient de la profondeur et du ciel, plus d'aplat #1e7fa8
        mats_[P_OCEAN] = r.makeMaterial(eau::materiau(eau::MODE_SURFACE, false), nullptr, nullptr, nullptr);
        mats_[P_NAPPE] = r.makeMaterial(eau::materiau(eau::MODE_NAPPE, true), nullptr, nullptr, nullptr);   // D5 : ressac sur le sable
        // WFS-81 : boules des lampadaires, part propre (neonK du jeu web : allumées la nuit, 0,5 de jour, comme CarteDecor)
        Material mn; mn.rough = 0.4f; mn.flags = MAT_DOUBLE; mn.emissive = linHex(0xffd9a8) * (night_ ? 2.f : 0.5f);
        mats_[P_NEON] = r.makeMaterial(mn, &palTex_, nullptr, nullptr);
        initVegetation(r);
        initFalaise(r);
        if (rochersRivage_.empty()) for (uint32_t k = 0; k < 10; k++) rochersRivage_.push_back(rivage::rocher(k + 1, k < 6 ? 1 : 0));   // WFS-380 (RG-09) : 6 blocs, 4 galets
        basse_ = r.qualiteBasse;
        len_ = (int64_t)g.track->segmentCount();
        preparer(*g.track);
        { const char* dep = std::getenv("WFS_DEPART"); depart_ = dep ? std::atoll(dep) : 0; }   // WFS-94 : banc d'essai
        objets_.clear();
        place(*g.track);
        poserVillas(*g.track);   // WFS-161 (accroche, ST-5) ; WFS-426 : même pose que la cuisson du paquet (plage::poserVillasKit)
        initPlage(r, *g.track, *g.map);
        initEtabs(r, *g.track);   // WFS-181
        initModeles();             // WFS-371 : avant la préparation des blocs du décor (rien n'est créé en course)
        if (lots::g_lotsDecor) {   // WFS-268 : tout le décor fixe d'un tour, construit ici (écran de chargement), envoyé au GPU une fois
            limiteTour_ = len_;
            {   // WFS-269 (accroche) : occlusion précalculée : chaume et bois (MAT_AO) la reçoivent ; ni les rochers, ni les trottoirs, ni le décor uni (terrain du surplomb, façades : dents de scie, traînées et taches, 2 revues du lead dev)
                auto b = [](std::initializer_list<int> l) { uint64_t m = 0; for (int x : l) m |= 1ull << x; return m; };
                lots_.occlusion(b({P_PAILLE, P_BOIS}), b({P_UNI, P_ROC, P_VOUTE, P_STIPE, P_PALME, P_SECHE, P_PAILLE, P_BOIS, P_ACIER, P_TERRE, P_ALEP_TRONC, P_ALEP_AIG}), 0);   // WFS-383 : terrain et pins
                if (archi::carte::actif()) {   // villas du kit (WFS-161, niveau allégé) : elles cachent le ciel ; leurs murs reçoivent l'occlusion
                    std::vector<Vertex> v; std::vector<uint32_t> i;
                    archi::carte::geometrie(1, v, i);
                    lots_.occultants(std::move(v), std::move(i));
                }
            }
            lots_.preparer(r, *g.track, P_COUNT, 3, [this, &g](int64_t c, bool lod, std::vector<Vertex>* v, std::vector<uint32_t>* i) {   // 3 morceaux (115 m) : débord au bout de la fenêtre ≤ 2 morceaux (mer dégagée)
                Geo out[P_COUNT];
                buildChunk(*g.track, c, lod, out);
                for (int p = 0; p < P_COUNT; p++) { v[p] = std::move(out[p].v); i[p] = std::move(out[p].i); }
            }, "plage");
            limiteTour_ = INT64_MAX;
            for (const FeuDecor& fd : feux_) dessineLentilles(r, *g.track, mod(fd.ligne));   // lentilles des feux, tour 0 (rien n'est dessiné hors image)
        }
    }

    // stipe (2 texels : BARK.palm / palm2), palmes (atlas du jeu web, case 2) vertes et sèches
    void initVegetation(Renderer& r) {
        std::vector<uint8_t> png; int w = 0, h = 0, n = 0;
        stbi_uc* px = readAsset("world/feuillage.png", png) ? stbi_load_from_memory(png.data(), (int)png.size(), &w, &h, &n, 4) : nullptr;
        if (px) { leafTex_ = r.vk().uploadTexture(px, (uint32_t)w, (uint32_t)h, true); stbi_image_free(px); }
        else WFS_ERR("Atlas de feuillage introuvable (world/feuillage.png)");
        auto leafMat = [&](vec3 tint) {
            Material m; const vec3 c = lin(tint); m.color = {c.x, c.y, c.z, 1}; m.rough = 0.8f; m.cutoff = 0.5f;
            m.flags = MAT_MASK | MAT_DOUBLE | MAT_VTINT;
            return r.makeMaterial(m, leafTex_.img ? &leafTex_ : nullptr, nullptr, nullptr);
        };
        mats_[P_PALME] = leafMat(veg::TINT_PALM);
        mats_[P_SECHE] = leafMat(veg::hex(veg::PALM_DEAD) * 1.4f);
        uint8_t bark[8];
        for (int k = 0; k < 2; k++) {
            const vec3 c = veg::hex(k ? veg::BARK_PALM2 : veg::BARK_PALM);
            bark[k * 4] = (uint8_t)(c.x * 255 + 0.5f); bark[k * 4 + 1] = (uint8_t)(c.y * 255 + 0.5f); bark[k * 4 + 2] = (uint8_t)(c.z * 255 + 0.5f); bark[k * 4 + 3] = 255;
        }
        barkTex_ = r.vk().uploadTexture(bark, 2, 1, true);
        // ANO-13 : le jeu web (three r128 sans encodage de sortie) éclaire les couleurs de sommet brutes ; ici la texture
        // sRGB est linéarisée, et le stipe, presque toujours à contre-jour, sortait gris anthracite.
        Material mb; mb.rough = 0.9f; mb.flags = MAT_VTINT; mb.color = {STIPE_K, STIPE_K, STIPE_K, 1};
        // part propre brun BARK.palm : garde la teinte du jeu web à contre-jour (presque éteinte la nuit)
        mb.emissive = lin(veg::hex(veg::BARK_PALM)) * (night_ ? 0.05f : STIPE_E);
        mats_[P_STIPE] = r.makeMaterial(mb, &barkTex_, nullptr, nullptr);
        // WFS-383 (RG-03) : pin d'Alep (Pinus halepensis) : écorce gris argenté sur les branches, brun-rouge crevassé au pied du
        // tronc ; aiguilles fines vert-jaune clair (plus claires que le pin sylvestre). Avis de l'agent 3D (D) : 8 texels en dégradé, du
        // brun-rouge du pied (u = 0) au gris argenté (u = 1) : le fût passe de l'un à l'autre entre 1 et 2,5 m, sans ligne nette
        uint8_t alep[32];
        for (int k = 0; k < 8; k++) {
            const float f = k / 7.f;
            const uint8_t c[3] = {(uint8_t)(0x6a + (0x8a - 0x6a) * f + 0.5f), (uint8_t)(0x4c + (0x84 - 0x4c) * f + 0.5f), (uint8_t)(0x38 + (0x7a - 0x38) * f + 0.5f)};
            alep[k * 4] = c[0]; alep[k * 4 + 1] = c[1]; alep[k * 4 + 2] = c[2]; alep[k * 4 + 3] = 255;
        }
        alepTex_ = r.vk().uploadTexture(alep, 8, 1, true);
        Material ma; ma.rough = 0.92f; ma.flags = MAT_VTINT;
        mats_[P_ALEP_TRONC] = r.makeMaterial(ma, &alepTex_, nullptr, nullptr);
        {   // couleur linéaire directe (leafMat passe en linéaire une teinte sRGB ≤ 1)
            Material m; m.color = {ALEP_AIGUILLES.x, ALEP_AIGUILLES.y, ALEP_AIGUILLES.z, 1}; m.rough = 0.8f; m.cutoff = 0.5f;
            m.flags = MAT_MASK | MAT_DOUBLE | MAT_VTINT;
            mats_[P_ALEP_AIG] = r.makeMaterial(m, leafTex_.img ? &leafTex_ : nullptr, nullptr, nullptr);
        }
    }

    // WFS-139 : matériaux de la falaise et du tunnel
    void initFalaise(Renderer& r) {
        std::vector<uint8_t> c, n, m;
        genererRoche(c, n, m);
        rocTex_ = r.vk().uploadTexture(c.data(), 256, 256, true);
        rocNrm_ = r.vk().uploadTexture(n.data(), 256, 256, false);
        rocMr_ = r.vk().uploadTexture(m.data(), 256, 256, false);
        Material mr; mr.rough = 1.f; mr.flags = MAT_DOUBLE;   // rugosité × texture (0,86-1,0), roche non métallique
        mats_[P_ROC] = r.makeMaterial(mr, &rocTex_, &rocNrm_, &rocMr_);
        // WFS-380 (RG-09) : pierres du rivage : même roche, calcaire patiné gris (albédo ≈ 0,3, plus sombre que la falaise au soleil)
        Material mv = mr; mv.color = {0.55f, 0.54f, 0.51f, 1};
        mats_[P_RIVAGE] = r.makeMaterial(mv, &rocTex_, &rocNrm_, &rocMr_);
        // voûte : le moteur n'a ni occultation ambiante ni éclairage d'environnement (DA-realisme.md § 1) ; sous 200 m de
        // roche, la lumière du ciel n'arrive pas : couleur × 0,3 pour ne pas éclairer la voûte comme dehors
        mr.color = {0.3f, 0.3f, 0.3f, 1};
        mats_[P_VOUTE] = r.makeMaterial(mr, &rocTex_, &rocNrm_, &rocMr_);
        // acier galvanisé des glissières : métal, albédo ≈ 0,56 (un peu sous l'inox de references/reel/materiaux.json,
        // mat.acier_inox 0,64 : zinc terni), rugosité 0,45
        Material ma; ma.color = {0.56f, 0.57f, 0.58f, 1}; ma.metal = 1; ma.rough = 0.45f; ma.flags = MAT_DOUBLE;
        mats_[P_ACIER] = r.makeMaterial(ma, nullptr, nullptr, nullptr);
        // luminaires du tunnel : sodium haute pression ≈ 2000 K (DA-realisme.md : 1900-2200 K), allumés jour et nuit
        Material ms; ms.color = {0.2f, 0.2f, 0.2f, 1}; ms.rough = 0.5f; ms.flags = MAT_DOUBLE;
        ms.emissive = vec3{1.f, 0.42f, 0.09f} * (night_ ? 3.f : 5.f);
        mats_[P_SODIUM] = r.makeMaterial(ms, nullptr, nullptr, nullptr);
        Material mo; mo.flags = MAT_ROAD; mo.rough = 0.8f;   // même surface procédurale que la chaussée de Game
        mats_[P_ROUTE] = route::creerMateriau(r, route::Revetement::EnrobeUse, mo);   // WFS-205 (accroche)
        mats_[P_GIR] = route::creerMateriau(r, route::chaussee(), mo);   // WFS-248 : anneau du giratoire = chaussée de la route
        { Material mw; mw.flags = MAT_WALK; mw.rough = 0.85f; mats_[P_TROTTOIR] = route::creerMateriau(r, route::Revetement::BetonTrottoir, mw); }   // comme le trottoir de Game
        // lentilles du feu tricolore : éteinte (verre sombre), rouge, orange, vert (LED, allumées)
        Material ml; ml.color = {0.03f, 0.03f, 0.03f, 1}; ml.rough = 0.2f; ml.flags = MAT_DOUBLE;
        lentilleEteinte_ = r.makeMaterial(ml, nullptr, nullptr, nullptr);
        const vec3 couleurs[3] = {{1.f, 0.04f, 0.02f}, {1.f, 0.42f, 0.01f}, {0.05f, 1.f, 0.45f}};
        for (int k = 0; k < 3; k++) { ml.emissive = couleurs[k] * 6.f; lentille_[k] = r.makeMaterial(ml, nullptr, nullptr, nullptr); }
        // WFS-180 : ampoules des guirlandes (blanc chaud ≈ 2700 K, éteintes le jour : 0,3), filet (mailles noires : 45 % couvrant)
        Material mg; mg.color = {0.9f, 0.85f, 0.7f, 1}; mg.rough = 0.3f; mg.flags = MAT_DOUBLE;
        mg.emissive = vec3{1.f, 0.66f, 0.36f} * (night_ ? 4.f : 0.3f);
        mats_[P_GUIRL] = r.makeMaterial(mg, nullptr, nullptr, nullptr);
        Material mf; mf.color = {0.03f, 0.03f, 0.03f, 0.45f}; mf.rough = 0.8f; mf.flags = MAT_BLEND | MAT_DOUBLE;
        mats_[P_FILET] = r.makeMaterial(mf, nullptr, nullptr, nullptr);
        // gelcoat des coques (polyester : diélectrique lisse, rugosité 0,25), mêmes couleurs que la palette
        Material mc; mc.rough = 0.3f; mc.flags = MAT_DOUBLE;
        coqueMat_ = r.makeMaterial(mc, &palTex_, nullptr, nullptr);
        // WFS-380 (RG-04) : sillage et éclaboussures : écume en dentelle de l'eau (shaders/eau.glsl), bords fondus
        sillageMat_ = r.makeMaterial(eau::materiau(eau::MODE_SILLAGE, true), nullptr, nullptr, nullptr);
        eclabMat_ = r.makeMaterial(eau::materiau(eau::MODE_ECLABOUSSURE, true), nullptr, nullptr, nullptr);
        // faisceaux des lyres de la scène (la nuit : lumière ajoutée, couleur réglée par image), flamme du feu de camp
        for (int k = 0; k < 3; k++) {
            const vec3 c[3] = {{0.9f, 0.1f, 0.6f}, {0.1f, 0.4f, 1.f}, {0.2f, 1.f, 0.5f}};
            Material mb; mb.color = {c[k].x * 0.12f, c[k].y * 0.12f, c[k].z * 0.12f, 1}; mb.flags = MAT_ADD | MAT_BLEND | MAT_DOUBLE;
            faisceauMat_[k] = r.makeMaterial(mb, nullptr, nullptr, nullptr);
            Material ml2; ml2.color = {0.1f, 0.1f, 0.1f, 1}; ml2.emissive = c[k] * 5.f; ml2.flags = MAT_DOUBLE;
            lyreMat_[k] = r.makeMaterial(ml2, nullptr, nullptr, nullptr);
        }
        Material mfl; mfl.color = {0.1f, 0.05f, 0.f, 1}; mfl.emissive = vec3{1.f, 0.45f, 0.08f} * 6.f; mfl.flags = MAT_DOUBLE;   // ≈ 1800 K
        flammeMat_ = r.makeMaterial(mfl, nullptr, nullptr, nullptr);
    }

    int64_t mod(int64_t n) const { return ((n % len_) + len_) % len_; }
    int ix(int64_t n, int side) const { return (int)(mod(n) * 2 + (side > 0 ? 1 : 0)); }

    // WFS-161 (accroche, ST-5) : villas du kit, style méditerranéen ; repli WFS_ARCHI=0. WFS-426 : appelée par init et par la cuisson
    void poserVillas(Track& t) const {
        for (const Objet& o : objets_) if (o.t == O_VILLA) {
            const Frame fr = frameAt(t, (double)o.seg * SEG); const float s = (float)o.side; const vec3 x = fr.f * -s;
            const vec3 c = fr.o + fr.r * (s * o.lat) + vec3{0, solY(zoneId(*t.map(), o.seg, len_), o.side, o.lat) - 0.2f, 0};
            archi::carte::poser(o.seg, c - x * (o.w / 2), x, fr.r * -s, o.w, o.d, o.h, archi::Style::Mediterraneen, (uint32_t)(o.seg * 2 + (o.side > 0)));
        }
    }
    // WFS-426 : cuisson du paquet de la Corniche (sans carte graphique) : mêmes tirages que init (préparation du tracé, placement,
    // filtres), puis pose des villas dans le kit. Aucun effet sur la partie en cours : ni lampadaire de nuit, ni objet de choc déclaré.
    void poserPourCuisson(Track& t) {
        cuisson_ = true; basse_ = false; len_ = (int64_t)t.segmentCount();
        preparer(t);
        objets_.clear();
        place(t);
        archi::carte::vider();
        poserVillas(t);
    }

    // WFS-139 (RG-C1) : analyse du tracé 2 sur un tour. Pour chaque segment et chaque côté, distance latérale à laquelle
    // on touche une AUTRE branche de la route (lacets, rond-point) et son altitude ; nature du sol (plage, falaise,
    // tunnel, place) ; zones à garder dégagées avant les virages serrés et le feu.
    void preparer(Track& t) {
        const int64_t L = len_;
        sol_.assign((size_t)L, S_PLAGE); cache_.assign((size_t)L, 0);
        touche_.assign((size_t)L * 2, 1e9f); autreY_.assign((size_t)L * 2, 0.f);
        feux_.clear(); tunDeb_ = tunFin_ = rpSeg_ = rpDeb_ = rpFin_ = rpEntree_ = -1; gir_ = {};   // WFS-248
        const auto& S = trace::sections(t);
        if (S.empty()) return;   // tracé 1 : décor d'avant, inchangé
        // centres de la route (tour 1, avec la fin du tour 0 et le début du tour 2) dans une grille de 16 m
        const int64_t a0 = L - 450, a1 = 2 * L + 450;
        std::vector<vec3> c((size_t)(a1 - a0));
        for (int64_t a = a0; a < a1; a++) { const Pose& p = t.pose(a); c[(size_t)(a - a0)] = {(float)p.x, (float)p.y, (float)p.z}; }
        constexpr float CELL = 16;
        auto cle = [](int64_t i, int64_t j) { return (i << 32) ^ (j & 0xffffffff); };
        std::unordered_map<int64_t, std::vector<int32_t>> grille;
        for (size_t i = 0; i < c.size(); i++) grille[cle((int64_t)std::floor(c[i].x / CELL), (int64_t)std::floor(c[i].z / CELL))].push_back((int32_t)i);
        const float R = (float)RW, seuil = (R + 1) * (R + 1);
        // une autre branche à moins de RW + 1 m du point q ? (y : son altitude) — les segments voisins de n sont ignorés
        auto surRoute = [&](vec3 q, int64_t n, float& y) {
            const int64_t ci = (int64_t)std::floor(q.x / CELL), cj = (int64_t)std::floor(q.z / CELL);
            for (int64_t di = -1; di <= 1; di++) for (int64_t dj = -1; dj <= 1; dj++) {
                auto f = grille.find(cle(ci + di, cj + dj));
                if (f == grille.end()) continue;
                for (int32_t i : f->second) {
                    if (std::abs(a0 + i - n) < 30) continue;   // la route elle-même (±36 m)
                    const float dx = q.x - c[(size_t)i].x, dz = q.z - c[(size_t)i].z;
                    if (dx * dx + dz * dz < seuil) { y = c[(size_t)i].y; return true; }
                }
            }
            return false;
        };
        for (int64_t n = 0; n < L; n++) {
            const Pose& p = t.pose(n + L);
            const vec3 o{(float)p.x, (float)p.y, (float)p.z}, rr{(float)std::cos(p.th), 0, (float)std::sin(p.th)};
            for (int side : {-1, 1})
                for (float lat = R + 1.5f; lat <= VOISIN_M; lat += 2) {
                    float y = 0;
                    if (!surRoute(o + rr * (side * lat), n + L, y)) continue;
                    touche_[(size_t)ix(n, side)] = lat; autreY_[(size_t)ix(n, side)] = y;
                    break;
                }
        }
        // nature du sol : falaise = route à plus de 3 m au-dessus de la mer (et montée, WFS-379) ; tunnel ; place (rond-point, carrefour)
        for (int64_t n = 0; n < L; n++) if (t.pose(n).y > 3.0) sol_[(size_t)n] = S_FALAISE;
        int serres = 0;
        for (const trace::Section& s : S) {
            // WFS-379 (RG-02) : la Corniche n'a plus de lacets ; la montée est falaise par son altitude (> 3 m, ci-dessus) et,
            // seule sur son flanc (aucune autre branche à moins de 230 m), n'a plus de terrasse entre deux branches
            if (s.type == trace::Type::Montee) for (int64_t n = s.debut; n < s.fin; n++) if (t.pose(n).y > 1.0) sol_[(size_t)mod(n)] = S_FALAISE;
            if (s.type == trace::Type::Tunnel) { tunDeb_ = s.debut; tunFin_ = s.fin; for (int64_t n = s.debut; n < s.fin; n++) sol_[(size_t)mod(n)] = S_TUNNEL; }
            if (s.exRondPoint) for (int64_t n = s.debut - 15; n < s.fin + 15; n++) sol_[(size_t)mod(n)] = S_PLACE;   // WFS-283 : place de la station au carrefour simple
            if (s.type == trace::Type::RondPoint) {
                for (int64_t n = s.debut - 15; n < s.fin + 15; n++) sol_[(size_t)mod(n)] = S_PLACE;
                rpDeb_ = s.debut; rpFin_ = s.fin;
                double cmax = 0;   // milieu de l'anneau : courbure la plus forte (rayon 14 m)
                for (int64_t n = s.debut; n < s.fin; n++) if (std::abs(t.segAt(n).curve) > cmax) { cmax = std::abs(t.segAt(n).curve); rpSeg_ = n; }
                int64_t f = rpSeg_; while (f < s.fin && std::abs(t.segAt(f).curve) > cmax * 0.99) f++;
                rpSeg_ = (rpSeg_ + f) / 2;
                for (int64_t n = s.debut + 1; n < s.fin && rpEntree_ < 0; n++)   // WFS-223 : entrée de l'anneau (la courbure change de sens)
                    if (t.segAt(n).curve * t.segAt(s.debut + 2).curve < 0) rpEntree_ = n;
                gir_ = giratoire::calculer(t, s);   // WFS-248 : ouvrage reconstruit
                if (gir_.ok) WFS_LOG("Corniche : giratoire reconstruit au segment %lld (axe à ±%.2f m du cercle) (WFS-248)", (long long)s.debut, gir_.ecartAxe);
                else WFS_ERR("Corniche : giratoire du segment %lld non reconnu (WFS-248)", (long long)s.debut);
            }
            if (s.type == trace::Type::Feux && !s.depart) {
                const int64_t croise = s.ligneArret + (int64_t)std::lround(trace::CARREFOUR_M / SEG_M);
                feux_.push_back({s.ligneArret, croise, s.feu});
                for (int64_t n = croise - 17; n <= croise + 17; n++) sol_[(size_t)mod(n)] = S_PLACE;   // ±20 m : terre-plein
                for (int64_t n = s.ligneArret - 50; n < s.ligneArret + 10; n++) cache_[(size_t)mod(n)] |= 3;   // 60 m avant le feu
            }
            const bool serre = s.type == trace::Type::Epingle || s.type == trace::Type::RondPoint ||   // WFS-379 : plus de lacets
                               s.type == trace::Type::Chicane || (s.type == trace::Type::Virage && s.rayon <= 100);
            if (!serre) continue;
            serres++;
            const uint8_t bits = (uint8_t)(s.type == trace::Type::Virage || s.type == trace::Type::Epingle ? (s.angle > 0 ? 2 : 1) : 3);
            for (int64_t n = s.debut - 50; n < s.fin; n++) cache_[(size_t)mod(n)] |= bits;   // 60 m avant, et dans le virage
        }
        // éclairage de nuit du tunnel (nuit.cpp : les 4 plus proches) : un point toutes les 15 m, en quinconce, à plus de 25 m
        // des têtes (ces lumières ne sont pas masquées par la roche : près d'une tête, elles éclairaient sa face extérieure)
        if (tunDeb_ >= 0) for (int64_t n = tunDeb_ + 21, k = 0; n < tunFin_ - 21; n += 12, k++)
            if (!cuisson_) lampadaires().push_back({mod(n), (k % 2 ? 1.f : -1.f) * (TUNNEL_W - 1.5f), TUNNEL_H - 1.6f, StyleLampadaire::Ville});   // WFS-426 : pas en cuisson
        int voisins = 0; for (float v : touche_) voisins += v < 1e8f;
        WFS_LOG("Plage (WFS-139) : %zu sections, %d virages serrés, %d bas-côtés bornés par une autre branche, tunnel %lld-%lld, "
                "rond-point au segment %lld, %zu feu(x)", S.size(), serres, voisins, (long long)tunDeb_, (long long)tunFin_,
                (long long)rpSeg_, feux_.size());
        // WFS-212 (RG-03, ANO-104) : bouchons de sol au centre des épingles. Le sol de chaque côté s'arrête à 90 % du rayon intérieur
        // (bordSol) : au sommet d'une épingle, il restait un trou autour du centre de rotation (on y voyait le fond et la mer).
        // Sommet = milieu d'une suite de segments de même sens à forte courbure (rayon < 40 m) dans les lacets et les épingles ;
        // disque de sol (rayon de l'épingle − RW − 0,6 m : jamais sur la chaussée), 3 cm sous le bord du sol existant au sommet,
        // jamais sous la mer (altitude fixe au tracé 2 : côté falaise, le pied descend à −2 m et la mer recouvrait le disque)
        bouchons_.clear();
        for (const trace::Section& s : S) {
            // WFS-283 (RG-02) : aussi au carrefour simple qui remplace le rond-point (virage de rue de 22 m) : sans bouchon, on
            // voyait la mer sous le trou du sol ; ses disques sont bornés par la distance réelle à la chaussée (bouchons_sol.h)
            if (s.type != trace::Type::Epingle && !s.exRondPoint) continue;   // WFS-379 : plus de lacets à la Corniche
            // un disque par segment serré, centré sur son propre centre de courbure : l'union suit l'arc réel (un seul disque
            // au rayon le plus serré laissait un coin ouvert contre le trottoir intérieur) ; hauteur et teinte : sol du sommet
            int64_t sommet = -1; float y = 0; int col = C_GARRIGUE;
            for (const bouchons::Disque& d : bouchons::section(t, s, s.exRondPoint)) {
                if (d.sommet != sommet) {
                    sommet = d.sommet; y = 0; col = C_GARRIGUE;
                    Band b[8] = {}; float m = 1e9f;
                    const int nb = bandes(t, sommet, sommet, d.side, b, m);
                    for (int i = 0; i < nb; i++) if (b[i].b - b[i].a > 0.01f) { y = b[i].yb; col = b[i].col == ROC ? C_GARRIGUE : b[i].col; }
                }
                bouchons_.push_back({mod(d.seg), vec3{(float)d.cx, std::max((float)t.point((double)d.seg * SEG, 0).y + y - 0.03f, OCEAN_Y + 0.05f), (float)d.cz}, (float)d.r, col});
            }
        }
        WFS_LOG("Plage (WFS-212) : %zu disque(s) de sol au centre des épingles", bouchons_.size());
    }

    // bord à ne pas dépasser (m) du côté side au segment absolu a : 90 % du rayon intérieur des courbes (le sol retomberait
    // sur la route), et le milieu entre cette route et une autre branche voisine (chaque branche pose son sol jusque-là)
    float bordSol(Track& t, int64_t a, int side) const {
        float lim = 1e9f;
        const trace::Rayon ri = trace::rayonInterieur(t, (double)a * SEG);
        const double rs = side > 0 ? ri.droite : ri.gauche;
        if (rs < 1e8) lim = (float)(0.9 * rs);
        const float tc = touche_.empty() ? 1e9f : touche_[(size_t)ix(a, side)];
        if (tc < 1e8f) lim = std::min(lim, (tc + (float)RW + 1) / 2);
        return lim;
    }
    // objets : jamais à moins d'1 m d'une autre chaussée (≥ RW + 1 m, RG-C1), ni au-delà du rayon intérieur ;
    // vérifié sur toute la longueur de l'objet (±demi-longueur)
    bool placeLibre(Track& t, int64_t n, int side, float lat, float ext, float demiLong = 2.f) const {
        if (gir_.ok) {   // WFS-248 : rien sur le giratoire reconstruit (lampadaires, palmiers, parasols, objets)
            const TrackPoint q = t.point((double)n * SEG, side * lat);
            if (giratoire::dansOuvrage(gir_, {(float)q.x, 0, (float)q.z}, ext + 0.3f)) return false;
        }
        if (touche_.empty()) return true;
        const int64_t w = (int64_t)std::ceil(demiLong / SEG_M);
        for (int64_t k = n - w; k <= n + w; k += std::max<int64_t>(1, w / 3)) {
            if (lat + ext >= touche_[(size_t)ix(k, side)]) return false;
            const trace::Rayon ri = trace::rayonInterieur(t, (double)k * SEG);
            const double rs = side > 0 ? ri.droite : ri.gauche;
            if (rs < 1e8 && lat + ext > 0.9 * rs) return false;
        }
        return true;
    }
    // objet haut (immeuble, palmier, tour) : pas du côté intérieur d'un virage serré ni près du feu dans les 60 m avant
    bool cacheVue(int64_t n, int side, float lat) const {
        return !cache_.empty() && lat < 60 && (cache_[(size_t)mod(n)] & (side < 0 ? 1 : 2));
    }
    bool anneau(int64_t n) const { return rpDeb_ >= 0 && mod(n - rpDeb_) < rpFin_ - rpDeb_ + 15; }
    int solA(int64_t n) const { return sol_.empty() ? (int)S_PLAGE : (int)sol_[(size_t)mod(n)]; }

    // placement (generateDecor, beach) : pas du jeu web pour chaque zone, tirages de la graine de la carte
    void place(Track& t) {
        const MapDef& map = *t.map();
        const int64_t len = (int64_t)t.segmentCount();
        Mulberry32 D(map.seed * 31 + 7);
        auto d = [&]() { return (float)D.next(); };
        const float R = (float)RW;
        // plages [z0, z1) de même zone
        std::vector<std::pair<int64_t, int64_t>> ranges;
        for (int64_t n = 0; n < len; n++) if (n == 0 || zoneIndex(map, n, len) != zoneIndex(map, n - 1, len)) ranges.push_back({n, len});
        for (size_t i = 0; i + 1 < ranges.size(); i++) ranges[i].second = ranges[i + 1].first;
        for (auto [z0, z1] : ranges) {
            const char* z = zoneId(map, z0, len);
            const bool sable = !std::strcmp(z, "corniche") || !std::strcmp(z, "village");
            if (sable) {   // corniche (et village, même plage) : palmiers et parasols côté mer
                for (int64_t n = z0 + 6; n < z1; n += 9 + (int64_t)(d() * 4)) palms_.push_back({n, R + 3.2f, 7 + d() * 4, (d() - 0.5f) * 0.5f, d() * 6});
                for (int64_t n = z0 + 3; n < z1; n += 7 + (int64_t)(d() * 6)) { const float lat = R + 12 + d() * 20; const int col = (int)(d() * 5); umbrellas_.push_back({n, lat, (d() - 0.5f) * 4, col}); }
            }
            // côté terre : palmiers sur la dune (toutes les zones sauf la côte rocheuse, plus clairsemée)
            const int pas = !std::strcmp(z, "rochers") ? 30 : 14;
            for (int64_t n = z0 + 9; n < z1; n += pas + (int64_t)(d() * 8)) palms_.push_back({n, -(R + 5 + d() * 3), 6 + d() * 4, (d() - 0.5f) * 0.4f, d() * 6});
            // WFS-81 : lampadaires « beach », pas et côté de chaque zone (decor.js : corniche, marina, rochers, village)
            int64_t l0 = 15, lp = 30; int ls = 1;
            if (!std::strcmp(z, "marina")) lp = 28; else if (!std::strcmp(z, "rochers")) { l0 = 20; lp = 40; } else if (!std::strcmp(z, "village")) { l0 = 12; lp = 26; ls = -1; }
            for (int64_t n = z0 + l0; n < z1; n += lp) lamps_.push_back({n % len, ls});
        }
        placeQuartiers(map, ranges);
        filtrer(t);
        placeMarina(t);   // WFS-376
        placerEtabs(t);   // WFS-181
        noterObjetsBanc();   // WFS-371
        // éclairage de nuit (src/render/nuit.cpp) : lumière du jeu web (scene.js) à RW + 0,6, 5,6 m, côté du poteau
        if (!cuisson_) for (const Lampe& l : lamps_) lampadaires().push_back({l.seg, l.side * (R + 0.6f), 5.6f, StyleLampadaire::Plage});
        if (!cuisson_) declarerChocs(t);   // WFS-426 : la cuisson du paquet ne touche pas la partie en cours   // WFS-256 (accroche) : objets solides pour les chocs du joueur
        WFS_LOG("Plage : %zu palmiers, %zu parasols, %zu lampadaires, %s", palms_.size(), umbrellas_.size(), lamps_.size(), night_ ? "nuit" : "jour");
    }

    // ---------------------------------------------------------------- WFS-256 (accroche, autorisée par le PO : ajout seul)
    // objets solides de la Corniche pour les chocs du joueur (src/game/chocs_decor.h) : formes relevées sur le dessin
    // (palmier : tronc ; lampadaire : poteau de 9 cm ; feux : mât de 6 cm ; bornes ; glissières ; arbres ; piédroits du tunnel)
    void declarerChocs(Track& t) const {
        using chocs::ObstacleRoute; using G = chocs::Genre;
        auto cyl = [](float lat, float r, G g, float along = 0) { ObstacleRoute o; o.lat = lat; o.r = r; o.genre = g; o.along = along; return o; };
        auto boite = [](float lat, float hx, float hz, G g, float along = 0) { ObstacleRoute o; o.forme = chocs::Forme::Boite; o.lat = lat; o.hx = hx; o.hz = hz; o.genre = g; o.along = along; return o; };
        for (const Palm& p : palms_) chocs::declarerObjet(t, p.seg, cyl(p.lat, 0.2f, G::Arbre), false);
        for (const Lampe& l : lamps_) chocs::declarerObjet(t, l.seg, boite(l.side * ((float)RW + 0.8f), 0.045f, 0.045f, G::Poteau), false);
        for (const FeuDecor& fd : feux_) for (float sd : {-1.f, 1.f}) chocs::declarerObjet(t, fd.ligne, cyl(sd * ((float)RW + 0.7f), 0.06f, G::Poteau), false);
        for (const Objet& o : objets_) {
            const float s = (float)o.side;
            switch (o.t) {
            case O_BORNE: chocs::declarerObjet(t, o.seg, cyl(s * o.lat, 0.18f, G::Mobilier), false); break;
            case O_GLISSIERE: chocs::declarerObjet(t, o.seg, boite(s * o.lat, 0.05f, 1.5f * (float)SEG_M, G::Mur, 1.5f * (float)SEG_M), false); break;
            case O_PIN: chocs::declarerObjet(t, o.seg, cyl(s * o.lat, 0.25f, G::Arbre, o.along), false); break;
            case O_ARBRE: chocs::declarerObjet(t, o.seg, cyl(s * o.lat, 0.3f, G::Arbre, o.along), false); break;
            case O_ROCHER: chocs::declarerObjet(t, o.seg, cyl(s * o.lat, o.h, G::Mur), false); break;
            case O_VILLA: chocs::declarerObjet(t, o.seg, boite(s * (o.lat + o.d / 2), o.d / 2, o.w / 2, G::Batiment), false); break;
            default: break;   // tour de sauveteur, bateaux : hors de portée (au-delà du bord) ou dans l'eau
            }
        }
        for (int64_t a = 0; a < len_; a++) for (int side : {-1, 1})   // glissière continue côté mer (decorFalaise, même condition)
            if (formeCote(a, side) == K_MER && GLISS_LAT + 0.3f < std::min(bordSol(t, a, side), bordSol(t, a + 1, side)))
                chocs::declarerObjet(t, a, boite(side * (GLISS_LAT + 0.03f), 0.03f, (float)SEG_M / 2 + 0.05f, G::Mur, (float)SEG_M / 2), false);
        if (tunDeb_ >= 0) for (int64_t a = tunDeb_; a < tunFin_; a++) for (float sd : {-1.f, 1.f})   // piédroits du tunnel
            chocs::declarerObjet(t, a, boite(sd * (TUNNEL_W + 0.15f), 0.15f, (float)SEG_M / 2 + 0.05f, G::Mur, (float)SEG_M / 2), false);
    }

    // WFS-139 (RG-C1, RG-C2) : objets du tracé 1 retirés de la chaussée et des autres branches de la route, des falaises
    // et du tunnel, des places (rond-point, carrefour), et du côté intérieur des virages serrés et des 60 m avant le feu
    // (objets hauts) ; bateaux remis dans l'eau au pied de la falaise ; en Basse, un parasol sur deux
    void filtrer(Track& t) {
        if (trace::sections(t).empty()) return;   // tracé 1 : rien ne change
        const MapDef& map = *t.map();
        const float R = (float)RW;
        auto garde = [&](int64_t n, int side, float lat, float ext, float demi, bool haut) {
            const int s = solA(n);
            if (s == S_TUNNEL || s == S_FALAISE || (s == S_PLACE && lat < R + 30)) return false;
            if (haut && cacheVue(n, side, lat)) return false;
            return placeLibre(t, n, side, lat, ext, demi);
        };
        const size_t p0 = palms_.size(), u0 = umbrellas_.size(), l0 = lamps_.size(), o0 = objets_.size();
        // WFS-180 : fêtes et jeux de plage : ni parasol ni objet côté mer (tour, villa, rocher) sur leur emprise
        std::erase_if(umbrellas_, [&](const Umbrella& u) { return plage::occupe(map, len_, u.seg); });
        std::erase_if(objets_, [&](const Objet& o) { return o.side > 0 && o.lat > R + 8 && o.t != O_BATEAU && plage::occupe(map, len_, o.seg); });
        std::erase_if(palms_, [&](const Palm& p) { return !garde(p.seg, p.lat > 0 ? 1 : -1, std::fabs(p.lat), 4.f, 3.f, true); });
        int k = 0;
        std::erase_if(umbrellas_, [&](const Umbrella& u) { return !garde(u.seg, 1, u.lat, 1.6f, 2.f, false) || (basse_ && (k++ & 1)); });
        std::erase_if(lamps_, [&](const Lampe& l) { const int s = solA(l.seg); return (s != S_PLAGE && s != S_PLACE) || !placeLibre(t, l.seg, l.side, R + 0.8f, 0.4f); });
        std::erase_if(objets_, [&](Objet& o) {
            const int s = solA(o.seg);
            switch (o.t) {
            case O_BATEAU: {
                const float ext = o.l * 0.3f;
                if (s == S_FALAISE) {   // au pied de la falaise, côté mer libre seulement
                    if (formeCote(o.seg, 1) != K_MER) return true;
                    o.lat = finFalaise(t, o.seg) + 6 + ext + (o.lat - R - 30) * 6;   // au mouillage, 6 à 70 m du pied
                    return !placeLibre(t, o.seg, 1, o.lat, ext, o.l * 0.5f);
                }
                return !garde(o.seg, 1, o.lat, ext, o.l * 0.5f, false);
            }
            case O_VILLA:   // village perché : maisons du côté montagne, sur la terrasse de la falaise
                if (s == S_FALAISE) return !(o.side < 0 && villagePerche(t, o.seg) && formeCote(o.seg, -1) == K_TERRE &&
                                             o.lat + o.d <= R + 21 && !cacheVue(o.seg, -1, o.lat) && placeLibre(t, o.seg, -1, o.lat, o.d, o.w * 0.5f));
                return !garde(o.seg, o.side, o.lat, o.d, o.w * 0.5f, true);
            case O_TOUR: return !garde(o.seg, o.side, o.lat, 1.3f, 1.3f, true);
            case O_BORNE: return !garde(o.seg, o.side, o.lat, 0.2f, 0.2f, false);
            case O_ROCHER: return !garde(o.seg, o.side, o.lat, o.h * 1.2f, o.h * 1.2f, false);
            case O_GLISSIERE: return !garde(o.seg, o.side, o.lat, 0.1f, 2.f, false);
            default: return !garde(o.seg, o.side, o.lat, o.h * 0.3f, o.h * 0.3f + std::fabs(o.along), true);   // pins, arbres
            }
        });
        // RG-B (ANO-83) : au village au bord de l'eau, aucune maison côté mer devant une barque (trouée de ±11 m)
        std::vector<int64_t> barques;
        for (const Objet& o : objets_) if (o.t == O_BATEAU && !std::strcmp(zoneId(map, o.seg, len_), "village")) barques.push_back(o.seg);
        std::erase_if(objets_, [&](const Objet& o) {
            if (o.t != O_VILLA || o.side < 0) return false;
            for (int64_t b : barques) if (std::abs(mod(o.seg - b + len_ / 2) - len_ / 2) < 9) return true;
            return false;
        });
        WFS_LOG("Plage (WFS-139) : retirés du tracé 2 : %zu palmiers, %zu parasols, %zu lampadaires, %zu objets ; %zu barques au village",
                p0 - palms_.size(), u0 - umbrellas_.size(), l0 - lamps_.size(), o0 - objets_.size(), barques.size());
    }

    // forme du bas-côté side au segment a (tracé 2) : plage d'avant, pente vers une autre branche des lacets, falaise
    // côté mer, paroi côté montagne, massif du tunnel
    int formeCote(int64_t a, int side) const {
        const int s = solA(a);
        if (s == S_TUNNEL) return K_TUNNEL;
        if (s != S_FALAISE) return K_PLAGE;
        if (touche_[(size_t)ix(a, side)] < 1e8f) return K_PENTE;
        return side > 0 ? K_MER : K_TERRE;
    }
    // falaise côté mer : du bord de l'accotement à la mer (chute D), une partie raide puis un éboulis ; x[0..2] : début,
    // rupture de pente, pied dans l'eau (m depuis l'axe)
    static void profilFalaise(float D, float x[3]) {
        x[0] = (float)RW + 4.8f; x[1] = x[0] + std::max(3.f, 0.25f * D); x[2] = x[1] + std::max(3.f, 0.3f * D);
    }
    float finFalaise(Track& t, int64_t n) const { float x[3]; profilFalaise((float)t.pose(n).y - OCEAN_Y, x); return x[2]; }
    // hauteur de la paroi côté montagne (m) : 9 à 18 m, variée le long de la route (deux sinus lents, sans répétition visible)
    static float hauteurParoi(int64_t n) { return 13.f + 3.f * (float)std::sin(n * 0.013) + 3.f * (float)std::sin(n * 0.051 + 1.3); }

    // segments jusqu'à la tête de tunnel la plus proche (hors du tunnel), grand sans tunnel
    int64_t distTunnel(int64_t n) const {
        if (tunDeb_ < 0) return INT64_MAX;
        const int64_t m = mod(n), d0 = mod(tunDeb_ - m), d1 = mod(m - (tunFin_ - 1));
        return std::min(d0, d1);
    }
    // village perché (zone « village » sur la falaise, hors de la montée) : terrasse de maisons côté montagne
    bool villagePerche(Track& t, int64_t a) const {
        const trace::Section* s = trace::sectionA(t, (double)mod(a) * SEG);
        return !std::strcmp(zoneId(*t.map(), a, len_), "village") && !(s && s->type == trace::Type::Montee);   // WFS-379 : pas sur la montée
    }

    // bandes du bas-côté side : forme donnée par le segment a, valeurs prises au bout e (a ou a + 1) ; même nombre de
    // bandes aux deux bouts. Hauteurs relatives à la route au bout e. mer : début de la mer (m), 1e9 sans mer.
    int bandes(Track& t, int64_t a, int64_t e, int side, Band out[8], float& mer) const {
        const MapDef& map = *t.map();
        const float R = (float)RW, W0 = R + 4.f, ye = (float)t.pose(e).y, sea = OCEAN_Y - ye;
        int n = 0; mer = 1e9f;
        const int k = formeCote(a, side);
        float tc = touche_.empty() ? 1e9f : touche_[(size_t)ix(e, side)], ay = touche_.empty() ? 0.f : autreY_[(size_t)ix(e, side)];
        if (tc > 1e8f && !touche_.empty()) { tc = touche_[(size_t)ix(a, side)]; ay = autreY_[(size_t)ix(a, side)]; }
        const bool cache = cacheVue(a, side, 0);
        switch (k) {
        case K_PLAGE: {
            const char* z = zoneId(map, a, len_);
            n = profil(z, anneau(a) ? -1 : side, out, sea);   // anneau : terre des deux côtés (voir la mer plus bas)
            if (side > 0) mer = !std::strcmp(z, "marina") ? R + 7.2f : R + 40;
            if (solA(a) == S_PLACE) {   // terre-plein pavé jusqu'à RW + 30 (rond-point, carrefour), puis le profil de la zone
                Band tmp[8]; int m = 0; const float P = R + 30;
                tmp[m++] = {W0, P, 0.1f, 0.1f, C_PROM};
                for (int i = 0; i < n; i++) {
                    if (out[i].b <= P) continue;
                    Band b = out[i];
                    if (b.a < P) { b.ya = b.ya + (b.yb - b.ya) * (P - b.a) / (b.b - b.a); b.a = P; }
                    tmp[m++] = b;
                }
                if (side > 0 && m == 1) { tmp[m++] = {P, P + 0.2f, 0.1f, sea - 0.45f, C_QUAI}; mer = P + 0.2f; }   // quai
                else if (side > 0) mer = std::max(mer, P);
                n = m; std::copy(tmp, tmp + m, out);
                // l'anneau tourne de 270° : sa mer couvrirait la station de tous les côtés ; celle des routes voisines suffit
                if (anneau(a)) mer = 1e9f;
            }
            break;
        }
        case K_PENTE: {   // vers l'autre branche : chacune pose son sol jusqu'au milieu, à mi-hauteur des deux routes
            const float mid = std::max(W0 + 0.6f, (tc + R + 1) / 2), h = (ay - ye) / 2;
            const float ha = (autreY_[(size_t)ix(a, side)] - (float)t.pose(a).y) / 2;   // forme : montée ou descente au segment a
            out[n++] = {W0, W0 + 0.6f, 0.1f, 0.1f, C_GARRIGUE};
            if (ha > 1 && !cache) {   // talus de roche taillé (≤ 6 m), puis terrasse de garrigue
                const float c = std::clamp(h, 0.1f, 6.f), x = std::min(mid, W0 + 0.6f + 0.3f * c);
                out[n++] = {W0 + 0.6f, x, 0.1f, x < mid ? c : h, ROC}; out[n++] = {x, mid, x < mid ? c : h, h, C_GARRIGUE};
            } else {
                const float midA = std::max(W0 + 1.6f, (touche_[(size_t)ix(a, side)] + R + 1) / 2);
                const bool raide = -ha / (midA - W0 - 0.6f) > 0.8f;
                out[n++] = {W0 + 0.6f, W0 + 0.6f, 0.1f, 0.1f, ROC}; out[n++] = {W0 + 0.6f, mid, 0.1f, h, raide ? ROC : C_GARRIGUE};
            }
            break;
        }
        case K_MER: {   // accotement, falaise, éboulis jusque sous la mer
            float x[3]; profilFalaise(ye - OCEAN_Y, x);
            out[n++] = {W0, x[0], 0.1f, 0.1f, C_GARRIGUE};
            out[n++] = {x[0], x[1], 0.1f, 0.1f + 0.6f * (sea - 0.1f), ROC};
            out[n++] = {x[1], x[2], 0.1f + 0.6f * (sea - 0.1f), sea - 0.4f, ROC};
            mer = x[2] - 0.6f;
            break;
        }
        case K_TERRE: {   // paroi de roche, puis la montagne couverte de garrigue ; village perché : terrasse de 18 m d'abord
            float H = cache ? 2.f : hauteurParoi(e);
            const int64_t dt = distTunnel(e);   // la paroi rejoint la tête du tunnel (côté montagne : MASSIF_H + MASSIF_MONT)
            if (dt < 60) H += (MASSIF_H + MASSIF_MONT - H) * (1 - dt / 60.f);
            const bool village = villagePerche(t, a);
            const float x0 = village ? R + 22 : W0 + 0.6f;
            out[n++] = {W0, x0, 0.1f, 0.1f, village ? C_PROM : C_GARRIGUE};
            out[n++] = {x0, x0 + 3.5f, 0.1f, H, ROC};
            out[n++] = {x0 + 3.5f, R + 90, H, H + 22, C_GARRIGUE};
            out[n++] = {R + 90, R + 220, H + 22, H + 50, C_COLLINE};
            break;
        }
        case K_TUNNEL: {   // dessus du massif (au-dessus de la voûte), puis côté mer la falaise, côté montagne la pente
            if (side > 0) {
                const float l = std::max(4.f, 0.3f * (MASSIF_H - sea));
                out[n++] = {0, MASSIF_L, MASSIF_H + 2, MASSIF_H, ROC};
                out[n++] = {MASSIF_L, MASSIF_L + l, MASSIF_H, sea - 0.4f, ROC}; mer = MASSIF_L + l - 0.6f;
            } else {
                out[n++] = {0, MASSIF_L, MASSIF_H + 2, MASSIF_H + MASSIF_MONT, ROC};
                out[n++] = {MASSIF_L, R + 160, MASSIF_H + MASSIF_MONT, MASSIF_H + 50, C_GARRIGUE};
            }
            break;
        }
        }
        // jamais au-delà du bord permis (rayon intérieur, milieu vers une autre branche) : bandes rabotées, pas retirées
        const float lim = bordSol(t, e, side);
        for (int i = 0; i < n; i++) {
            Band& b = out[i];
            if (b.a >= lim) { b.a = b.b = lim; b.yb = b.ya; }
            else if (b.b > lim) { b.yb = b.ya + (b.yb - b.ya) * (lim - b.a) / (b.b - b.a); b.b = lim; }
        }
        if (mer >= lim) mer = 1e9f;
        return n;
    }

    // ---------------------------------------------------------------- WFS-376 : vraie marina (RG-01 à RG-07, décision du PO)
    // Rangée 1 : bateaux amarrés cul au quai (poupe à 1-2 m), perpendiculaires au quai à ±2,3°, proue vers le large, places de
    // bau + 0,6 à 1,0 m (PIANC), sauf à la racine des pontons ; pontons flottants perpendiculaires au quai tous les 34 à 36 m, de
    // 38 m, bateaux cul au ponton des deux côtés au-delà d'un chenal de 1,5 × L après la rangée 1 (29 m du quai) ; yachts de 18 m
    // et grands voiliers en bout de quai (26 premiers et derniers mètres). Les anciens bateaux de la marina (boîte + triangle de
    // voile, WFS-94 / 139) sont retirés ; ceux qui avaient été mis au mouillage au pied de la falaise deviennent de vrais bateaux
    // au mouillage, voiles rangées. Tirage à part (graine · 31 + 376) : le reste du décor ne bouge pas.
    static constexpr float PONTON_L = 38.f, PONTON_PAS = 34.f, RANG1_MAX = 11.2f, CHENAL_DEBUT = 29.f, BOUT_QUAI = 26.f;
    void construireModelesMarina() {
        const marina::Couleurs c = couleursMarina();
        for (int m = 0; m < marina::NB_MODELES; m++) modeles_[m] = marina::construire((marina::Modele)m, c);
        bitte_ = marina::bitte(c);
        ponton_ = marina::ponton(PONTON_L, HAUT_QUAI, c, false); pontonLoin_ = marina::ponton(PONTON_L, HAUT_QUAI, c, true);
    }
    void placeMarina(Track& t) {
        construireModelesMarina();
        const MapDef& map = *t.map();
        const float R = (float)RW, Q0 = R + MARINA_MUR;
        Mulberry32 D(map.seed * 31 + 376);
        auto d = [&]() { return (float)D.next(); };
        auto coulCoque = [&]() { const float x = d(); return x < 0.85f ? (int)C_GELCOAT_P : x < 0.95f ? (int)C_MARINE : x < 0.975f ? (int)C_ZINC : (int)C_DALLE; };
        auto coulToile = [&]() { return d() < 0.6f ? (int)C_MARINE : (int)C_DAUPH_DOS; };
        int mouillage = 0;
        for (Objet& o : objets_) {   // bateaux de la marina au pied de la falaise : au mouillage, évités au vent dans le même sens
            if (o.t != O_BATEAU || std::strcmp(zoneId(map, o.seg, len_), "marina") || solA(o.seg) != S_FALAISE) continue;
            o.t = O_BATEAU_M; o.roof = o.voile ? marina::VOILIER : marina::VEDETTE;
            o.h = o.voile ? 0.9f + (o.l - 7) / 7 * 0.3f : 0.56f + (o.l - 7) / 7 * 0.08f;
            o.l = modeles_[o.roof].L * o.h; o.rot = 0.9f + o.rot * 0.3f; o.w = -1; o.d = 0; o.along = 0; o.voile = true;   // version moyenne
            o.col = coulCoque(); o.floors = coulToile(); mouillage++;
        }
        const size_t n0 = objets_.size();
        std::erase_if(objets_, [&](const Objet& o) { return o.t == O_BATEAU && !std::strcmp(zoneId(map, o.seg, len_), "marina"); });
        const size_t retires = n0 - objets_.size();
        // tronçons de quai : marina, plage (pas falaise, tunnel ni terre-plein)
        // tronçons de quai : marina, plage (pas falaise, tunnel ni terre-plein), et route assez basse pour que le quai d'amarrage
        // abaissé existe (profil : quai à HAUT_QUAI au-dessus de l'eau, sous la promenade) ; ailleurs, pas de bateau à quai
        auto quai = [&](int64_t n) {
            return !std::strcmp(zoneId(map, n, len_), "marina") && formeCote(n, 1) == K_PLAGE && solA(n) == S_PLAGE && !anneau(n) &&
                   OCEAN_Y + HAUT_QUAI - (float)t.pose(n).y < 0.05f;
        };
        int nb[marina::NB_MODELES] = {}, couleurs[4] = {}, pontons = 0, videes = 0;
        float hautAvant = 0;
        auto pose = [&](float x, int64_t r0, Objet o) {   // x : mètres depuis le début du tronçon, le long de la route
            const int64_t k = (int64_t)std::floor(x / SEG_M);
            o.seg = mod(r0 + k); o.along = x - (float)k * (float)SEG_M; o.side = 1;
            const float ext = o.t == O_PONTON ? PONTON_L : o.l;
            const float latLoin = o.t == O_PONTON ? o.lat + ext : (std::fabs(std::sin(o.rot)) > 0.5f ? o.lat + 2.5f : o.lat + ext * 0.5f);
            if (!placeLibre(t, o.seg, 1, latLoin, 0.5f, o.t == O_PONTON ? 1.2f : 6.f)) return false;
            objets_.push_back(o);
            if (o.t == O_PONTON) pontons++;
            else { nb[o.roof]++; couleurs[o.col == C_GELCOAT_P ? 0 : o.col == C_MARINE ? 1 : o.col == C_ZINC ? 2 : 3]++; }
            return true;
        };
        auto bateau = [&](int modele, float s, float ecart, float yQuai) {
            Objet o{0, O_BATEAU_M, 1, 0}; o.roof = modele; o.h = s; o.l = modeles_[modele].L * s; o.w = ecart; o.d = yQuai;
            o.col = coulCoque(); o.floors = coulToile();
            return o;
        };
        auto largeur = [&](const Objet& o) { return modeles_[o.roof].B * o.h + 0.6f + 0.4f * d(); };   // RG-03 : bau + 0,6 à 1,0 m
        for (int64_t r0 = 0; r0 < len_;) {
            if (!quai(r0)) { r0++; continue; }
            int64_t r1 = r0; while (r1 < len_ && quai(r1)) r1++;
            const float L = (float)(r1 - r0) * (float)SEG_M;
            WFS_LOG("Marina (WFS-376) : tronçon de quai [%lld, %lld), %.0f m", (long long)r0, (long long)r1, L);
            hautAvant = 0.1f - (OCEAN_Y - (float)t.pose(r0).y);
            std::vector<float> pp;   // pontons
            for (float p = 40 + 4 * d(); p < L - 40; p += PONTON_PAS + 1 * d()) {
                Objet o{0, O_PONTON, 1, Q0}; o.l = PONTON_L;
                if (pose(p, r0, o)) pp.push_back(p);
            }
            for (float p : pp) for (float sd : {-1.f, 1.f}) for (float c = Q0 + CHENAL_DEBUT; ;) {   // bateaux cul au ponton
                Objet o = d() < 0.6f ? bateau(marina::VOILIER, 0.9f + 0.15f * d(), 1 + d(), marina::PONTON_HAUT) : bateau(marina::VEDETTE, 0.56f, 1 + d(), marina::PONTON_HAUT);
                const float w = largeur(o);
                if (c + w > Q0 + PONTON_L - 0.5f) break;
                o.lat = c + w / 2; o.rot = sd * PI / 2 + (d() - 0.5f) * 0.08f; o.voile = true;   // version moyenne (derrière la rangée 1)
                pose(p + sd * (marina::PONTON_LARGEUR / 2 + o.w + o.l / 2), r0, o);
                c += w;
            }
            int yachts = 0; bool vide = false;
            for (float x = 1.0f; x < L - 1;) {   // rangée 1, cul au quai, occupée à ≈ 85 % (jamais deux places vides de suite)
                const bool bout = x < BOUT_QUAI || x > L - BOUT_QUAI;
                Objet o;
                if (bout && yachts < 2 && d() < 0.5f) { o = bateau(marina::YACHT, 1.0f + 0.05f * d(), 1 + d(), HAUT_QUAI); yachts++; }
                else if (d() < 0.55f) o = bateau(marina::VOILIER, 0.9f + (bout ? 0.5f : 0.25f) * d(), 1 + d(), HAUT_QUAI);
                else o = bateau(marina::VEDETTE, 0.56f + 0.04f * d(), 1 + d(), HAUT_QUAI);
                if (!bout && o.l > RANG1_MAX) { o.h *= RANG1_MAX / o.l; o.l = RANG1_MAX; }
                const float w = largeur(o);
                bool gene = false;
                for (float p : pp) if (std::fabs(x + w / 2 - p) < marina::PONTON_LARGEUR / 2 + 0.6f + w / 2) { x = std::max(x + 0.5f, p + marina::PONTON_LARGEUR / 2 + 0.7f); gene = true; break; }   // toujours en avant
                if (gene) continue;
                o.lat = Q0 + o.w + o.l / 2; o.rot = (d() - 0.5f) * 0.08f;   // ±2,3° (RG-02 : ±3°)
                const bool libre = !vide && !bout && d() < 0.30f;   // place vide (bateau sorti) : ≈ 13 % mesurés (jamais deux de suite)
                if (!libre) pose(x + w / 2, r0, o); else videes++;
                vide = libre;
                x += w;
            }
            r0 = r1;
        }
        const int total = nb[0] + nb[1] + nb[2];
        WFS_LOG("Marina (WFS-376) : quai d'amarrage à %.2f m au-dessus de l'eau (avant : %.2f m), %d pontons, %d bateaux à quai "
                "(%d voiliers, %d vedettes, %d yachts : %.0f %% de voiliers), coques %d blanc cassé, %d marine, %d grises, %d crème ; "
                "%d au mouillage, %zu anciens bateaux retirés, %d places vides au quai", HAUT_QUAI, hautAvant, pontons, total, nb[0], nb[1], nb[2],
                total ? 100.f * nb[0] / total : 0.f, couleurs[0], couleurs[1], couleurs[2], couleurs[3], mouillage, retires, videes);
        {   // budget (RG-10) : la fenêtre la plus chargée de 315 m le long de la route (seuil de 200 m + un bloc de 115 m : un bloc est
            // détaillé dès que son point le plus proche est à moins de 200 m de la voiture) ; passe de la scène, sans les ombres
            std::vector<std::pair<float, int>> pos;   // (mètres le long de la route, triangles en détail)
            for (const Objet& o : objets_) {
                int tr = 0;
                if (o.t == O_BATEAU_M) tr = (o.voile ? modeles_[o.roof].moyen : modeles_[o.roof].pres).triangles() + marina::trianglesAmarrage((marina::Modele)o.roof, o.w >= 0);
                else if (o.t == O_PONTON) tr = ponton_.triangles();
                else if (o.t == O_BORNE) tr = bitte_.triangles();
                else continue;
                pos.push_back({(float)o.seg * (float)SEG_M + o.along, tr});
            }
            std::sort(pos.begin(), pos.end());
            int best = 0, nbB = 0; size_t j = 0; int somme = 0;
            for (size_t i = 0; i < pos.size(); i++) {
                somme += pos[i].second;
                while (pos[i].first - pos[j].first > 315.f) somme -= pos[j++].second;
                if (somme > best) { best = somme; nbB = 0; for (size_t k = j; k <= i; k++) nbB += pos[k].second > 60 && pos[k].second != ponton_.triangles(); }
            }
            WFS_LOG("Marina (WFS-376) : fenêtre détaillée la plus chargée (315 m) : %d triangles dont %d bateaux (passe de la scène, sans ombres)", best, nbB);
        }
        WFS_LOG("Marina (WFS-376) : triangles par modèle, détaillé (amarrage compris) / moyen / loin : voilier %d / %d / %d, vedette %d / %d / %d, "
                "yacht %d / %d / %d ; ponton %d / %d, bitte %d",
                modeles_[0].pres.triangles() + marina::trianglesAmarrage(marina::VOILIER, true), modeles_[0].moyen.triangles(), modeles_[0].loin.triangles(),
                modeles_[1].pres.triangles() + marina::trianglesAmarrage(marina::VEDETTE, true), modeles_[1].moyen.triangles(), modeles_[1].loin.triangles(),
                modeles_[2].pres.triangles() + marina::trianglesAmarrage(marina::YACHT, true), modeles_[2].moyen.triangles(), modeles_[2].loin.triangles(),
                ponton_.triangles(), pontonLoin_.triangles(), bitte_.triangles());
    }

    // WFS-94 (RG-01 à RG-04) : objets de beach.corniche, marina, rochers, village (pas et tailles de decor.js). Tirage à
    // part (graine de la carte · 31 + 11) : les palmiers et parasols déjà placés ne bougent pas.
    void placeQuartiers(const MapDef& map, const std::vector<std::pair<int64_t, int64_t>>& ranges) {
        Mulberry32 D(map.seed * 31 + 11);
        auto d = [&]() { return (float)D.next(); };
        const float R = (float)RW;
        for (auto [z0, z1] : ranges) {
            const char* z = zoneId(map, z0, len_);
            if (!std::strcmp(z, "corniche")) {
                for (int64_t n = z0 + 40; n < z1; n += 160 + (int64_t)(d() * 80)) objets_.push_back({n, O_TOUR, 1, R + 22});
                for (int64_t n = z0 + 2; n < z1 - 12; n += 12 + (int64_t)(d() * 10)) if (d() > 0.25f) {
                    Objet o{n, O_VILLA, -1, R + 12 + d() * 6}; o.w = 8 + d() * 6; o.d = 8 + d() * 5; o.h = 4 + d() * 5;
                    o.roof = (int)(d() * 3); o.floors = d() < 0.4f ? 2 : 1; o.col = (int)(d() * 6); objets_.push_back(o);
                }
            } else if (!std::strcmp(z, "marina")) {
                for (int64_t n = z0 + 2; n < z1; n += 24) objets_.push_back({n, O_BORNE, 1, R + 6.5f});   // WFS-376 : bittes tous les 28,8 m
                for (int64_t n = z0 + 4; n < z1 - 6; n += 6 + (int64_t)(d() * 4)) {
                    Objet o{n, O_BATEAU, 1, R + 13 + d() * 18}; o.l = 7 + d() * 7; o.voile = d() < 0.6f; o.col = (int)(d() * 4); o.rot = (d() - 0.5f) * 0.5f;
                    objets_.push_back(o);
                }
                for (int64_t n = z0 + 2; n < z1 - 8; n += 8 + (int64_t)(d() * 4)) {
                    Objet o{n, O_VILLA, -1, R + 7}; o.w = 7 + d() * 3; o.d = 8 + d() * 3; o.h = 6 + d() * 5; o.roof = (int)(d() * 3);
                    o.floors = 2; o.col = (int)(d() * 6); objets_.push_back(o);
                }
            } else if (!std::strcmp(z, "rochers")) {
                for (int64_t n = z0 + 2; n < z1; n += 2 + (int64_t)(d() * 3)) { Objet o{n, O_ROCHER, 1, R + 6 + d() * 30}; o.h = 1 + d() * 3.5f; o.rot = d() * 6; objets_.push_back(o); }
                for (int64_t n = z0 + 1; n < z1; n += 3 + (int64_t)(d() * 3)) {
                    Objet o{n, d() < 0.75f ? O_PIN : O_ARBRE, -1, R + 6 + d() * 30}; o.h = 7 + d() * 7; o.along = (d() - 0.5f) * 3; objets_.push_back(o);
                }
                for (int64_t n = z0; n < z1; n += 3) objets_.push_back({n, O_GLISSIERE, 1, R + 1.2f});
            } else if (!std::strcmp(z, "village")) {
                for (int side : {-1, 1}) for (int64_t n = z0 + (side < 0 ? 1 : 5); n < z1 - 7; n += 7 + (int64_t)(d() * 3)) {
                    if (side > 0 && d() < 0.5f) continue;
                    Objet o{n, O_VILLA, side, side < 0 ? R + 5 + d() * 2 : R + 18 + d() * 6}; o.w = 6 + d() * 3; o.d = 7 + d() * 3; o.h = 5 + d() * 4;
                    o.roof = (int)(d() * 3); o.floors = d() < 0.6f ? 2 : 1; o.col = (int)(d() * 6); objets_.push_back(o);
                }
                for (int64_t n = z0 + 4; n < z1; n += 11 + (int64_t)(d() * 6)) {
                    Objet o{n, O_BATEAU, 1, R + 30 + d() * 10}; o.l = 5 + d() * 3; o.col = (int)(d() * 4); o.rot = 1.2f + d(); objets_.push_back(o);
                }
            }
        }
        for (Objet& o : objets_) o.seg %= len_;
        WFS_LOG("Plage : %zu objets des quartiers (villas, bateaux, rochers, bornes, glissières, pins) (WFS-94)", objets_.size());
    }

    // dessin d'un objet (DECOR de decor.js) au segment absolu a ; petits objets (bornes, glissières) seulement de près
    void dessineObjet(Track& t, const Objet& o, int64_t a, bool lod, Geo out[P_COUNT]) const {
        Geo& g = out[P_UNI];
        const MapDef& map = *t.map();
        const char* z = zoneId(map, a, len_);
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 r = fr.r * (float)o.side, f = fr.f;   // r vers l'extérieur de la route
        switch (o.t) {
        case O_VILLA: {   // boîte, 3 fenêtres par étage sur la façade côté route, toit à deux pans
            if (archi::carte::actif()) break;   // WFS-161 (accroche) : villa du kit (archi_carte.cpp) à la place de la boîte
            const float lat = o.lat + o.d / 2;
            const vec3 c = fr.o + r * lat + vec3{0, solY(z, o.side, lat) - 0.2f, 0};
            const int mur = C_MURV0 + (o.roof == 1 ? o.col : (o.col + 2) % 6);
            box(g, c, r, f, o.d / 2, o.w / 2, o.h, palUv(mur));
            for (int i = -1; i <= 1; i++) for (int fl = 0; fl < o.floors; fl++)
                box(g, c - r * (o.d / 2 + 0.02f) + f * (i * o.w * 0.3f) + vec3{0, 1.f + fl * 2.6f, 0}, r, f, 0.03f, 0.6f, 1.3f, palUv(C_VITRE));
            const vec3 t0 = c + vec3{0, o.h, 0}, A = r * (o.d * 0.53f), F = f * (o.w * 0.53f), H{0, 1.8f, 0};
            const vec2 tu = palUv(C_TOIT0 + o.roof);
            quad(g, t0 - A - F, t0 - A + F, t0 + H + F, t0 + H - F, tu); quad(g, t0 + A + F, t0 + A - F, t0 + H - F, t0 + H + F, tu);
            tri(g, t0 - A - F, t0 + H - F, t0 + A - F, palUv(mur)); tri(g, t0 + A + F, t0 + H + F, t0 - A + F, palUv(mur));
            break;
        }
        case O_TOUR: {   // WFS-371 : poste de surveillance des sauveteurs (pilotis, cabine à clin, baies côté mer, toit, échelle)
            const vec3 b = fr.o + r * o.lat + vec3{0, sableY(o.lat), 0};
            poserModele(out, mPoste_[lod ? 1 : 0], b, r, f);
            break;
        }
        case O_BORNE: if (!lod) {   // WFS-376 : bitte d'amarrage en fonte (modèle), sur le quai abaissé
            vec3 b = fr.o + r * o.lat;
            const float q = OCEAN_Y + HAUT_QUAI - fr.o.y;
            b.y = fr.o.y + (q < 0.05f ? q : 0.1f);
            poser(g, bitte_, b, f, r, 1.f, 0, 0);
        } break;
        case O_BATEAU_M: {   // WFS-376 : voilier au port, vedette ou yacht (marina_bateaux.cpp), à flot, avec ses amarres
            const vec3 Z = normalize(r * std::cos(o.rot) + f * std::sin(o.rot)), X = cross(vec3{0, 1, 0}, Z);
            vec3 c = fr.o + r * o.lat + f * o.along; c.y = OCEAN_Y;
            const marina::Bateau& B = modeles_[o.roof];
            poser(g, lod ? B.loin : o.voile ? B.moyen : B.pres, c, X, Z, o.h, o.col, o.floors);   // voile : version moyenne (PO, option A)
            if (!lod) poser(g, marina::amarrage(B, (marina::Modele)o.roof, o.h, o.w, o.d, couleursMarina()), c, X, Z, 1.f, o.col, o.floors);
            break;
        }
        case O_PONTON: {   // WFS-376 : ponton flottant perpendiculaire au quai
            vec3 c = fr.o + r * o.lat + f * o.along; c.y = OCEAN_Y;
            poser(g, lod ? pontonLoin_ : ponton_, c, cross(vec3{0, 1, 0}, r), r, 1.f, 0, 0);
            break;
        }
        case O_BATEAU: {   // coque, cabine, mât et voile (bateaux à voile 6 fois sur 10 dans la marina, barques au village)
            // WFS-139 (RG-A, RG-B) : coque posée sur l'eau (mer à altitude fixe, tirant d'eau 0,35 m), ou échouée sur le sable
            vec3 b = fr.o + r * o.lat;
            b.y = solA(a) == S_FALAISE ? OCEAN_Y - 0.35f : std::max(OCEAN_Y - 0.35f, fr.o.y + solY(z, o.side, o.lat) - 0.2f);
            const float cs = std::cos(o.rot), sn = std::sin(o.rot);
            const vec3 bf = f * cs + r * sn, br = r * cs - f * sn;   // bateau tourné de rot
            box(g, b, br, bf, o.l * 0.15f, o.l * 0.5f, 0.9f, palUv(C_COQUE0 + o.col));
            box(g, b + vec3{0, 0.9f, 0}, br, bf, o.l * 0.11f, o.l * 0.2f, 0.7f, palUv(C_CABINE));
            if (o.voile && !lod) {
                cylinder(g, b, 0.07f, o.l * 1.3f, 6, palUv(C_MAT));
                tri(g, b + vec3{0, 1.8f, 0}, b + vec3{0, o.l * 1.25f, 0}, b + vec3{0, 1.8f, 0} - bf * (o.l * 0.5f), palUv(C_VOILE));
            }
            break;
        }
        case O_ROCHER: {   // WFS-371 : bloc de calcaire taillé (même roche que le rivage, WFS-380), enfoui d'un tiers
            const vec3 b = fr.o + r * o.lat + vec3{0, solY(z, o.side, o.lat) - o.h * 0.3f, 0};
            const rivage::Maille& m = rochersRivage_[(size_t)((uint32_t)(o.rot * 1000) % 6)];
            const float cs = std::cos(o.rot), sn = std::sin(o.rot);
            const vec3 bx = r * cs + f * sn, bz = f * cs - r * sn;
            rivage::poser(m, b, bx * (o.h * 1.15f), vec3{0, o.h * 1.3f, 0}, bz * (o.h * 0.95f), ROC_TUILE, out[P_RIVAGE].v, out[P_RIVAGE].i);
            break;
        }
        case O_GLISSIERE:   // WFS-371 (R5) : lisse à double onde en volume sur 3 segments, poteaux en C tous les 4 m
            glissiere(t, (double)a * SEG, (double)(a + 3) * SEG, (float)o.side, o.lat, lod, out);
            break;
        case O_PIN: case O_ARBRE:   // WFS-383 / WFS-371 : pin d'Alep (pinAlep, appelé par buildChunk) à la place des cônes et des boules
            break;
        }
    }

    // banc d'essai : départ avancé dans une zone (WFS_DEPART, comme CarteDecor et la ville), une fois
    void collide(double, Player& p, const GameView& g) override {
        if (!active_ || !depart_) return;
        const double dd = (double)depart_ * SEG;
        p.position = g.track->wrap(p.position + dd); p.dist += dd;
        depart_ = 0;
    }

    bool remplaceSol(const GameView&) const override { return active_; }
    // WFS-248 : trottoirs de Game dessinés ici (même calcul) pour les couper sur le giratoire (ils traversaient l'anneau)
    bool remplaceTrottoir(const GameView& g) const override { return active_ && gir_.ok && !g.sceneDediee && g.player; }

    // ambiance de la plage (envFor) : brouillard plus loin de jour, nuit bleutée
    void ambiance(FrameParams& fp, const GameView& g) override {
        if (!active_ || (g.sceneDediee && !(g_vueDessus.actif && night_))) return;   // WFS-181 : vues de nuit du banc
        // Game : brouillard exponentiel 0,0009 pour la ville (fogFar 620 m du jeu web) → même rapport pour la plage
        if (!night_) {
            fp.fogColor = linHex(0xcfe3f0);
            fp.fogDensity = 0.0009f * 620.f / 950.f;
        } else {
            const float k = 2.2f;   // éclaircit les couleurs de nuit du jeu web (son étalonnage n'est pas porté)
            fp.skyTop = linHex(0x04040a) * k; fp.skyHorizon = linHex(0x2b2240) * k; fp.ground = linHex(0x0a0a10) * k;
            fp.fogColor = linHex(0x141428) * k; fp.fogDensity = 0.0009f * 620.f / 640.f;
            fp.sunDir = normalize(vec3{-0.4f, 0.8f, 0.3f}); fp.sunColor = linHex(0x8a96ff); fp.sunIntensity = 0.9f;   // lune
            fp.ambient = 0.7f; fp.exposure = 1.1f; fp.night = true; fp.shadows = false;
        }
    }

    // ---------------------------------------------------------------- WFS-180 : fêtes, jeux de plage, bateaux
    // maillages des bateaux (une fois), flotte placée sur toute la mer libre, lumières de nuit des fêtes
    void initPlage(Renderer& r, Track& t, const MapDef& map) {
        auto fait = [&](void (*f)(Geo&), Mesh& m) { Geo g; f(g); m = r.makeMesh(g.v, g.i, false); };
        fait(voilier, modeleBateau_[B_VOILIER]); fait(yacht, modeleBateau_[B_YACHT]); fait(jetski, modeleBateau_[B_JETSKI]);
        fait(paquebot, modeleBateau_[B_PAQUEBOT]); fait(sillage, sillage_);
        { Geo g; for (int k = 0; k < 10; k++) {   // faisceau : cône ouvert de 25 m, 1,8 m de rayon au bout (≈ 8°), le long de +Z
            const float a0 = 2 * PI * k / 10, a1 = 2 * PI * (k + 1) / 10;
            tri(g, {0, 0, 0}, {std::cos(a0) * 1.8f, std::sin(a0) * 1.8f, 25}, {std::cos(a1) * 1.8f, std::sin(a1) * 1.8f, 25}, {0, 0}); }
          faisceau_ = r.makeMesh(g.v, g.i, false); }
        { Geo g; cone(g, {0, 0, 0}, 0.35f, 1.f, 8, {0, 0}); cone(g, {0.15f, 0, 0.1f}, 0.2f, 0.7f, 6, {0, 0}); flamme_ = r.makeMesh(g.v, g.i, false); }
        { Geo g[P_COUNT]; poserModele(g, corniche::lentilleLyre(), {0, -0.16f, 0}, {1, 0, 0}, {0, 0, 1}); lyre_ = r.makeMesh(g[P_UNI].v, g[P_UNI].i, false); }   // WFS-371 : lentille sous la tête de la lyre (scène)
        bateaux_.clear();
        const plage::Lieux& L = plage::lieux(map, len_);
        Mulberry32 D(map.seed * 31 + 41);
        auto d = [&]() { return (float)D.next(); };
        const float R = (float)RW;
        // mer libre au large du segment n : plage sans autre branche côté mer, ou falaise côté mer
        auto large = [&](int64_t n) { const int k = formeCote(n, 1); return k == K_MER || (k == K_PLAGE && solA(n) != S_PLACE && touche_[(size_t)ix(n, 1)] > 1e8f && bordSol(t, n, 1) > 600); };
        for (int64_t n = 30; n < len_; n += 70 + (int64_t)(d() * 90)) {   // voiliers et yachts tous les 85 à 190 m
            const float u = d(), lat = R + 110 + d() * 480, rot = (d() - 0.5f) * 6.2832f, ph = d() * 6.2832f;
            if (large(n)) bateaux_.push_back({u < 0.62f ? (int)B_VOILIER : (int)B_YACHT, n, lat, rot, ph});
        }
        // un paquebot au large ; WFS-216 (RG-02) : au premier segment de mer libre à partir du tiers du tour (au tracé 2, le
        // tiers tombait hors de la mer libre : le paquebot n'était jamais posé) ; aucun tirage : les autres bateaux ne changent pas
        for (int64_t n = len_ / 3; n < len_ / 3 + len_ / 2; n += 10) if (large(n)) { bateaux_.push_back({B_PAQUEBOT, n, 1150.f, 0.3f, 0.f}); break; }
        g_bateaux = {};   // WFS-216 : banc d'essai
        for (const Bateau& b : bateaux_) {
            if (b.type == B_YACHT && (g_bateaux.yachtSeg < 0 || b.lat < g_bateaux.yachtLat)) { g_bateaux.yachtSeg = b.seg; g_bateaux.yachtLat = b.lat; }
            if (b.type == B_PAQUEBOT) { g_bateaux.paquebotSeg = b.seg; g_bateaux.paquebotLat = b.lat; }
        }
        for (const plage::Lieu& l : L.lieux) for (int k = 0; k < 2; k++)   // 2 jet-skis devant chaque lieu (4 à 10 en tout)
            if (large(l.seg)) { Bateau b{B_JETSKI, l.seg, R + 62 + k * 22 + d() * 8, 0.f, d() * 6.2832f}; b.base = l.seg; bateaux_.push_back(b); }
        // nuit : projecteur au-dessus de la scène et feu de camp (lumières des 4 plus proches, nuit.cpp)
        for (const plage::Lieu& l : L.lieux) if (l.fete) {
            lampadaires().push_back({l.seg, plage::SCENE_LAT - 3.f, 6.f, StyleLampadaire::Ville});
            lampadaires().push_back({mod(l.seg + (int64_t)(14 / SEG_M)), plage::FETE_LAT - 1, 1.2f, StyleLampadaire::Ville});
        }
        WFS_LOG("Plage (WFS-180) : %zu bateaux (voiliers, yachts, jet-skis, paquebot)", bateaux_.size());
        {   // WFS-261 (accroche) : rivage tous les 24 m là où la mer est libre (son des vagues) : pied de la falaise, bord de l'eau
            std::vector<lieux::Lieu> rivage;   // de la plage (RW + 46 : sable mouillé sous la mer), des rochers (RW + 40), quai du port
            for (int64_t n = 0; n < len_; n += 20) if (large(n)) {
                const char* z = zoneId(map, n, len_);
                const float lat = formeCote(n, 1) == K_MER ? finFalaise(t, n) : !std::strcmp(z, "rochers") ? R + 40 : !std::strcmp(z, "marina") ? R + 7.2f : R + 46;
                rivage.push_back({n, 0.f, lat, OCEAN_Y - (float)t.pose(n).y, 0});
            }
            lieux::poser("plage", lieux::VAGUES, std::move(rivage));
        }
        parois::effacer("plage");   // WFS-275 (accroche) : paroi de roche côté montagne (face raide de 3,5 m, au milieu), villas
        // WFS-278 (accroche) : la roche masque aussi le son : obstacle de la face jusqu'au bout de la pente de garrigue (RW + 90), sans
        // dépasser le bord du sol de cette branche (bordSol : 0,9 × rayon intérieur, mi-distance de la branche suivante) ; calcaire
        for (int64_t n = 0; n < len_; n++) if (formeCote(n, -1) == K_TERRE) { const float x0 = villagePerche(t, n) ? R + 22 : R + 4.6f;
            parois::declarer("plage", len_, n, -1, x0 + 1.75f, hauteurParoi(n), (float)SEG_M, std::max(3.5f, std::min(R + 90, bordSol(t, n, -1)) - x0), parois::ALPHA_PIERRE); }
        for (const Objet& o : objets_) if (o.t == O_VILLA) parois::declarer("plage", len_, o.seg, o.side, o.lat, o.h, o.w, o.d, parois::ALPHA_DUR);
    }

    // WFS-371 (D4) : laisse de mer au haut du sable mouillé (RW + 37 à 39 m) : plaques irrégulières de posidonies sèches et de
    // débris, allongées le long du rivage, en léger relief (2,5 cm) ; 0 à 2 par segment, tirées par la graine du segment
    void laisseDeMer(Track& t, int64_t a, Geo out[P_COUNT]) const {
        if (formeCote(a, 1) != K_PLAGE || solA(a) == S_PLACE || anneau(a)) return;
        const char* z = zoneId(*t.map(), a, len_);
        if (std::strcmp(z, "corniche") && std::strcmp(z, "village")) return;
        const float R = (float)RW;
        if (bordSol(t, a, 1) < R + 40 || (!touche_.empty() && touche_[(size_t)ix(a, 1)] < R + 45)) return;
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 up{0, 1, 0};
        Mulberry32 D((uint32_t)(mod(a) * 2654435761u + 99u));
        const int nb = (int)(D.next() * 3);
        for (int k = 0; k < nb; k++) {
            const float lat = R + 37.2f + (float)D.next() * 1.6f, al = ((float)D.next() - 0.5f) * (float)SEG_M, rad = 0.15f + (float)D.next() * 0.45f;
            const vec3 c = fr.o + fr.r * lat + fr.f * al + up * (sableY(lat) + 0.025f);
            vec3 p[9];
            for (int i = 0; i < 9; i++) {
                const float an = 2 * PI * i / 9, rr = rad * (0.55f + 0.45f * (float)D.next());
                p[i] = fr.o + fr.r * (lat + std::sin(an) * rr * 0.6f) + fr.f * (al + std::cos(an) * rr * 1.6f);
                p[i].y = fr.o.y + sableY(lat + std::sin(an) * rr * 0.6f) + 0.004f;
            }
            for (int i = 0; i < 9; i++) {
                vec3 b = p[i], d = p[(i + 1) % 9];
                if (cross(b - c, d - c).y < 0) std::swap(b, d);
                tri(out[P_UNI], c, b, d, palUv(C_LAISSE));
            }
        }
    }

    // décor fixe d'une fête ou d'un terrain de jeux, posé dans le morceau qui contient son segment (repère du segment)
    void decorLieux(Track& t, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const plage::Lieux& L = plage::lieux(*t.map(), len_);
        for (const plage::Lieu& l : L.lieux) {
            if (mod(a) != mod(l.seg)) continue;
            const Frame fr = frameAt(t, (double)a * SEG);
            const vec3 X = fr.r, Z = fr.f, up{0, 1, 0};
            auto S = [&](float lat, float al, float y) { return fr.o + X * lat + Z * al + up * (y + sableY(lat)); };   // sur le sable
            auto E = [&](float lat, float al, float y) { vec3 q = fr.o + X * lat + Z * al; q.y = OCEAN_Y + y; return q; };   // sur l'eau
            if (l.fete) {
                const float sl = plage::SCENE_LAT, fl = plage::FETE_LAT;
                // WFS-371 (D4) : scène d'été en vrai volume : praticables sur pieds, jupe plissée, portique en poutres treillis de
                // 29 cm, fond de scène tendu, table du DJ et platines ; enceintes de façade (caissons de basses et pavillon)
                poserModele(out, mScene_[lod ? 1 : 0], S(sl, 0, 0), X, Z);
                for (float pz : {-6.f, 6.f}) poserModele(out, mEnceinte_[lod ? 1 : 0], S(sl - 2.6f, pz, 0), X, Z);
                // guirlandes : 4 mâts de 4 m autour de la piste (20 × 12 m), ampoules tous les 0,8 m, flèche de 0,6 m
                const vec2 mats[4] = {{fl - 6, -10}, {fl + 6, -10}, {fl + 6, 10}, {fl - 6, 10}};
                for (const vec2& m : mats) poserModele(out, mMatG_, S(m.x, m.y, 0), X, Z);   // WFS-371 : mât de pin écorcé
                const int paires[6][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {0, 2}, {1, 3}};
                int k = 0;
                for (const auto& pr : paires) {
                    const vec3 A = S(mats[pr[0]].x, mats[pr[0]].y, 4.f), B = S(mats[pr[1]].x, mats[pr[1]].y, 4.f);
                    const int n = (int)(length(B - A) / 0.8f);
                    for (int i = 1; i < n; i++, k++) {
                        if ((lod || basse_) && (k & 1)) continue;   // en Basse et au loin : une ampoule sur deux (RG-C2)
                        const float u = (float)i / n;   // WFS-371 : ampoule G60 et sa douille, pendue au câble
                        poserModele(out, mAmpoule_, A + (B - A) * u - up * (2.4f * u * (1 - u)), X, up, Z, 0, P_GUIRL);
                    }
                }
                // feu de camp (cercle de pierres de 1,4 m, trois bûches) ; flamme dessinée la nuit
                // WFS-371 : galets roulés (pierres du rivage) en cercle et trois bûches écorcées en faisceau
                for (int i = 0; i < 9; i++) { const float an = 2 * PI * i / 9; const vec3 dr = X * std::cos(an * 1.7f) + Z * std::sin(an * 1.7f);
                    rivage::poser(rochersRivage_[6 + i % 4], S(fl - 1 + std::cos(an) * 0.7f, 14 + std::sin(an) * 0.7f, 0.03f), dr * 0.16f, up * 0.16f, cross(up, dr) * 0.13f, ROC_TUILE, out[P_RIVAGE].v, out[P_RIVAGE].i); }
                for (int i = 0; i < 3; i++) { const float an = 2 * PI * i / 3; const vec3 dr = normalize(X * std::cos(an) + Z * std::sin(an) - up * 0.9f);   // en faisceau : bouts hauts au centre
                    poserModele(out, mBuche_[i], S(fl - 1, 14, 0.40f) + dr * (corniche::BUCHE_L / 2), dr, normalize(cross(dr, cross(up, dr))), cross(up, dr) * -1.f, 0); }
            } else {
                const float vl = plage::VOLLEY_LAT;
                // terrain FIVB 16 × 8 m, lignes de 6 cm (règles officielles du beach-volley, art. 1.3)
                auto ligne = [&](float l0, float a0, float l1, float a1) {
                    const vec3 d = normalize(S(l1, a1, 0) - S(l0, a0, 0)), n = normalize(cross(up, d)) * 0.03f;
                    quad(out[P_UNI], S(l0, a0, 0.01f) - n, S(l1, a1, 0.01f) - n, S(l1, a1, 0.01f) + n, S(l0, a0, 0.01f) + n, palUv(C_LIGNE));
                };
                ligne(vl - 4, -8, vl - 4, 8); ligne(vl + 4, -8, vl + 4, 8); ligne(vl - 4, -8, vl + 4, -8); ligne(vl - 4, 8, vl + 4, 8);
                // filet : 8,5 m de long, 1 m de haut, bord supérieur à 2,43 m (hommes) ; poteaux de 2,55 m à 0,85 m des lignes
                const float y0 = 2.43f - sableY(vl);   // hauteur prise au centre du terrain
                quad(out[P_FILET], S(vl - 4.25f, 0, y0 - 1.f + sableY(vl) - sableY(vl - 4.25f)), S(vl + 4.25f, 0, y0 - 1.f + sableY(vl) - sableY(vl + 4.25f)),
                     S(vl + 4.25f, 0, y0 + sableY(vl) - sableY(vl + 4.25f)), S(vl - 4.25f, 0, y0 + sableY(vl) - sableY(vl - 4.25f)), {0, 0});
                box(out[P_UNI], S(vl, 0, 2.43f - 0.07f), X, Z, 4.25f, 0.01f, 0.07f, palUv(C_MUR));   // bande blanche de 7 cm
                for (float sd : {-1.f, 1.f}) cylinder(out[P_UNI], S(vl + sd * 4.85f, 0, 0), 0.05f, 2.55f, 8, palUv(C_LIGNE));
                ball(out[P_UNI], S(vl + 0.6f, 1.8f, 3.1f), {0.105f, 0.105f, 0.105f}, palUv(C_BALLON));   // ballon : 66-68 cm de tour
                // château de sable au bord de l'eau
                const vec3 cb = S((float)RW + 35.5f, -9, 0);
                cone(out[P_UNI], cb, 0.9f, 0.45f, 12, palUv(C_SABLE_M));
                for (int i = 0; i < 4; i++) { const float an = PI / 2 * i + 0.4f; cylinder(out[P_UNI], cb + vec3{std::cos(an) * 0.55f, 0.15f, std::sin(an) * 0.55f}, 0.13f, 0.32f, 8, palUv(C_SABLE_M)); }
                cylinder(out[P_UNI], cb + vec3{0, 0.35f, 0}, 0.18f, 0.35f, 8, palUv(C_SABLE_M));
                // pédalos (2,6 × 1,5 m : deux flotteurs, siège, toboggan) au bord de l'eau ; un seul en Basse
                for (int i = 0; i < (basse_ ? 1 : 2); i++) {
                    const float al = -4 + i * 3.4f, pl = (float)RW + 52;
                    for (float sd : {-0.55f, 0.55f}) box(out[P_UNI], E(pl + sd, al, -0.15f), X, Z, 0.25f, 1.3f, 0.4f, palUv(i ? C_BLEU : C_JAUNE));
                    box(out[P_UNI], E(pl, al - 0.3f, 0.25f), X, Z, 0.7f, 0.45f, 0.18f, palUv(C_GELCOAT));
                    quad(out[P_UNI], E(pl - 0.3f, al + 0.6f, 1.3f), E(pl + 0.3f, al + 0.6f, 1.3f), E(pl + 0.3f, al + 1.4f, 0.3f), E(pl - 0.3f, al + 1.4f, 0.3f), palUv(C_ROUGE));
                }
                // toboggan gonflable sur l'eau (7 m, sommet à 3,5 m) : ponton, rampe, boudins latéraux
                const float tl = (float)RW + 48, ta = 9;
                box(out[P_UNI], E(tl, ta, -0.2f), X, Z, 1.6f, 3.5f, 0.8f, palUv(C_BLEU));
                quad(out[P_UNI], E(tl - 1.2f, ta - 3.3f, 3.5f), E(tl + 1.2f, ta - 3.3f, 3.5f), E(tl + 1.2f, ta + 3.3f, 0.6f), E(tl - 1.2f, ta + 3.3f, 0.6f), palUv(C_JAUNE));
                for (float sd : {-1.35f, 1.35f}) for (int i = 0; i < 7; i++) ball(out[P_UNI], E(tl + sd, ta - 3.f + i, 3.6f - i * 0.45f), {0.3f, 0.3f, 0.5f}, palUv(C_BLEU));
                box(out[P_UNI], E(tl, ta - 3.6f, 0.6f), X, Z, 1.3f, 0.4f, 3.f, palUv(C_BLEU));   // tour d'accès
            }
        }
    }

    // repère d'un objet : axes x (droite), y (haut), z (avant), origine o
    static mat4 repere(vec3 o, vec3 x, vec3 y, vec3 z) {
        mat4 m = mat4::identity();
        const vec3 c[4] = {x, y, z, o};
        for (int j = 0; j < 4; j++) { m.at(0, j) = c[j].x; m.at(1, j) = c[j].y; m.at(2, j) = c[j].z; }
        return m;
    }
    // bateaux sur la houle (période 6 s ; pilonnement ±0,25 m, roulis ±3°, tangage ±2° pour les petits, presque rien pour
    // le paquebot), jet-skis qui longent la côte à ≈ 15 m/s ; faisceaux et flammes des fêtes la nuit
    int dessineMer(Renderer& r, Track& t, int64_t segJ, double temps, bool t2) {
        int draws = 0;
        int64_t jetProche = std::numeric_limits<int64_t>::max();   // WFS-216 : jet-ski le plus proche du joueur (banc)
        auto relatif = [&](int64_t seg) { int64_t d = ((seg - segJ) % len_ + len_) % len_; return d > len_ / 2 ? d - len_ : d; };
        for (const Bateau& b : bateaux_) {
            double sg = (double)b.seg; float sens = 1;
            if (b.type == B_JETSKI) {   // aller-retour de ±60 m le long du rivage
                const double w = 0.25, ph = temps * w + b.phase;
                sg = (double)b.base + 60.0 / SEG_M * std::sin(ph); sens = std::cos(ph) >= 0 ? 1.f : -1.f;
            }
            const int64_t rel = relatif((int64_t)std::floor(sg));
            const double portee = b.type == B_PAQUEBOT ? 2500 : 900;
            if (rel * SEG_M < -200 || rel * SEG_M > portee) continue;
            const double abs = (double)(segJ + rel) + (sg - std::floor(sg));
            t.pose((int64_t)abs - 1); t.pose((int64_t)abs + 2);
            const TrackPoint p = t.point(abs * SEG, b.lat);
            const vec3 rr{(float)std::cos(p.th), 0, (float)std::sin(p.th)}, ff{(float)std::sin(p.th), 0, (float)-std::cos(p.th)};
            const float rot = b.type == B_JETSKI ? (sens > 0 ? 0.f : PI) : b.rot;
            const vec3 z = ff * std::cos(rot) + rr * std::sin(rot);
            const float k = b.type == B_PAQUEBOT ? 0.05f : b.type == B_JETSKI ? 0.4f : 1.f;
            const float ph = (float)temps * 1.047f + b.phase;   // 2π / 6 s
            const vec3 up0{0, 1, 0}, x0 = cross(up0, z);
            const vec3 up = normalize(up0 + x0 * (0.052f * k * std::sin(ph)) + z * (0.035f * k * std::sin(ph * 1.3f + 1)));
            const vec3 x = normalize(cross(up, z)), zz = cross(x, up);
            vec3 o{(float)p.x, (t2 ? 0.f : (float)p.y) + OCEAN_Y + 0.25f * k * std::sin(ph + 0.7f), (float)p.z};
            r.draw(modeleBateau_[b.type], coqueMat_, repere(o, x, up, zz)); draws++;
            if (b.type == B_YACHT && b.seg == g_bateaux.yachtSeg) g_bateaux.yachtPos = o;              // WFS-216 : visé par le banc
            if (b.type == B_PAQUEBOT && b.seg == g_bateaux.paquebotSeg) g_bateaux.paquebotPos = o;
            if (b.type == B_JETSKI) { r.draw(sillage_, sillageMat_, repere(vec3{o.x, (t2 ? 0.f : (float)p.y) + OCEAN_Y, o.z}, cross(up0, z), up0, z)); draws++; }
            if (b.type == B_JETSKI && std::llabs(rel) < jetProche) { jetProche = std::llabs(rel); g_bateaux.jetPos = o; }
        }
        // fête la plus proche devant le joueur : lentilles colorées des lyres (jour et nuit ; WFS-371 : têtes modélisées dans la scène), faisceaux qui balaient et flamme (nuit)
        for (const plage::Lieu& l : plage::lieux(*t.map(), len_).lieux) {
            if (!l.fete) continue;
            const int64_t rel = relatif(l.seg);
            if (rel * SEG_M < -60 || rel * SEG_M > 500) continue;
            const int64_t abs = segJ + rel;
            t.pose(abs - 1); t.pose(abs + 14);
            const Frame fr = frameAt(t, (double)abs * SEG);
            const float sl = plage::SCENE_LAT;
            for (int i = 0; i < 4; i++) {
                const float al = -3.6f + 2.4f * i;
                const vec3 o = fr.o + fr.r * (sl - 2.4f) + fr.f * al + vec3{0, sableY(sl - 2.4f) + 5.6f, 0};
                const int c = ((int)(temps * 0.5) + i) % 3;
                r.draw(lyre_, lyreMat_[c], translate(o)); draws++;
                if (!night_) continue;
                const float a1 = (float)temps * 0.9f + i * 1.3f;   // balayage : vers la piste et le ciel
                const vec3 z = normalize(fr.r * (-0.6f + 0.5f * std::sin(a1)) + fr.f * (0.6f * std::cos(a1 * 0.7f)) + vec3{0, -0.55f + 0.5f * std::sin(a1 * 0.5f), 0});
                const vec3 x = normalize(cross(vec3{0, 1, 0}, z)), y = cross(z, x);
                r.draw(faisceau_, faisceauMat_[c], repere(o, x, y, z)); draws++;
            }
            if (night_) {
                const float f = 1 + 0.15f * std::sin((float)temps * 13) + 0.1f * std::sin((float)temps * 7.3f + 1);
                const vec3 o = fr.o + fr.r * (plage::FETE_LAT - 1) + fr.f * 14.f + vec3{0, sableY(plage::FETE_LAT - 1) + 0.12f, 0};
                r.draw(flamme_, flammeMat_, translate(o) * scale({1, f, 1})); draws++;
            }
        }
        return draws;
    }

    // ---------------------------------------------------------------- WFS-181 : établissements (RG-05), animaux (RG-06)
    // établissements du tracé : gardés s'ils ne touchent aucune autre branche de la route (placeLibre) ; villas, pins et
    // palmiers retirés de leur emprise ; 2 palmiers devant le casino ; lumière de nuit (nuit.cpp, sodium) aux bars et au casino
    void placerEtabs(Track& t) {
        etabs_.clear();
        if (trace::sections(t).empty() || plage::sansEtabs()) return;
        const float R = (float)RW;
        for (const plage::Etab& e : plage::etablissements(*t.map(), len_)) {
            const float demi = e.longueur / 2 + 1;
            const bool ok = e.side > 0 ? placeLibre(t, e.seg, 1, plage::BAR_LAT - 6, 16.f, demi)
                                       : placeLibre(t, e.seg, -1, R + 4, PROF_ETAB[e.type] + 4.5f, demi);
            if (ok) etabs_.push_back(e); else WFS_LOG("Plage (WFS-181) : établissement %d au segment %lld retiré (autre branche)", e.type, (long long)e.seg);
        }
        size_t o0 = objets_.size(), p0 = palms_.size();
        for (const plage::Etab& e : etabs_) {
            const int64_t w = plage::demiEtab(e);
            auto dans = [&](int64_t seg, float marge) { return plage::ecart(seg, e.seg, len_) < w + (int64_t)std::ceil(marge / SEG_M); };
            std::erase_if(objets_, [&](const Objet& o) { return o.side == e.side && o.t != O_BATEAU && o.t != O_BATEAU_M && o.t != O_PONTON && o.lat < R + 60 && dans(o.seg, std::max(o.w, o.h) * 0.5f + 2); });
            if (e.side < 0) std::erase_if(palms_, [&](const Palm& p) { return p.lat < 0 && dans(p.seg, 3); });
        }
        for (const plage::Etab& e : etabs_) {
            const int64_t m = mod(e.seg);
            if (e.type == plage::E_CASINO) for (float al : {-e.longueur / 2 - 3.f, e.longueur / 2 + 3.f})
                palms_.push_back({mod(m + (int64_t)std::lround(al / SEG_M)), -(R + 5.4f), al < 0 ? 9.5f : 10.5f, al < 0 ? 0.08f : -0.06f, al < 0 ? 1.1f : 4.2f});
            if (cuisson_) continue;   // WFS-426 : la cuisson du paquet ne déclare aucune lumière
            if (e.side > 0) lampadaires().push_back({m, plage::BAR_LAT - 2.f, 2.4f, StyleLampadaire::Ville});
            // casino : lumière du parvis au bord du trottoir (6 m de la façade) ; cafés, galerie et scooters : éclairés par
            // leurs vitrines et leur enseigne (une lumière de rue de plus surexposait leurs murs, comme ceux des villas)
            else if (e.type == plage::E_CASINO) lampadaires().push_back({m, -(R + 2.f), 6.5f, StyleLampadaire::Ville});
        }
        WFS_LOG("Plage (WFS-181) : %zu établissements posés ; %zu objets retirés de leur emprise ; %zu palmiers (avant : %zu)",
                etabs_.size(), o0 - objets_.size(), palms_.size(), p0);
    }

    // textures calculées ici (sites de textures libres bloqués par le réseau des agents, comme la roche de WFS-139 ; œuvre du
    // projet, CC0), 128 × 128, répétables : chaume (rangs de bottes, fibres le long de la pente, albédo linéaire moyen ≈ 0,30)
    // et planches de bois patiné (planches de 15 cm, joints sombres, albédo ≈ 0,24)
    static void genererMatieres(std::vector<uint8_t>& paille, std::vector<uint8_t>& bois) {
        constexpr int N = 128;
        paille.assign(N * N * 4, 255); bois.assign(N * N * 4, 255);
        auto srgb = [](float l) { l = std::clamp(l, 0.f, 1.f); return (uint8_t)std::lround(255 * (l <= 0.0031308f ? 12.92f * l : 1.055f * std::pow(l, 1 / 2.4f) - 0.055f)); };
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            const int k = (y * N + x) * 4;
            const float fib = 0.6f * bruitValeur(x * 64.f / N, y * 4.f / N, 64, 31) + 0.4f * bruitValeur(x * 16.f / N, y * 2.f / N, 16, 32);
            const float rang = (y % 16) / 15.f;   // 0 : haut d'un rang (sous le rang du dessus), 1 : bout des tiges
            const float a = 0.30f * (0.7f + 0.6f * fib) * (0.78f + 0.3f * rang) * (y % 16 == 15 ? 0.6f : 1.f);
            paille[k] = srgb(a * 1.2f); paille[k + 1] = srgb(a); paille[k + 2] = srgb(a * 0.6f);
            const int pl = y / 16, jy = y % 16;
            const float veine = 0.5f * bruitValeur(x * 4.f / N, pl * 2.3f + jy * 0.15f, 4, 40) + 0.5f * bruitValeur(x * 16.f / N, pl * 5.1f + jy * 0.4f, 16, 60);
            const float teinte = 0.85f + 0.3f * bruitValeur((float)pl + 0.5f, 0.5f, 8, 77);
            float b = 0.24f * teinte * (0.8f + 0.4f * veine);
            if (jy == 0 || (x + pl * 37) % 64 == 0) b *= 0.35f;   // joints entre planches, bouts de planches
            bois[k] = srgb(b * 1.25f); bois[k + 1] = srgb(b * 0.92f); bois[k + 2] = srgb(b * 0.62f);
        }
    }

    // WFS-371 : premier objet de chaque sorte (banc des gros plans), sur la plage du tour et loin du départ
    void noterObjetsBanc() const {
        OuObjets& b = g_objetsBanc;
        b = {};
        for (const Umbrella& u : umbrellas_) if (u.seg >= 60 && b.parasol < 0) { b.parasol = u.seg; b.parasolLat = u.lat; b.parasolAlong = u.along; }
        for (const Lampe& l : lamps_) if (l.seg >= 60 && b.lampe < 0) { b.lampe = l.seg; b.lampeCote = l.side; }
        for (const Palm& p : palms_) if (p.seg >= 60 && p.lat > 0 && b.palmier < 0) { b.palmier = p.seg; b.palmLat = p.lat; b.palmH = p.h; }
        for (const Objet& o : objets_) {
            if (o.seg < 60) continue;
            if (o.t == O_TOUR && b.poste < 0) { b.poste = o.seg; b.posteLat = o.lat; }
            if (o.t == O_GLISSIERE && b.gliss < 0) { b.gliss = o.seg; b.glissLat = o.lat; }
            if (o.t == O_ROCHER && b.rocher < 0 && o.h > 2.f && o.lat < (float)RW + 20) { b.rocher = o.seg; b.rocherLat = o.lat; b.rocherH = o.h; }
        }
        for (const plage::Etab& e : etabs_) if (e.type == plage::E_BAR && b.bar < 0) b.bar = e.seg;
        WFS_LOG("Plage (WFS-371) : %zu parasols et transats, %d bars de plage, %zu candélabres, %zu couronnes de palmiers, objets des quartiers : %d postes de secours, %d glissières, %d rochers, %d arbres devenus pins",
                umbrellas_.size(), (int)std::count_if(etabs_.begin(), etabs_.end(), [](const plage::Etab& e) { return e.type == plage::E_BAR; }), lamps_.size(), palms_.size(), (int)std::count_if(objets_.begin(), objets_.end(), [](const Objet& o) { return o.t == O_TOUR; }),
                (int)std::count_if(objets_.begin(), objets_.end(), [](const Objet& o) { return o.t == O_GLISSIERE; }),
                (int)std::count_if(objets_.begin(), objets_.end(), [](const Objet& o) { return o.t == O_ROCHER; }),
                (int)std::count_if(objets_.begin(), objets_.end(), [](const Objet& o) { return o.t == O_ARBRE; }));
    }

    // ---------------------------------------------------------------- WFS-371 : objets de la plage modélisés
    // construits une fois (processeur seul), aux vraies mesures (decor_corniche_modeles.h, tests/test_decor_corniche.cpp)
    void initModeles() {
        if (!lisse_.empty()) return;
        corniche::Couleurs c;
        c.blanc = C_MUR; c.alu = C_ALU; c.toile = C_TRANSAT; c.bois = C_MATBOIS; c.boisSombre = C_TECKF; c.planche = C_PLANCHE; c.rouge = C_TOUR;
        c.vitre = C_VITRE2; c.noir = C_TOILE; c.hp = C_HP; c.fonte = C_FONTE; c.gaine = C_GAINE; c.noix = C_NOIX; c.ecorce = C_BUCHE;
        c.sable = C_SABLE; c.pneu = C_PNEU; c.rotin = C_ROTIN;
        for (int l = 0; l < 2; l++) {
            const bool loin = l == 1;
            mParasol_[l] = corniche::parasol(c, loin); mTransat_[l] = corniche::transat(c, loin); mPaille_[l] = corniche::parasolPaille(c, loin);
            mPoste_[l] = corniche::posteSecours(c, loin); mScene_[l] = corniche::scene(c, loin); mEnceinte_[l] = corniche::enceinte(c, loin);
            mCandelabre_[l] = corniche::candelabre(c, loin);
            for (int k = 0; k < 4; k++) mGaines_[k][l] = corniche::gainesPalmier(c, (uint32_t)k + 1, loin);
        }
        mTabouret_ = corniche::tabouret(c); mTable_ = corniche::tableBasse(c); mPouf_ = corniche::pouf(c); mBouteille_ = corniche::bouteille(c);
        mPoteauGl_ = corniche::poteauGlissiere(c); mMatG_ = corniche::matGuirlande(c); mAmpoule_ = corniche::ampoule();
        for (int k = 0; k < 3; k++) { mBuche_[k] = corniche::buche(c, 11 + (uint32_t)k); mRondin_[k] = corniche::rondin(c, 21 + (uint32_t)k); }
        mComptoir_ = corniche::comptoir(c, 7.f); mEtagere_ = corniche::etagere(c, 5.2f);
        lisse_ = corniche::profilLisse();
    }
    // pose d'un modèle de la plage : origine o, axes X, Y, Z (leur longueur est l'échelle ; normales par la transposée inverse) ;
    // couleur var à la place de COUL_VAR ; part et couleur du verre éclairé (lanternes : P_NEON ; ampoules : P_GUIRL)
    void poserModele(Geo out[P_COUNT], const corniche::Modele& M, vec3 o, vec3 X, vec3 Y, vec3 Z, int var, int partNeon = P_NEON, int coulNeon = C_LAMPE) const {
        const vec3 nx = X * (1.f / std::max(dot(X, X), 1e-8f)), ny = Y * (1.f / std::max(dot(Y, Y), 1e-8f)), nz = Z * (1.f / std::max(dot(Z, Z), 1e-8f));
        auto copie = [&](const marina::Maille& m, Geo& g, int sorte) {
            const uint32_t k0 = (uint32_t)g.v.size();
            for (const marina::Sommet& v : m.v) {
                const vec3 p = o + X * v.p.x + Y * v.p.y + Z * v.p.z, n = normalize(nx * v.n.x + ny * v.n.y + nz * v.n.z);
                vec2 uv{0, 0};
                if (sorte == 0) uv = palUv(v.couleur == corniche::COUL_VAR ? var : v.couleur);
                else if (sorte == 2) uv = {(v.p.x + v.p.z) * 0.5f, std::sqrt(v.p.x * v.p.x + v.p.z * v.p.z) * 0.8f};   // chaume : fibres vers le bord
                else if (sorte == 3) uv = palUv(coulNeon);
                g.v.push_back({p.x, p.y, p.z, n.x, n.y, n.z, uv.x, uv.y});
            }
            for (uint32_t i : m.i) g.i.push_back(k0 + i);
        };
        copie(M.uni, out[P_UNI], 0); copie(M.acier, out[P_ACIER], 1); copie(M.paille, out[P_PAILLE], 2); copie(M.neon, out[partNeon], 3);
    }
    void poserModele(Geo out[P_COUNT], const corniche::Modele& M, vec3 o, vec3 X, vec3 Z, int var = 0) const { poserModele(out, M, o, X, vec3{0, 1, 0}, Z, var); }
    // lisse à double onde (3 mm, bords roulés) de s0 à s1 au côté sd, fond des ondes à |lat| = latFond ; poteaux et écarteurs tous
    // les 4 m (GLISS_PAS) ; la lisse s'efface derrière la route quand lod (au-delà de 200 m : une seule face)
    void glissiere(Track& t, double s0, double s1, float sd, float latFond, bool lod, Geo out[P_COUNT]) const {
        auto P = [&](double s, float x, float y) { TrackPoint p = t.point(s, sd * (latFond + x)); return vec3{(float)p.x, (float)p.y + y, (float)p.z}; };
        const size_t n = lisse_.size();
        for (size_t i = 0; i + 1 < n; i++) {
            const vec2 a = lisse_[i], b = lisse_[i + 1];
            quad(out[P_ACIER], P(s0, a.x, a.y), P(s0, b.x, b.y), P(s1, b.x, b.y), P(s1, a.x, a.y), {0, 0});   // face côté route
            if (!lod) quad(out[P_ACIER], P(s0, a.x + corniche::GLISS_EP, a.y), P(s1, a.x + corniche::GLISS_EP, a.y), P(s1, b.x + corniche::GLISS_EP, b.y), P(s0, b.x + corniche::GLISS_EP, b.y), {0, 0});
        }
        if (!lod) for (size_t i : {(size_t)0, n - 1})   // bords roulés : chant de 3 mm
            quad(out[P_ACIER], P(s0, lisse_[i].x, lisse_[i].y), P(s1, lisse_[i].x, lisse_[i].y), P(s1, lisse_[i].x + corniche::GLISS_EP, lisse_[i].y), P(s0, lisse_[i].x + corniche::GLISS_EP, lisse_[i].y), {0, 0});
        if (lod) return;
        const double pas = corniche::GLISS_PAS / M;
        for (double sp = std::ceil(s0 / pas) * pas; sp < s1; sp += pas) {
            const Frame fr = frameAt(t, sp);
            const TrackPoint p = t.point(sp, sd * latFond);
            const vec3 X = fr.r * sd;   // vers l'extérieur
            poserModele(out, mPoteauGl_, vec3{(float)p.x, (float)p.y, (float)p.z}, X, fr.f);
        }
    }

    void initEtabs(Renderer& r, Track& t) {
        std::vector<uint8_t> pa, bo;
        genererMatieres(pa, bo);
        pailleTex_ = r.vk().uploadTexture(pa.data(), 128, 128, true);
        boisTex_ = r.vk().uploadTexture(bo.data(), 128, 128, true);
        Material mp; mp.rough = 0.95f; mp.flags = MAT_DOUBLE | MAT_AO;   // chaume : diélectrique très rugueux
        mats_[P_PAILLE] = r.makeMaterial(mp, &pailleTex_, nullptr, nullptr);
        Material mb; mb.rough = 0.8f; mb.flags = MAT_DOUBLE | MAT_AO;    // bois brut patiné
        mats_[P_BOIS] = r.makeMaterial(mb, &boisTex_, nullptr, nullptr);
        // vitrages : de jour verre (diélectrique, rugosité 0,08 ; teinte bleu-gris qui tient lieu du reflet du ciel, comme les vitrines de commerces.cpp) ; la nuit éclairés de l'intérieur, LED blanc
        // chaud 3000 K (bars, cafés, casino) ou blanc neutre 4000 K (galerie) — DA-realisme.md : LED 3000-4000 K
        for (int k = 0; k < 2; k++) {
            Material mv; const vec3 cv = linHex(0x3b4a58); mv.color = {cv.x, cv.y, cv.z, 1}; mv.rough = 0.08f; mv.flags = MAT_DOUBLE;
            if (night_) mv.emissive = (k ? vec3{1.f, 0.82f, 0.63f} : vec3{1.f, 0.71f, 0.42f}) * 0.75f;
            mats_[k ? P_VITRINE_F : P_VITRINE] = r.makeMaterial(mv, nullptr, nullptr, nullptr);
        }
        // WFS-410 (avis de l'agent 3D, B1) : vitres des lieux comme celles du kit (archi_carte.cpp) : pièce de nuit derrière la vitre
        // (decor.glsl), lampe de 2 850 K, 31,8 cd/m², teintes et luminances variées par fenêtre ; étages 40 %, vitrines 60 % allumées
        for (int k = 0; k < 2; k++) {
            double c[3]; lumiere::couleurTemperature(2850, c);
            const float L = archi::lieux::LUMINANCE_PIECE;
            Material m; m.color = {0.03f, 0.035f, 0.04f, 1}; m.rough = 0.05f; m.flags = MAT_DOUBLE | MAT_INTERIEUR;
            m.emissive = {(float)c[0] * L, (float)c[1] * L, (float)c[2] * L};
            m.cutoff = night_ ? (k ? archi::lieux::VITRINES_ALLUMEES : archi::lieux::ETAGES_ALLUMES) : 0.f;
            mats_[k ? P_VITRE_COMMERCE : P_VITRE_ETAGE] = r.makeMaterial(m, nullptr, nullptr, nullptr);
        }
        // tubes néon du casino (rose-rouge, saturé et borné : 2,4 la nuit, 0,25 de jour)
        Material mn; const vec3 c = linHex(0xff2a55); mn.color = {c.x, c.y, c.z, 1}; mn.rough = 0.3f; mn.flags = MAT_DOUBLE;
        mn.emissive = c * (night_ ? 2.4f : 0.25f);
        mats_[P_NEONR] = r.makeMaterial(mn, nullptr, nullptr, nullptr);
        // enseignes : textes de l'atlas commun (enseignes.cpp, police du jeu), allumés la nuit
        for (const char* s : TEXTES_ETAB) atlas_.ajouter(s);
        if (atlas_.construire(r)) {
            const float em = night_ ? 1.4f : 0.f;   // WFS-590 (RG-06) : de jour, aucune enseigne allumée (avant : 0,6)
            mats_[P_TXT_CHAUD] = atlas_.materiau(r, 0xffd9a0, em);
            mats_[P_TXT_ROSE] = atlas_.materiau(r, 0xff3a6a, night_ ? 1.8f : 0.6f);
            mats_[P_TXT_FROID] = atlas_.materiau(r, 0xe6f2ff, em);
        }
        Material md; md.rough = 0.35f; md.flags = MAT_DOUBLE;   // peau mouillée du dauphin : diélectrique lisse, jamais métallique
        dauphinMat_ = r.makeMaterial(md, &palTex_, nullptr, nullptr);
        initAnimaux(r, t);
    }

    // façade : vitre (quadrilatère tourné vers la route, normale −X), bas au centre c, largeur w selon la route, hauteur h
    static void vitre(Geo& g, vec3 c, vec3 X, float w, float h) {
        const vec3 x = normalize(cross(X, vec3{0, 1, 0})) * (w / 2), y{0, h, 0}, o = c - X * 0.03f;
        quad(g, o - x, o + x, o + x + y, o - x + y, {0, 0});
    }
    // WFS-410 : corps d'un lieu sans sa façade côté route (face −r) : la façade est un mur percé posé par facadeLieu
    static void corps(Geo& g, vec3 c, vec3 r, vec3 f, float hx, float hz, float h, vec2 uv) {
        const vec3 up{0, 1, 0};
        auto P = [&](float x, float y, float z) { return c + r * x + up * y + f * z; };
        quad(g, P(-hx, 0, -hz), P(hx, 0, -hz), P(hx, h, -hz), P(-hx, h, -hz), uv);
        quad(g, P(hx, 0, -hz), P(hx, 0, hz), P(hx, h, hz), P(hx, h, -hz), uv);
        quad(g, P(hx, 0, hz), P(-hx, 0, hz), P(-hx, h, hz), P(hx, h, hz), uv);
        quad(g, P(-hx, h, -hz), P(hx, h, -hz), P(hx, h, hz), P(-hx, h, hz), uv);
    }
    // WFS-410 (RG-02, RG-03) : façade d'un lieu tournée vers la route, mur percé et menuiseries réelles de WFS-402 (préparée au
    // chargement : aucune construction en course). c : milieu du bas de la façade, X : axe latéral (vers l'extérieur de la route),
    // la façade regarde −X ; mur et tableaux couleur mur, encadrements et appuis couleur pierre ; vitres avec la pièce de nuit du kit
    // (P_VITRE_ETAGE, P_VITRE_COMMERCE). Loin (lod) : mur plein, baies peintes 1 cm devant.
    static void facadeLieu(Geo out[P_COUNT], archi::lieux::Facade f, vec3 c, vec3 X, bool lod, int mur, int pierre) {
        archi::Batiment b, v;   // b : mur et fenêtres d'étage ; v : vitrines et portes du rez-de-chaussée
        archi::lieux::construire(f, lod ? 2 : 0, b, &v);
        const vec3 z = X * -1.f, x = archi::lieux::axeFacade(z), o = c - x * (f.largeur / 2);
        const int col[archi::NB_PARTS] = {mur, pierre, -1, C_MENUIS, pierre, C_METALK, C_VOLETK, C_METALK, C_CHASSIS, mur};
        for (archi::Batiment* B : {&b, &v})
            for (int k = 0; k < archi::NB_PARTS; k++) {
                if (B->part[k].v.empty()) continue;
                archi::lieux::versMonde(B->part[k], o, x, z);
                if (k == archi::VITRE) archi::lieux::ajouter(out[B == &v ? P_VITRE_COMMERCE : P_VITRE_ETAGE], B->part[k], {0, 0}, true);
                else archi::lieux::ajouter(out[P_UNI], B->part[k], palUv(col[k]));
            }
    }
    // texte d'enseigne (atlas de enseignes.cpp) centré en c, hauteur h (réduite si plus large que wMax), lu depuis la route
    void texte(Geo& g, const char* s, vec3 c, vec3 X, float h, float wMax) const {
        const vie::Texte& T = atlas_.texte(s);
        if (!T.ok) return;
        float w = h * T.aspect;
        if (w > wMax) { h *= wMax / w; w = wMax; }
        const vec3 x = normalize(cross(X, vec3{0, 1, 0})) * (w / 2), y{0, h / 2, 0}, o = c - X * 0.04f;
        quadUv(g, o - x - y, o + x - y, o + x + y, o - x + y, {T.u0, T.v1}, {T.u1, T.v1}, {T.u1, T.v0}, {T.u0, T.v0});
    }
    // boîte texturée (uv en mètres / tuile : côtés longueur × hauteur, dessus x × z)
    static void boxUv(Geo& g, vec3 c, vec3 r, vec3 f, float hx, float hz, float h, float tuile) {
        const vec3 up{0, 1, 0};
        auto P = [&](float x, float y, float z) { return c + r * x + up * y + f * z; };
        const float k = 1 / tuile, a = 2 * hx * k, b = 2 * hz * k, v = h * k;
        quadUv(g, P(-hx, 0, -hz), P(hx, 0, -hz), P(hx, h, -hz), P(-hx, h, -hz), {0, 0}, {a, 0}, {a, v}, {0, v});
        quadUv(g, P(hx, 0, -hz), P(hx, 0, hz), P(hx, h, hz), P(hx, h, -hz), {0, 0}, {b, 0}, {b, v}, {0, v});
        quadUv(g, P(hx, 0, hz), P(-hx, 0, hz), P(-hx, h, hz), P(hx, h, hz), {0, 0}, {a, 0}, {a, v}, {0, v});
        quadUv(g, P(-hx, 0, hz), P(-hx, 0, -hz), P(-hx, h, -hz), P(-hx, h, hz), {0, 0}, {b, 0}, {b, v}, {0, v});
        quadUv(g, P(-hx, h, -hz), P(hx, h, -hz), P(hx, h, hz), P(-hx, h, hz), {0, 0}, {a, 0}, {a, b}, {0, b});
    }
    // ellipsoïde de demi-axes vectoriels (roues et carénages des scooters)
    static void ellipsoide(Geo& g, vec3 c, vec3 ax, vec3 ay, vec3 az, vec2 uv) {
        const int nu = 10, nv = 6;
        auto P = [&](int i, int j) {
            const float u = 2 * PI * i / nu, v = PI * j / nv;
            return c + ax * (std::sin(v) * std::cos(u)) + ay * std::cos(v) + az * (std::sin(v) * std::sin(u));
        };
        for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
            const vec3 a = P(i, j), b = P(i + 1, j), cc = P(i + 1, j + 1), d = P(i, j + 1);
            if (j > 0) tri(g, a, b, cc, uv);
            if (j < nv - 1) tri(g, a, cc, d, uv);
        }
    }

    // bar de plage en paillote : plancher de bois sur pilotis, poteaux de pin, toit de chaume en croupe, comptoir face à la
    // route, tabourets, enseigne « BEACH BAR », guirlande sous l'avant-toit ; transats et parasols de paille côté mer.
    // Hauteurs : comptoir 1,10 m (bar debout : 1,05-1,15 m), assise des tabourets 0,76 m, table basse 0,45 m, avant-toit 2,6 m
    // au-dessus du plancher. La variante change la pente du toit, le nombre de transats et la couleur des coussins.
    void paillote(Track& t, const plage::Etab& e, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 X = fr.r, Z = fr.f, up{0, 1, 0};
        const float L = e.longueur, D = 12.f, l0 = plage::BAR_LAT - D / 2, l1 = l0 + D;
        const float yd = sableY(l0) + 0.35f, ye = yd + 2.6f, yr = ye + 1.5f + 0.25f * (e.variante % 3);
        auto Q = [&](float lat, float al, float y) { return fr.o + X * lat + Z * al + up * y; };
        boxUv(out[P_BOIS], Q(plage::BAR_LAT, 0, yd - 0.12f), X, Z, D / 2, L / 2, 0.12f, 1.2f);   // plancher
        for (float pl : {l0 + 0.3f, plage::BAR_LAT, l1 - 0.3f}) for (float pa : {-L / 2 + 0.3f, 0.f, L / 2 - 0.3f}) {   // pilotis
            const float ys = sableY(pl) - 0.3f;   // WFS-371 : pieu de pin écorcé (rondin bosselé), Ø 18 cm
            const int k = (int)(std::fabs(pl * 7 + pa * 3)) % 3;
            poserModele(out, mRondin_[k], Q(pl, pa, ys), X * 0.18f, up * (yd - 0.12f - ys), Z * 0.18f, 0);
        }
        // toit de chaume sur l'arrière (bar couvert : 8,5 m), débord de 0,6 m ; faîtage le long de la route
        const float r0 = l0 + 3.5f - 0.6f, r1 = l1 + 0.6f, rc = (r0 + r1) / 2, hz = L / 2 - 0.5f + 0.6f, hx = (r1 - r0) / 2;
        const float hf = std::max(0.5f, hz - hx);   // demi-longueur du faîtage
        const vec3 A = Q(r0, -hz, ye), B = Q(r0, hz, ye), C = Q(r1, hz, ye), Dd = Q(r1, -hz, ye), F0 = Q(rc, -hf, yr), F1 = Q(rc, hf, yr);
        const float pente = length(vec2{hx, yr - ye}) / 2.f;   // uv : 2 m par répétition
        quadUv(out[P_PAILLE], A, B, F1, F0, {0, pente}, {hz, pente}, {hz - (hz - hf) / 2, 0}, {(hz - hf) / 2, 0});
        quadUv(out[P_PAILLE], C, Dd, F0, F1, {0, pente}, {hz, pente}, {hz - (hz - hf) / 2, 0}, {(hz - hf) / 2, 0});
        quadUv(out[P_PAILLE], B, C, F1, F1, {0, pente}, {hx, pente}, {hx / 2, 0}, {hx / 2, 0});
        quadUv(out[P_PAILLE], Dd, A, F0, F0, {0, pente}, {hx, pente}, {hx / 2, 0}, {hx / 2, 0});
        // épaisseur du chaume au bord (0,3 m)
        for (auto [p, q] : {std::pair{A, B}, std::pair{B, C}, std::pair{C, Dd}, std::pair{Dd, A}})
            quadUv(out[P_PAILLE], p - up * 0.3f, q - up * 0.3f, q, p, {0, 0.15f}, {length(vec2{q.x - p.x, q.z - p.z}) / 2, 0.15f}, {length(vec2{q.x - p.x, q.z - p.z}) / 2, 0}, {0, 0});
        for (float pl : {r0 + 0.7f, r1 - 0.7f}) for (float pa : {-L / 2 + 0.9f, -L / 6, L / 6, L / 2 - 0.9f})   // poteaux de pin Ø 16 cm (WFS-371 : rondins)
            poserModele(out, mRondin_[(int)(std::fabs(pl * 5 + pa * 11)) % 3], Q(pl, pa, yd), X * 0.16f, up * (ye - yd - 0.2f), Z * 0.16f, 0);
        boxUv(out[P_BOIS], Q(l1 - 0.3f, 0, yd), X, Z, 0.06f, L / 2 - 0.6f, 2.4f, 1.2f);   // cloison du fond (réserve)
        // comptoir de 7 m : caisson de planches, plateau de bois sombre ; étagère et bouteilles derrière
        const float lc = r0 + 1.6f;
        // WFS-371 : comptoir à lames et plateau de teck, étagère à tablettes, bouteilles de 75 cl, tabourets à pied central
        poserModele(out, mComptoir_, Q(lc + 0.06f, 0, yd), X, Z);
        poserModele(out, mEtagere_, Q(lc + 2.2f, 0, yd), X, Z);
        if (!lod) for (int k = 0; k < 12; k++) if (!(basse_ && (k & 1)))
            poserModele(out, mBouteille_, Q(lc + 2.15f + (k % 2) * 0.1f, -2.2f + k * 0.4f, yd + 1.05f + 0.011f), X, Z, k % 3 == 0 ? C_VITRE2 : k % 3 == 1 ? C_GOEL_BEC : C_COQUE0 + 2);
        // tabourets côté route : pied d'acier, assise de bois à 0,76 m (une sur deux en Basse)
        if (!lod) for (int k = 0; k < 7; k++) if (!(basse_ && (k & 1)))
            poserModele(out, mTabouret_, Q(lc - 0.75f, -3.f + k * 1.f, yd), X, Z);
        // terrasse avant (non couverte) : tables basses en teck et poufs
        if (!lod) for (int k = 0; k < 3; k++) {
            const vec3 b = Q(l0 + 1.4f, -4.f + k * 4.f, yd);
            poserModele(out, mTable_, b, X, Z);
            for (float s : {-0.85f, 0.85f}) if (!(basse_ && s > 0)) poserModele(out, mPouf_, b + Z * s, X, Z, (e.variante & 1) ? C_COUSSIN1 : C_COUSSIN0);
        }
        // enseigne : planche suspendue sous l'avant-toit, « BEACH BAR » en lettres lumineuses, face à la route
        boxUv(out[P_BOIS], Q(r0 + 0.1f, 0, ye - 0.95f), X, Z, 0.04f, 1.7f, 0.62f, 1.2f);
        texte(out[P_TXT_CHAUD], "BEACH BAR", Q(r0 + 0.06f, 0, ye - 0.64f), X, 0.44f, 3.1f);
        // guirlande d'ampoules (2700 K) le long de l'avant-toit, flèche de 0,25 m entre deux crochets de 2,8 m
        for (int k = 0; k <= (int)(2 * hz / 0.7f); k++) {
            if ((lod || basse_) && (k & 1)) continue;
            const float al = -hz + k * 0.7f, u = std::fmod(al + hz, 2.8f) / 2.8f;
            poserModele(out, mAmpoule_, Q(r0 + 0.15f, al, ye - 0.35f - 0.25f * 4 * u * (1 - u)), X, up, Z, 0, P_GUIRL);   // WFS-371 : ampoule G60
        }
        // côté mer : transats (1,9 × 0,7 m) et parasols de paille (Ø 2,4 m), sur le sable
        if (!lod) for (int k = 0; k < 3 + e.variante % 2; k++) {
            if (basse_ && (k & 1)) continue;
            const float lat = l1 + 3.f + (k % 2) * 3.5f, al = -4.5f + k * 3.f;
            const vec3 b = Q(lat, al, sableY(lat));   // WFS-371 : bain de soleil (tête vers le bar) et parasol de paille à franges
            poserModele(out, mTransat_[basse_ ? 1 : 0], b, Z, X * -1.f);
            poserModele(out, mPaille_[basse_ ? 1 : 0], b + Z * 0.9f, X, Z);
        }
    }

    // casino de station balnéaire (façade blanche d'enduit, pilastres et corniches de pierre claire, portique à 4 colonnes,
    // dôme de zinc, « CASINO » en lettres lumineuses et tubes néon le long de la corniche) : 44 × 16 m, 13 m à la corniche,
    // 11 travées de 4 m qui suivent la route. Rez-de-chaussée 5 m (baies de 2,0 × 3,4 m), étage 4 m, attique 3 m.
    void casino(Track& t, const plage::Etab& e, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const char* z = zoneId(*t.map(), a, len_);
        const float L = e.longueur, D = PROF_ETAB[plage::E_CASINO], fl = plage::FACADE_LAT, H = 13.f, bw = L / 11;
        const float y0 = solY(z, -1, fl) - 0.3f;
        const vec3 up{0, 1, 0};
        for (int k = 0; k < 11; k++) {
            const float al = -L / 2 + bw * (k + 0.5f);
            const Frame fr = frameAt(t, ((double)a + al / SEG_M) * SEG);
            const vec3 X = fr.r * -1.f, Z = fr.f;
            auto Q = [&](float lat, float y) { return fr.o + X * lat + up * y; };
            corps(out[P_UNI], Q(fl + D / 2, y0), X, Z, D / 2, bw / 2 + 0.03f, H + 0.3f, palUv(C_ENDUIT));
            box(out[P_UNI], Q(fl - 0.1f, y0) - Z * (bw / 2), X, Z, 0.14f, 0.3f, H + 0.3f, palUv(C_PIERREB));   // pilastre
            for (float yc : {5.f, 9.f}) box(out[P_UNI], Q(fl - 0.18f, y0 + yc), X, Z, 0.22f, bw / 2 + 0.04f, 0.32f, palUv(C_PIERREB));
            box(out[P_UNI], Q(fl - 0.25f, y0 + H - 0.1f), X, Z, 0.32f, bw / 2 + 0.05f, 0.45f, palUv(C_PIERREB));   // corniche
            box(out[P_UNI], Q(fl + 0.15f, y0 + H + 0.3f), X, Z, 0.15f, bw / 2 + 0.03f, 1.0f, palUv(C_PIERREB));   // balustrade
            box(out[P_NEONR], Q(fl - 0.58f, y0 + H + 0.35f), X, Z, 0.03f, bw / 2, 0.06f, {0, 0});   // néon de la corniche
            const bool porche = std::fabs(al) < 6.5f;
            // WFS-410 (RG-03) : façade de la travée percée de ses baies, menuiseries réelles (style classique : bois peint, petits
            // bois, imposte, appui de pierre à larmier) : grandes baies du rez-de-chaussée (2,0 × 3,4 m) ou portes vitrées à deux
            // vantaux sous le portique (2,4 × 3,9 m, soubassement, barres de tirage), fenêtres de l'étage (1,4 × 2,3 m) et de
            // l'attique (1,1 × 1,5 m) ; plus aucun rectangle peint
            archi::lieux::Facade f;
            f.style = archi::Style::Classique; f.graine = (uint32_t)(e.variante * 131 + k * 7 + 1);
            f.largeur = bw + 0.06f; f.y0 = 0; f.y1 = H + 0.3f;
            const float xm = f.largeur / 2;
            if (!porche) f.baies.push_back({archi::Ouverture::Fenetre, xm, 1.0f, 2.0f, 3.4f, 0.45f});
            else f.baies.push_back({archi::Ouverture::Vitrine, xm, 0.45f, 2.4f, 3.85f, 0.45f});
            f.baies.push_back({archi::Ouverture::Fenetre, xm, 6.1f, 1.4f, 2.3f, 5.32f});
            f.baies.push_back({archi::Ouverture::Fenetre, xm, 10.1f, 1.1f, 1.5f, 9.32f});
            facadeLieu(out, f, Q(fl, y0), X, lod, C_ENDUIT, C_PIERREB);
        }
        // portique : 4 colonnes de 6 m (Ø 0,7 m), entablement, « CASINO », néon ; 3 marches ; dôme de zinc sur le toit
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 X = fr.r * -1.f, Z = fr.f;
        auto Q = [&](float lat, float al, float y) { return fr.o + X * lat + Z * al + up * y; };
        const float yp = y0 + 0.45f;
        for (int k = 0; k < 3; k++) box(out[P_UNI], Q(fl - 3.6f + k * 0.35f, 0, y0 + 0.15f * k), X, Z, 0.35f + (2 - k) * 0.17f, 6.6f, 0.3f, palUv(C_PIERREB));
        box(out[P_UNI], Q(fl - 1.8f, 0, y0), X, Z, 1.8f, 6.6f, 0.45f, palUv(C_PIERREB));
        for (float pa : {-4.5f, -1.5f, 1.5f, 4.5f}) {
            box(out[P_UNI], Q(fl - 3.1f, pa, yp), X, Z, 0.45f, 0.45f, 0.3f, palUv(C_PIERREB));
            cylinder(out[P_UNI], Q(fl - 3.1f, pa, yp + 0.3f), 0.35f, 5.4f, 12, palUv(C_ENDUIT));
            box(out[P_UNI], Q(fl - 3.1f, pa, yp + 5.7f), X, Z, 0.45f, 0.45f, 0.3f, palUv(C_PIERREB));
        }
        box(out[P_UNI], Q(fl - 1.75f, 0, yp + 6.f), X, Z, 1.85f, 6.3f, 1.2f, palUv(C_ENDUIT));
        texte(out[P_TXT_ROSE], "CASINO", Q(fl - 3.62f, 0, yp + 6.6f), X, 0.85f, 8.f);
        // grande enseigne sur le toit : lettres de 1,6 m au-dessus de la balustrade, sur un bandeau de pierre
        box(out[P_UNI], Q(fl + 0.3f, 0, y0 + H + 1.3f), X, Z, 0.12f, 6.4f, 2.f, palUv(C_PIERREB));
        texte(out[P_TXT_ROSE], "CASINO", Q(fl + 0.16f, 0, y0 + H + 2.3f), X, 1.6f, 12.f);
        for (float yn : {yp + 6.04f, yp + 7.16f}) box(out[P_NEONR], Q(fl - 3.63f, 0, yn), X, Z, 0.03f, 6.2f, 0.05f, {0, 0});
        ball(out[P_UNI], Q(fl + D / 2, 0, y0 + H + 0.3f), {5.f, 4.2f, 5.f}, palUv(C_ZINC));
        cylinder(out[P_UNI], Q(fl + D / 2, 0, y0 + H + 4.3f), 0.5f, 1.4f, 8, palUv(C_ZINC));
        // candélabres du parvis (fonte peinte, 4 m)
        if (!lod) for (float pa : {-7.6f, 7.6f}) {
            cylinder(out[P_UNI], Q((float)RW + 5.f, pa, solY(z, -1, (float)RW + 5.f)), 0.09f, 4.f, 8, palUv(C_ALU));
            ball(out[P_NEON], Q((float)RW + 5.f, pa, solY(z, -1, (float)RW + 5.f) + 4.15f), {0.25f, 0.32f, 0.25f}, palUv(C_LAMPE));
        }
    }

    // bâtiment de commerce côté terre (café, galerie, location) : corps d'enduit, toit, terrasse dallée devant la façade
    // café : 12 × 9 m, 2 niveaux (7,2 m) ; vitrine de 2,6 m, store à rayures (avancée 2,2 m), tables de bistrot Ø 0,6 m à
    // 0,74 m, chaises de rotin (assise 0,45 m) ; étage : fenêtres et volets ; toit de tuiles à deux pans
    void cafe(Track& t, const plage::Etab& e, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const char* z = zoneId(*t.map(), a, len_);
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 X = fr.r * -1.f, Z = fr.f, up{0, 1, 0};
        const float L = e.longueur, D = PROF_ETAB[plage::E_CAFE], fl = plage::FACADE_LAT, H = 7.2f, y0 = solY(z, -1, fl) - 0.3f;
        auto Q = [&](float lat, float al, float y) { return fr.o + X * lat + Z * al + up * y; };
        const int mur = C_MURV0 + (e.variante % 2 ? 1 : 4);   // ocre ou jaune paille (couleurs des villas de la Corniche)
        corps(out[P_UNI], Q(fl + D / 2, 0, y0), X, Z, D / 2, L / 2, H, palUv(mur));
        const vec3 t0 = Q(fl + D / 2, 0, y0 + H), Aa = X * (D * 0.53f), Ff = Z * (L * 0.52f), Hh{0, 2.f, 0};
        quad(out[P_UNI], t0 - Aa - Ff, t0 - Aa + Ff, t0 + Hh + Ff, t0 + Hh - Ff, palUv(C_TOIT0 + 1));
        quad(out[P_UNI], t0 + Aa + Ff, t0 + Aa - Ff, t0 + Hh - Ff, t0 + Hh + Ff, palUv(C_TOIT0 + 1));
        tri(out[P_UNI], t0 - Aa - Ff, t0 + Hh - Ff, t0 + Aa - Ff, palUv(mur)); tri(out[P_UNI], t0 + Aa + Ff, t0 + Hh + Ff, t0 - Aa + Ff, palUv(mur));
        box(out[P_UNI], Q(((float)RW + 4.2f + fl) / 2, 0, y0), X, Z, (fl - (float)RW - 4.2f) / 2, L / 2, 0.35f, palUv(C_DALLE));
        {   // WFS-410 (RG-03) : façade percée : deux vitrines de la salle (soubassement, menuiserie de bois peint) séparées par un
            // trumeau de 0,4 m, porte vitrée du café (1,0 × 2,4 m) ; à l'étage, 3 fenêtres de 1,2 × 1,6 m à persiennes (style
            // méditerranéen de WFS-402 : 10 à 30 % fermées ou entrouvertes), à la place des rectangles peints et des volets en boîtes
            archi::lieux::Facade f;
            f.style = archi::Style::Mediterraneen; f.graine = (uint32_t)(a * 3 + e.variante); f.largeur = L; f.y0 = 0; f.y1 = H;
            const float lv = (L - 3.6f) / 2;   // deux vitrines de 1,0 à L − 2,2 m, trumeau de 0,4 m au milieu
            f.baies.push_back({archi::Ouverture::Vitrine, 1.0f + lv / 2, 0.75f, lv, 2.6f, 0.3f});
            f.baies.push_back({archi::Ouverture::Vitrine, 1.4f + lv * 1.5f, 0.75f, lv, 2.6f, 0.3f});
            f.baies.push_back({archi::Ouverture::Porte, L - 1.f, 0.3f, 1.f, 2.4f, 0.3f});
            for (int k = 0; k < 3; k++) f.baies.push_back({archi::Ouverture::Fenetre, L / 6 + k * L / 3, 4.6f, 1.2f, 1.6f, 3.7f});
            facadeLieu(out, f, Q(fl, 0, y0), X, lod, mur, C_PIERREB);
        }
        // store à rayures de 0,5 m (bleu ou rouge et écru), lambrequin de 0,25 m
        const int st = e.variante & 2 ? C_STORE_R : C_STORE_B;
        const int n = (int)(L / 0.5f);
        for (int k = 0; k < n; k++) {
            const float a0 = -L / 2 + k * 0.5f, a1 = a0 + 0.5f;
            const vec2 uv = palUv(k & 1 ? C_TOILE_C : st);
            quad(out[P_UNI], Q(fl, a0, y0 + 3.4f), Q(fl, a1, y0 + 3.4f), Q(fl - 2.2f, a1, y0 + 2.75f), Q(fl - 2.2f, a0, y0 + 2.75f), uv);
            quad(out[P_UNI], Q(fl - 2.2f, a0, y0 + 2.75f), Q(fl - 2.2f, a1, y0 + 2.75f), Q(fl - 2.2f, a1, y0 + 2.5f), Q(fl - 2.2f, a0, y0 + 2.5f), uv);
        }
        {   // WFS-590 (RG-02) : enseigne bandeau du café à plat sur la façade (caisson d'aluminium, face bleu marine, lettres chaudes
            // rétroéclairées la nuit), au lieu d'une plaque d'aluminium de 8 cm posée devant le mur (forme nue)
            vie::Bandeau b; b.largeur = std::min(L * 0.72f, 7.2f); b.bas = 3.5f; b.lettres = 0.60f;
            vie::enseigneBandeau(out[P_UNI], out[P_UNI], out[P_TXT_CHAUD], mobilier::repere(Q(fl, 0, y0), X * -1.f, Z), b,
                                 atlas_.texte(e.variante % 2 ? "CAFÉ DE LA PLAGE" : "CAFÉ DU PORT"), palUv(C_ALU), palUv(C_MARINE));
        }
        if (lod) return;
        // terrasse : 2 rangs de tables, sous et devant le store ; une table sur deux en Basse ; bougie la nuit
        int k = 0;
        for (float lt : {fl - 1.1f, fl - 2.7f}) for (float pa = -L / 2 + 1.2f; pa < L / 2 - 0.9f; pa += 1.8f, k++) {
            if (basse_ && (k & 1)) continue;
            const vec3 b = Q(lt, pa, solY(z, -1, lt) + 0.05f);
            cylinder(out[P_UNI], b, 0.03f, 0.72f, 6, palUv(C_ALU));
            cylinder(out[P_UNI], b + up * 0.72f, 0.3f, 0.03f, 12, palUv(C_MUR));
            for (float s : {-0.55f, 0.55f}) {
                const vec3 cp = b + Z * s;
                box(out[P_UNI], cp, X, Z, 0.21f, 0.21f, 0.45f, palUv(C_ROTIN));
                box(out[P_UNI], cp + Z * (s > 0 ? 0.19f : -0.19f) + up * 0.45f, X, Z, 0.21f, 0.025f, 0.42f, palUv(C_ROTIN));
            }
            if (night_) box(out[P_GUIRL], b + up * 0.75f, X, Z, 0.03f, 0.03f, 0.08f, {0, 0});
        }
    }
    // galerie marchande vitrée : 30 × 14 m, 6,6 m ; mur-rideau (montants d'aluminium tous les 1,5 m, traverses à 3,1 et
    // 6,0 m), auvent de 2,5 m sur poteaux, « GALERIE MARINE » ; bacs de plantes
    void galerie(Track& t, const plage::Etab& e, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const char* z = zoneId(*t.map(), a, len_);
        const float L = e.longueur, D = PROF_ETAB[plage::E_GALERIE], fl = plage::FACADE_LAT, H = 6.6f, y0 = solY(z, -1, fl) - 0.3f;
        const vec3 up{0, 1, 0};
        for (int m = 0; m < 3; m++) {   // 3 modules de 10 m qui suivent la route
            const float al = -L / 2 + 5.f + 10.f * m;
            const Frame fr = frameAt(t, ((double)a + al / SEG_M) * SEG);
            const vec3 X = fr.r * -1.f, Z = fr.f;
            auto Q = [&](float lat, float pa, float y) { return fr.o + X * lat + Z * pa + up * y; };
            corps(out[P_UNI], Q(fl + D / 2 + 0.2f, 0, y0), X, Z, D / 2, 5.03f, H, palUv(C_ENDUIT));
            {   // WFS-410 (RG-03) : galerie vitrée : 6 travées de 1,5 m (trumeaux d'enduit de 0,2 m) ; en bas, vitrines à soubassement
                // et portes vitrées d'aluminium (2,6 m), en haut une verrière fixe à petits bois d'acier (2,6 m) ; menuiseries réelles
                archi::lieux::Facade f;
                f.style = archi::Style::Industriel; f.graine = (uint32_t)(a * 5 + m); f.largeur = 10.06f; f.y0 = 0; f.y1 = H;
                for (int k = 0; k < 6; k++) {
                    const float xb = 0.53f + 0.75f + k * 1.5f;
                    f.baies.push_back({archi::Ouverture::Vitrine, xb, 0.45f, 1.3f, 2.6f, 0.45f});
                    f.baies.push_back({archi::Ouverture::Fenetre, xb, 3.3f, 1.3f, 2.5f, 3.05f});
                }
                facadeLieu(out, f, Q(fl, 0, y0), X, lod, C_ENDUIT, C_ENDUIT);
            }
            box(out[P_UNI], Q(fl - 1.25f, 0, y0 + 6.05f), X, Z, 1.25f + 0.2f, 5.03f, 0.5f, palUv(C_ENDUIT));   // auvent
            box(out[P_UNI], Q(fl - 2.3f, -4.6f, solY(z, -1, fl - 2.3f)), X, Z, 0.08f, 0.08f, y0 + 6.05f - solY(z, -1, fl - 2.3f), palUv(C_ALU));
            if (!lod && !(basse_ && (m & 1))) {
                box(out[P_UNI], Q(fl - 1.2f, 2.5f, solY(z, -1, fl - 1.2f)), X, Z, 0.4f, 0.8f, 0.5f, palUv(C_ALU));
                ball(out[P_UNI], Q(fl - 1.2f, 2.5f, solY(z, -1, fl - 1.2f) + 0.75f), {0.5f, 0.45f, 0.8f}, palUv(C_FEUILLE));
            }
            if (m == 1) texte(out[P_TXT_FROID], "GALERIE MARINE", Q(fl - 2.71f, 0, y0 + 6.3f), X, 0.4f, 7.f);
        }
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 X = fr.r * -1.f, Z = fr.f;
        for (float s : {-1.f, 1.f}) box(out[P_UNI], fr.o + X * (fl + D / 2) + Z * (s * L / 2) + up * y0, X, Z, D / 2 + 0.2f, 0.25f, H + 0.1f, palUv(C_ENDUIT));
    }
    // scooter de 125 cm³ à petites roues (Vespa Primavera 125, fiche Piaggio : 1 852 × 735 mm, selle à 790 mm, empattement
    // 1 334 mm, roues de 12 pouces : jante 305 mm + pneu 110/70 → Ø 0,46 m) : 1,852 m hors tout (roue avant +0,897, carénage −0,955) ; base au sol, avant selon fw, droite selon rt
    static void scooter(Geo& g, vec3 b, vec3 fw, vec3 rt, int col) {
        const vec3 up{0, 1, 0};
        for (float s : {-0.667f, 0.667f}) ellipsoide(g, b + fw * s + up * 0.23f, rt * 0.06f, up * 0.23f, fw * 0.23f, palUv(C_PNEU));
        box(g, b + up * 0.26f, rt, fw, 0.17f, 0.36f, 0.06f, palUv(col));                       // plancher
        ellipsoide(g, b - fw * 0.495f + up * 0.52f, rt * 0.33f, up * 0.24f, fw * 0.46f, palUv(col));   // carénage arrière (bout à −0,955 m)
        box(g, b - fw * 0.36f + up * 0.70f, rt, fw, 0.16f, 0.33f, 0.09f, palUv(C_SELLE));      // selle (dessus à 0,79 m)
        box(g, b + fw * 0.43f + up * 0.25f, rt, fw, 0.25f, 0.06f, 0.7f, palUv(col));            // tablier
        ellipsoide(g, b + fw * 0.64f + up * 0.48f, rt * 0.1f, up * 0.1f, fw * 0.2f, palUv(col));    // garde-boue avant
        box(g, b + fw * 0.5f + up * 0.95f, rt, fw, 0.3675f, 0.06f, 0.12f, palUv(col));         // guidon (largeur 0,735 m)
    }
    // location de scooters : boutique de 10 × 7 m (4,2 m), vitrine, rideau de fer roulé, enseigne ; 6 scooters garés devant
    void scooters(Track& t, const plage::Etab& e, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const char* z = zoneId(*t.map(), a, len_);
        const Frame fr = frameAt(t, (double)a * SEG);
        const vec3 X = fr.r * -1.f, Z = fr.f, up{0, 1, 0};
        const float L = e.longueur, D = PROF_ETAB[plage::E_SCOOTERS], fl = plage::FACADE_LAT, y0 = solY(z, -1, fl) - 0.3f;
        auto Q = [&](float lat, float al, float y) { return fr.o + X * lat + Z * al + up * y; };
        corps(out[P_UNI], Q(fl + D / 2, 0, y0), X, Z, D / 2, L / 2, 4.5f, palUv(C_MURV0 + 3));
        box(out[P_UNI], Q(fl - 0.05f, 0, y0 + 4.5f), X, Z, 0.12f, L / 2 + 0.05f, 0.25f, palUv(C_MUR));
        {   // WFS-410 (RG-03) : boutique : deux vitrines d'aluminium à soubassement (2,6 m) de part et d'autre de la porte vitrée
            archi::lieux::Facade f;
            f.style = archi::Style::Industriel; f.graine = (uint32_t)(a * 7 + e.variante); f.largeur = L; f.y0 = 0; f.y1 = 4.5f;
            const float lv = (L - 1.4f - 1.4f - 0.4f) / 2;   // vitrines de part et d'autre de la porte (1,4 m), trumeaux de 0,2 m
            f.baies.push_back({archi::Ouverture::Vitrine, 0.7f + lv / 2, 0.45f, lv, 2.6f, 0.45f});
            f.baies.push_back({archi::Ouverture::Vitrine, L / 2, 0.45f, 1.4f, 2.6f, 0.45f});
            f.baies.push_back({archi::Ouverture::Vitrine, L - 0.7f - lv / 2, 0.45f, lv, 2.6f, 0.45f});
            facadeLieu(out, f, Q(fl, 0, y0), X, lod, C_MURV0 + 3, C_MURV0 + 3);
        }
        box(out[P_UNI], Q(fl - 0.12f, 0, y0 + 3.05f), X, Z, 0.12f, L / 2 - 0.6f, 0.35f, palUv(C_GLISS));   // rideau roulé
        {   // WFS-590 (RG-02) : enseigne bandeau de la boutique (caisson d'aluminium, face anthracite), au-dessus du coffre du rideau
            vie::Bandeau b; b.largeur = L - 1.4f; b.hauteur = 0.75f; b.bas = 3.5f; b.lettres = 0.62f;
            vie::enseigneBandeau(out[P_UNI], out[P_UNI], out[P_TXT_FROID], mobilier::repere(Q(fl, 0, y0), X * -1.f, Z), b,
                                 atlas_.texte("LOCATION SCOOTERS"), palUv(C_ALU), palUv(C_METALK));
        }
        box(out[P_UNI], Q(((float)RW + 4.2f + fl) / 2, 0, y0), X, Z, (fl - (float)RW - 4.2f) / 2, L / 2 + 1.f, 0.35f, palUv(C_DALLE));
        if (lod) return;
        static const int COUL[4] = {C_SCOOT0, C_SCOOT1, C_SCOOT2, C_SCOOT3};
        for (int k = 0; k < 6; k++) {
            if (basse_ && (k & 1)) continue;
            const float an = 0.45f + 0.08f * ((k * 7 + e.variante) % 3), pa = -L / 2 + 1.f + k * 1.6f;   // garés en épi, vers la route
            const vec3 fw = normalize(X * -std::cos(an) + Z * std::sin(an)), rt = normalize(cross(fw, up));
            scooter(out[P_UNI], Q(fl - 2.4f, pa, solY(z, -1, fl - 2.4f) + 0.05f), fw, rt, COUL[(k + e.variante + k / 2) % 4]);
        }
    }

    void decorEtabs(Track& t, int64_t a, bool lod, Geo out[P_COUNT]) const {
        for (const plage::Etab& e : etabs_) {
            if (mod(a) != mod(e.seg)) continue;
            switch (e.type) {
            case plage::E_BAR: paillote(t, e, a, lod, out); break;
            case plage::E_CASINO: casino(t, e, a, lod, out); break;
            case plage::E_CAFE: cafe(t, e, a, lod, out); break;
            case plage::E_GALERIE: galerie(t, e, a, lod, out); break;
            default: scooters(t, e, a, lod, out); break;
            }
        }
    }

    // ---------------------------------------------------------------- animaux (RG-06, RG-C4)
    // poses figées .wfa (assets/world/animaux, voir convertir_animaux.py) : mouette (goéland leucophée, 8 phases du
    // battement, plané, posé ; envergure 1,40 m, longueur 0,62 m) et dauphin commun (2,30 m). Teintes : palette.
    bool chargerAnimal(Renderer& r, const char* chemin, std::vector<Mesh>& poses) {
        std::vector<uint8_t> d;
        if (!readAsset(chemin, d) || d.size() < 12 || std::memcmp(d.data(), "WFA1", 4)) { WFS_ERR("Animal illisible : %s", chemin); return false; }
        uint32_t np = 0, nv = 0; std::memcpy(&np, &d[4], 4); std::memcpy(&nv, &d[8], 4);
        if (np == 0 || np > 32 || nv == 0 || nv > 200000 || nv % 3 || d.size() < 12 + (size_t)nv + (size_t)np * nv * 24) { WFS_ERR("Animal invalide : %s", chemin); return false; }
        static const int COUL[6] = {C_GOEL_BLANC, C_GOEL_GRIS, C_GOEL_NOIR, C_GOEL_BEC, C_DAUPH_DOS, C_DAUPH_VENTRE};
        std::vector<uint32_t> idx(nv);
        for (uint32_t i = 0; i < nv; i++) idx[i] = i;
        for (uint32_t p = 0; p < np; p++) {
            std::vector<Vertex> v(nv);
            const uint8_t* src = d.data() + 12 + nv + (size_t)p * nv * 24;
            for (uint32_t i = 0; i < nv; i++) {
                float f[6]; std::memcpy(f, src + (size_t)i * 24, 24);
                const vec2 uv = palUv(COUL[std::min<int>(d[12 + i], 5)]);
                v[i] = {f[0], f[1], f[2], f[3], f[4], f[5], uv.x, uv.y};
            }
            poses.push_back(r.makeMesh(v, idx, false));
        }
        return true;
    }
    void initAnimaux(Renderer& r, Track& t) {
        oiseaux_.clear(); dauphins_.clear();
        if (trace::sections(t).empty() || plage::sansEtabs()) return;
        if (!chargerAnimal(r, "world/animaux/mouette.wfa", mouette_) || mouette_.size() < 10) return;
        if (!chargerAnimal(r, "world/animaux/dauphin.wfa", dauphin_)) dauphin_.clear();
        { Geo g; eau::eclaboussure(g); ecume_ = r.makeMesh(g.v, g.i, false); }   // écume des sauts (WFS-380 : dentelle, bord fondu)
        const MapDef& map = *t.map();
        Mulberry32 D(map.seed * 31 + 47);
        auto d = [&]() { return (float)D.next(); };
        const float R = (float)RW;
        // mouettes en vol au-dessus du rivage : cercles de 10 à 30 m, 8 à 20 m au-dessus de l'eau, 9 à 12 m/s (vol de croisière
        // des goélands, C. J. Pennycuick, « Bird Flight Performance », 1989), toujours à plus de 12 m de la chaussée
        auto groupe = [&](int64_t seg, int n) {
            for (int k = 0; k < n; k++) {
                Oiseau o; o.seg = mod(seg + (int64_t)((d() - 0.5f) * 40)); o.rayon = 10 + d() * 20;
                o.lat = R + 12 + o.rayon + d() * 25; o.alt = 8 + d() * 12; o.phase = d() * 6.2832f; o.sens = d() < 0.5f ? 1.f : -1.f;
                o.vitesse = 9 + d() * 3; oiseaux_.push_back(o);
            }
        };
        for (const plage::Etab& e : etabs_) if (e.type == plage::E_BAR) groupe(e.seg, 3);
        for (const plage::Lieu& l : plage::lieux(map, len_).lieux) groupe(l.seg, 2);
        // posées sur les gros rochers de la côte rocheuse (un sur trois, 12 au plus), sur le sommet du rocher
        int nr = 0;
        for (const Objet& o : objets_) {
            if (o.t != O_ROCHER || o.h < 2.f || nr >= 12 || d() > 0.34f) continue;
            // dessus du rocher (boule de demi-hauteur 0,7 h, enterrée de 0,3 h) ; seulement s'il dépasse ses voisins (les rochers
            // se chevauchent : sinon la mouette serait cachée dans un plus gros)
            const float haut = solY(zoneId(map, o.seg, len_), 1, o.lat) + 0.4f * o.h;
            bool cache = false;
            for (const Objet& v : objets_) {
                if (&v == &o || v.t != O_ROCHER || plage::ecart(v.seg, o.seg, len_) > 6) continue;
                const float dl = v.lat - o.lat, da = (float)plage::ecart(v.seg, o.seg, len_) * (float)SEG_M;
                if (dl * dl + da * da < 1.44f * v.h * v.h && solY(zoneId(map, v.seg, len_), 1, v.lat) + 0.4f * v.h > haut - 0.3f) { cache = true; break; }
            }
            if (cache) continue;
            Oiseau b; b.seg = o.seg; b.lat = o.lat; b.pose = true; b.phase = d() * 6.2832f; b.yaw = d() * 6.2832f;
            b.alt = haut;
            oiseaux_.push_back(b); nr++;
            if (nr % 4 == 1) groupe(o.seg, 1);
        }
        if (basse_) { int k = 0; std::erase_if(oiseaux_, [&](const Oiseau&) { return (k++ & 1) != 0; }); }   // Basse : une sur deux
        // 2 dauphins au large (150 m du rivage), devant un bar de plage (ou la première fête), sur une mer libre
        int64_t sd = -1, loin = -1;   // bar le plus loin des fêtes et des jeux (pédalos, toboggan)
        for (const plage::Etab& e : etabs_) if (e.type == plage::E_BAR) {
            int64_t m = INT64_MAX;
            for (const plage::Lieu& l : plage::lieux(map, len_).lieux) m = std::min(m, plage::ecart(e.seg, l.seg, len_));
            if (m > loin) { loin = m; sd = e.seg; }
        }
        if (sd < 0 && !plage::lieux(map, len_).lieux.empty()) sd = plage::lieux(map, len_).lieux.front().seg;
        if (sd >= 0 && !dauphin_.empty() && formeCote(sd, 1) == K_PLAGE && touche_[(size_t)ix(sd, 1)] > 1e8f) {
            dauphins_.push_back({sd, R + 150, 0.f}); dauphins_.push_back({sd, R + 152.5f, 0.35f});
        }
        g_animaux.dauphinSeg = dauphins_.empty() ? -1 : sd; g_animaux.dauphinLat = R + 151;
        g_animaux.rocherSeg = -1;
        for (const Oiseau& o : oiseaux_) if (o.pose) { g_animaux.rocherSeg = o.seg; g_animaux.rocherLat = o.lat; g_animaux.rocherY = o.alt; break; }
        WFS_LOG("Plage (WFS-181) : %zu mouettes (%d posées), %zu dauphins", oiseaux_.size(),
                (int)std::count_if(oiseaux_.begin(), oiseaux_.end(), [](const Oiseau& o) { return o.pose; }), dauphins_.size());
    }
    // vol : cercle à vitesse constante, virage incliné (tan φ = v² / (g R)), battements à 2,8 Hz (goéland : 2,5-3 Hz) pendant
    // 2,2 s puis plané ; posées : la tête (le corps) tourne lentement. Dauphins : saut balistique toutes les 11 s, sortie à
    // 5,4 m/s vers le haut et 5 m/s en avant (1,5 m de haut, 5,5 m de long, 1,1 s en l'air), corps dans l'axe de la vitesse,
    // écume à la sortie et à l'entrée. Rien n'est dessiné à plus de 450 m (900 m pour les dauphins).
    int dessineAnimaux(Renderer& r, Track& t, int64_t segJ, double temps) {
        int draws = 0;
        auto relatif = [&](int64_t seg) { int64_t dd = ((seg - segJ) % len_ + len_) % len_; return dd > len_ / 2 ? dd - len_ : dd; };
        const vec3 up{0, 1, 0};
        const float tt = (float)temps;
        for (const Oiseau& o : oiseaux_) {
            const int64_t rel = relatif(o.seg);
            if (rel * SEG_M < -80 || rel * SEG_M > 450) continue;
            const int64_t abs = segJ + rel;
            t.pose(abs - 1); t.pose(abs + 2);
            const Frame fr = frameAt(t, (double)abs * SEG);
            if (o.pose) {
                const float yaw = o.yaw + 0.5f * std::sin(tt * 0.25f + o.phase) + 0.25f * std::sin(tt * 0.61f + 2 * o.phase);
                const vec3 z = fr.r * std::sin(yaw) + fr.f * std::cos(yaw), p = fr.o + fr.r * o.lat + up * o.alt;
                r.draw(mouette_[9], mats_[P_UNI], repere(p, cross(up, z), up, z)); draws++;
                continue;
            }
            const float th = o.phase + o.sens * o.vitesse / o.rayon * tt;
            const vec3 c = fr.o + fr.r * o.lat;
            vec3 p = c + (fr.r * std::cos(th) + fr.f * std::sin(th)) * o.rayon;
            p.y = OCEAN_Y + o.alt + 0.8f * std::sin(0.3f * tt + o.phase);
            const vec3 z = normalize((fr.r * -std::sin(th) + fr.f * std::cos(th)) * o.sens);
            const float phi = std::atan(o.vitesse * o.vitesse / (9.81f * o.rayon));
            vec3 vc = c - p; vc.y = 0; vc = normalize(vc);
            const vec3 u = normalize(up * std::cos(phi) + vc * std::sin(phi)), x = normalize(cross(u, z)), y = cross(z, x);
            const float cyc = std::fmod(tt + o.phase * 1.7f, 7.f);
            const int idx = cyc < 2.2f ? (int)(std::fmod(tt * 2.8f + o.phase, 1.f) * 8) % 8 : 8;
            r.draw(mouette_[idx], mats_[P_UNI], repere(p, x, y, z)); draws++;
        }
        for (const Dauphin& dp : dauphins_) {
            const int64_t rel = relatif(dp.seg);
            if (rel * SEG_M < -100 || rel * SEG_M > 900) continue;
            const double tc = temps + dp.decal;
            const float tl = (float)std::fmod(tc, (double)plage::DAUPHIN_P);
            if (tl > plage::DAUPHIN_T + 0.6f) continue;
            const int64_t k = (int64_t)std::floor(tc / plage::DAUPHIN_P);
            const float base = (float)(((k * 7) % 9 + 9) % 9 - 4) * 6.f;   // chaque saut ailleurs, sur ± 24 m
            const int64_t abs = segJ + rel;
            t.pose(abs - 30); t.pose(abs + 30);
            const Frame fr = frameAt(t, (double)abs * SEG);
            auto Pt = [&](float al, float y) { vec3 q = fr.o + fr.r * dp.lat + fr.f * al; q.y = OCEAN_Y + y; return q; };
            const float vy0 = 9.81f * plage::DAUPHIN_T / 2, vx = 5.f, x0 = base - vx * plage::DAUPHIN_T / 2;
            if (tl <= plage::DAUPHIN_T) {
                const float yc = -0.3f + vy0 * tl - 4.905f * tl * tl, vy = vy0 - 9.81f * tl;
                const float pitch = std::atan2(vy, vx);
                const vec3 z = normalize(fr.f * std::cos(pitch) + up * std::sin(pitch)), x = normalize(cross(up, z)), y = cross(z, x);
                r.draw(dauphin_[0], dauphinMat_, repere(Pt(x0 + vx * tl, yc), x, y, z)); draws++;
            }
            for (int s = 0; s < 2; s++) {   // écume : sortie (0-0,5 s), entrée (T-0,05 à T+0,6 s)
                const float age = s ? tl - (plage::DAUPHIN_T - 0.05f) : tl;
                if (age < 0 || age > (s ? 0.65f : 0.5f)) continue;
                const float rad = 0.4f + 1.8f * age;
                r.draw(ecume_, eclabMat_, translate(Pt(s ? x0 + vx * plage::DAUPHIN_T : x0, 0.02f)) * scale({rad, eau::hauteurGerbe(age), rad})); draws++;   // WFS-401 : gerbe
            }
        }
        return draws;
    }

    // géométrie d'un morceau (segments [c·CH, (c+1)·CH)) — appelée en parallèle, lit seulement la piste
    // profil de la voûte du tunnel (lat, y), du pied du piédroit droit au pied du piédroit gauche
    static int profilVoute(vec2 pts[24]) {
        int n = 0;
        pts[n++] = {TUNNEL_W, 0.f};
        for (int k = 0; k <= 16; k++) {
            const float f = PI * k / 16;
            pts[n++] = {TUNNEL_W * std::cos(f), TUNNEL_PIED + (TUNNEL_H - TUNNEL_PIED) * std::sin(f)};
        }
        pts[n++] = {-TUNNEL_W, 0.f};
        return n;
    }

    // WFS-139 (RG-01) : décor d'un segment du tracé 2 : glissière (côté mer), muret (au-dessus d'une autre branche), voûte,
    // luminaires et têtes du tunnel, îlot du rond-point, feu tricolore et rue transversale du carrefour
    void decorFalaise(Track& t, int64_t a, bool lod, Geo out[P_COUNT]) const {
        const double s0 = (double)a * SEG, s1 = (double)(a + 1) * SEG;
        auto P = [&](double s, float lat, float y) { TrackPoint p = t.point(s, lat); return vec3{(float)p.x, (float)p.y + y, (float)p.z}; };
        const float v0 = (float)std::fmod((double)a * SEG_M, 400.0) / ROC_TUILE, v1 = v0 + (float)SEG_M / ROC_TUILE;
        for (int side : {-1, 1}) {
            const int k = formeCote(a, side);
            const float sd = (float)side;
            if (k == K_MER && GLISS_LAT + 0.3f < std::min(bordSol(t, a, side), bordSol(t, a + 1, side))) {
                // glissière métallique à double onde (glissière simple GS, NF EN 1317) : WFS-371 (R5) : lisse de 3 mm en volume, bords
                // roulés, poteaux en C 100 et écarteurs tous les 4 m (decor_corniche_modeles.h)
                glissiere(t, s0, s1, sd, GLISS_LAT, lod, out);
            }
            if (k == K_PENTE && autreY_[(size_t)ix(a, side)] < (float)t.pose(a).y - 2 && (float)RW + 4.6f < bordSol(t, a, side)) {
                // muret de pierre (parapet maçonné 0,6 m au-dessus de l'accotement, 0,4 m d'épaisseur) au bord d'une pente
                const float l0 = (float)RW + 4.1f, l1 = l0 + 0.4f;
                const vec3 a0 = P(s0, sd * l0, 0.1f), a1 = P(s0, sd * l0, 0.7f), a2 = P(s0, sd * l1, 0.7f), a3 = P(s0, sd * l1, -0.4f);
                const vec3 b0 = P(s1, sd * l0, 0.1f), b1 = P(s1, sd * l0, 0.7f), b2 = P(s1, sd * l1, 0.7f), b3 = P(s1, sd * l1, -0.4f);
                quadUv(out[P_ROC], a0, a1, b1, b0, {0, v0}, {0.15f, v0}, {0.15f, v1}, {0, v1});
                quadUv(out[P_ROC], a1, a2, b2, b1, {0.15f, v0}, {0.25f, v0}, {0.25f, v1}, {0.15f, v1});
                quadUv(out[P_ROC], a2, a3, b3, b2, {0.25f, v0}, {0.52f, v0}, {0.52f, v1}, {0.25f, v1});
            }
        }
        if (solA(a) == S_TUNNEL) {
            vec2 pts[24]; const int n = profilVoute(pts);
            float u = 0;
            for (int i = 0; i + 1 < n; i++) {   // voûte brute, taillée dans la roche
                const float l = length(pts[i + 1] - pts[i]);
                quadUv(out[P_VOUTE], P(s0, pts[i].x, pts[i].y), P(s1, pts[i].x, pts[i].y), P(s1, pts[i + 1].x, pts[i + 1].y), P(s0, pts[i + 1].x, pts[i + 1].y),
                       {u / ROC_TUILE, v0}, {u / ROC_TUILE, v1}, {(u + l) / ROC_TUILE, v1}, {(u + l) / ROC_TUILE, v0});
                u += l;
            }
            // luminaires sodium (≈ 1,2 m) sous la voûte : zone d'entrée (50 m après chaque tête) renforcée, deux rangées
            // tous les 3,6 m ; intérieur : une rangée tous les 8,4 m (CIE 88:2004 : zone de seuil plus éclairée)
            const int64_t dEntree = mod(a) - mod(tunDeb_), dSortie = mod(tunFin_) - 1 - mod(a);
            const bool seuil = dEntree < 42 || dSortie < 42;
            for (int side : {-1, 1}) {
                if (!(seuil ? a % 3 == 0 : (side > 0 && a % 7 == 0))) continue;
                const float f = side > 0 ? 0.62f : PI - 0.62f, lat = 0.97f * TUNNEL_W * std::cos(f), y = TUNNEL_PIED + (TUNNEL_H - TUNNEL_PIED) * std::sin(f) - 0.15f;
                const Frame fr = frameAt(t, s0);
                box(out[P_SODIUM], P(s0, lat, y), fr.r, fr.f, 0.14f, 0.6f, 0.1f, {0, 0});
            }
            // têtes du tunnel : paroi de roche entre la voûte et un rectangle de 2 × MASSIF_L par MASSIF_H
            for (int bout : {0, 1}) {
                if (bout == 0 ? mod(a) != mod(tunDeb_) : mod(a + 1) != mod(tunFin_)) continue;
                const double s = bout ? s1 : s0;
                // contour : côté mer à MASSIF_H, sommet au-dessus de la voûte, côté montagne plus haut (pente du massif)
                const vec2 Rp[5] = {{MASSIF_L, 0}, {MASSIF_L, MASSIF_H}, {0, MASSIF_H + 2}, {-MASSIF_L, MASSIF_H + MASSIF_MONT}, {-MASSIF_L, 0}};
                float tot = 0; for (int j = 0; j < 4; j++) tot += length(Rp[j + 1] - Rp[j]);
                auto bord = [&](float q) {   // point du contour à la fraction q de sa longueur
                    float d = q * tot;
                    for (int j = 0; j < 4; j++) { const float l = length(Rp[j + 1] - Rp[j]); if (d <= l) return Rp[j] + (Rp[j + 1] - Rp[j]) * (d / l); d -= l; }
                    return Rp[4];
                };
                float arc = 0, cum[24] = {};
                for (int i = 0; i + 1 < n; i++) { arc += length(pts[i + 1] - pts[i]); cum[i + 1] = arc; }
                for (int i = 0; i + 1 < n; i++) {
                    const vec2 q0 = bord(cum[i] / arc), q1 = bord(cum[i + 1] / arc);
                    quadUv(out[P_ROC], P(s, pts[i].x, pts[i].y), P(s, pts[i + 1].x, pts[i + 1].y), P(s, q1.x, q1.y), P(s, q0.x, q0.y),
                           vec2{pts[i].x, pts[i].y} / ROC_TUILE, vec2{pts[i + 1].x, pts[i + 1].y} / ROC_TUILE, q1 / ROC_TUILE, q0 / ROC_TUILE);
                }
            }
        }
        if (!gir_.ok && rpEntree_ >= 0 && mod(a) == mod(rpEntree_)) {   // WFS-248 : remplacé par le cédez-le-passage du giratoire ;   // WFS-223 (RG-02) : ligne de cédez-le-passage (T'2) à l'entrée de
            // l'anneau : traits de 0,50 m, intervalles de 0,50 m, 0,50 m d'épaisseur, enduit blanc (albédo 0,74)
            const Pose& p0 = t.pose(a); const Pose& p1 = t.pose(a + 1);
            auto L = [&](const Pose& q, float x) { return vec3{(float)(q.x + std::cos(q.th) * x), (float)q.y + 0.016f, (float)(q.z + std::sin(q.th) * x)}; };
            const float R = (float)RW, e = 0.5f / (float)SEG_M;
            for (float x = -R + 0.25f; x + 0.5f <= R - 0.2f; x += 1.0f) {
                const vec3 a0 = L(p0, x), a1 = L(p0, x + 0.5f), b0 = a0 + (L(p1, x) - a0) * e, b1 = a1 + (L(p1, x + 0.5f) - a1) * e;
                quad(out[P_UNI], a0, b0, b1, a1, palUv(C_ENDUIT));
            }
        }
        if (rpSeg_ >= 0 && mod(a) == mod(rpSeg_)) {   // îlot du rond-point : gazon, ancre géante, trois palmiers
            const Pose& p = t.pose(a);
            const double c = t.segAt(a).curve, rr = SEG_M / (std::abs(c) * CURVE_K), kc = c > 0 ? 1 : -1;
            // WFS-248 : centre et îlot (8 m, bordure et gazon) de l'ouvrage reconstruit ; repli : îlot de WFS-139
            const vec3 ctr = gir_.ok ? gir_.c : vec3{(float)(p.x + std::cos(p.th) * rr * kc), (float)p.y, (float)(p.z + std::sin(p.th) * rr * kc)};
            const float ri = gir_.ok ? giratoire::R_ILOT : (float)(rr - RW - 4) - 0.1f;   // bord intérieur du trottoir de l'anneau
            const float hI = gir_.ok ? giratoire::H_BORDURE : 0.25f;
            if (ri > 1.f) {
                if (!gir_.ok) {
                    cylinder(out[P_UNI], ctr, ri, 0.25f, 20, palUv(C_PROM));   // bordure
                    for (int k = 0; k < 20; k++) {   // gazon
                        const float a0 = 2 * PI * k / 20, a1 = 2 * PI * (k + 1) / 20;
                        tri(out[P_UNI], ctr + vec3{0, 0.25f, 0}, ctr + vec3{std::cos(a1) * ri, 0.25f, std::sin(a1) * ri}, ctr + vec3{std::cos(a0) * ri, 0.25f, std::sin(a0) * ri}, palUv(C_GAZON));
                    }
                }
                // ancre marine monumentale (4 m) : verge, jas, organeau, bras et pattes ; acier peint
                const vec3 b = ctr + vec3{0, hI, 0}, X{1, 0, 0}, Z{0, 0, 1};
                box(out[P_UNI], b, X, Z, 0.14f, 0.14f, 3.6f, palUv(C_ANCRE));
                box(out[P_UNI], b + vec3{0, 3.0f, 0}, Z, X, 0.1f, 1.1f, 0.2f, palUv(C_ANCRE));   // jas, en travers des bras
                ball(out[P_UNI], b + vec3{0, 3.85f, 0}, {0.3f, 0.3f, 0.08f}, palUv(C_ANCRE));
                for (float sx : {-1.f, 1.f}) {
                    const vec3 dir = normalize(vec3{sx * 1.f, 0.75f, 0});
                    const vec3 o = b + vec3{0, 0.35f, 0};
                    for (int i = 0; i < 6; i++) ball(out[P_UNI], o + dir * (0.25f * i) + vec3{sx * 0.08f * i, 0, 0}, {0.13f, 0.13f, 0.13f}, palUv(C_ANCRE));
                    const vec3 pt = o + vec3{sx * 1.5f, 1.15f, 0};
                    tri(out[P_UNI], pt + vec3{0, 0.45f, 0}, pt + vec3{-sx * 0.3f, -0.1f, 0.25f}, pt + vec3{-sx * 0.3f, -0.1f, -0.25f}, palUv(C_ANCRE));   // patte
                }
                Mulberry32 Rn(4242);
                for (int k = 0; k < 3; k++) {
                    const float an = 2 * PI * k / 3 + 0.5f, d = gir_.ok ? ri - 2.5f : std::min(ri - 0.4f, 1.7f);   // WFS-248 : îlot de 8 m
                    veg::palmier(out[P_STIPE], out[P_PALME], out[P_SECHE], ctr + vec3{std::cos(an) * d, 0.2f, std::sin(an) * d}, 7.f + k * 0.8f, an, 0.08f, Rn, lod);
                }
            }
        }
        for (const FeuDecor& fd : feux_) {
            if (mod(a) == mod(fd.ligne)) {   // feux tricolores latéraux des deux côtés, avant la ligne d'arrêt
                const Frame fr = frameAt(t, s0);
                for (float sd : {-1.f, 1.f}) {
                    const vec3 b = fr.o + fr.r * (sd * ((float)RW + 0.7f));
                    cylinder(out[P_UNI], b + vec3{0, 0.15f, 0}, 0.06f, 3.5f, 8, palUv(C_CAISSON));
                    box(out[P_UNI], b + vec3{0, 2.55f, 0} - fr.f * 0.1f, fr.r, fr.f, 0.17f, 0.12f, 0.95f, palUv(C_CAISSON));
                }
            }
            if (mod(a) == mod(fd.croise)) {   // rue transversale (2 voies, 9 m) de part et d'autre, jusqu'à RW + 30 m
                const double ds = 4.5 / M;
                for (float sd : {-1.f, 1.f}) {
                    const float l1 = std::min((float)RW + 30, bordSol(t, a, sd > 0 ? 1 : -1));
                    const vec3 A = P(s0 - ds, sd * (float)RW, 0.17f), B = P(s0 + ds, sd * (float)RW, 0.17f), C = P(s0 + ds, sd * l1, 0.17f), D = P(s0 - ds, sd * l1, 0.17f);
                    const vec2 ua{-4.5f, 0}, ub{4.5f, 0}, uc{4.5f, l1 - (float)RW}, ud{-4.5f, l1 - (float)RW};
                    if (sd > 0) quadUv(out[P_ROUTE], A, D, C, B, ua, ud, uc, ub); else quadUv(out[P_ROUTE], A, B, C, D, ua, ub, uc, ud);
                }
            }
        }
    }

    // WFS-248 : trottoirs de Game (Game::buildChunkCpu, bande 1 : bordure de 15 cm de RW à RW + 4, repliée à 90 % du rayon
    // intérieur des courbes serrées), même calcul que la Ville (trottoirChunk) ; un triangle posé sur le giratoire n'est pas gardé
    void trottoirs(Track& t, int64_t c, Geo& W) const {
        const int64_t a0 = c * CH;
        const float R = (float)RW, WALK_W = 4.0f, CURB_H = 0.15f;
        Geo G;
        const int nCH = limiteTour_ == INT64_MAX ? CH : (int)std::min<int64_t>(CH, limiteTour_ - a0);   // WFS-268 : dernier morceau borné au tour (préparation)
        auto strip = [&](const std::vector<std::pair<float, float>>& prof) {
            const uint32_t cols = (uint32_t)prof.size(), base = (uint32_t)G.v.size();
            for (int i = 0; i <= nCH; i++) {
                const double s = (double)(a0 + i) * SEG;
                const trace::Rayon ri = trace::rayonInterieur(t, s);
                for (uint32_t k = 0; k < cols; k++) {
                    const float lat = prof[k].first, lim = (float)(0.9 * (lat > 0 ? ri.droite : ri.gauche));
                    TrackPoint p = t.point(s, ri.m < 60 && std::abs(lat) > lim ? (lat > 0 ? lim : -lim) : lat);
                    G.v.push_back({(float)p.x, (float)(p.y + prof[k].second), (float)p.z, 0, 1, 0, prof[k].first, (float)((a0 + i) * SEG_M)});
                }
            }
            for (int i = 0; i < nCH; i++) for (uint32_t k = 0; k + 1 < cols; k++) {
                const uint32_t q = base + i * cols + k;
                G.i.insert(G.i.end(), {q, q + cols, q + 1, q + 1, q + cols, q + cols + 1});
            }
        };
        strip({{-R - WALK_W, CURB_H}, {-R - 0.12f, CURB_H}, {-R, CURB_H - 0.02f}, {-R, 0.f}});
        strip({{R, 0.f}, {R, CURB_H - 0.02f}, {R + 0.12f, CURB_H}, {R + WALK_W, CURB_H}});
        for (auto& v : G.v) { v.nx = v.ny = v.nz = 0; }
        for (size_t k = 0; k + 2 < G.i.size(); k += 3) {
            Vertex &A = G.v[G.i[k]], &B = G.v[G.i[k + 1]], &C = G.v[G.i[k + 2]];
            const vec3 e1{B.px - A.px, B.py - A.py, B.pz - A.pz}, e2{C.px - A.px, C.py - A.py, C.pz - A.pz};
            vec3 n = cross(e1, e2);
            if (n.y < 0 && std::fabs(n.y) > 0.3f * length(n)) n = -n;
            for (Vertex* x : {&A, &B, &C}) { x->nx += n.x; x->ny += n.y; x->nz += n.z; }
        }
        for (auto& v : G.v) { vec3 n = normalize({v.nx, v.ny, v.nz}); if (length(n) < 0.5f) n = {0, 1, 0}; v.nx = n.x; v.ny = n.y; v.nz = n.z; }
        const uint32_t base = (uint32_t)W.v.size();
        W.v.insert(W.v.end(), G.v.begin(), G.v.end());
        for (size_t k = 0; k + 2 < G.i.size(); k += 3) {
            const Vertex &A = G.v[G.i[k]], &B = G.v[G.i[k + 1]], &C = G.v[G.i[k + 2]];
            if (giratoire::dansOuvrage(gir_, {(A.px + B.px + C.px) / 3, 0, (A.pz + B.pz + C.pz) / 3}, 0.2f)) continue;
            W.i.insert(W.i.end(), {base + G.i[k], base + G.i[k + 1], base + G.i[k + 2]});
        }
    }

    // WFS-380 (RG-03, RG-04) : bord de l'eau d'un profil : premier point sous le niveau de la mer `mer` (par rapport à la route ; il
    // peut être au-delà du début de la mer `m`, qui passe sous le sable mouillé) ; aucun (mur du quai, falaise) : `m`
    static float bordEau(const Band* b, int nb, float m, float mer) {
        for (int i = 0; i < nb; i++) {
            const Band& x = b[i];
            if (x.ya <= mer) return x.a;
            if (x.yb <= mer) return x.a + (x.b - x.a) * (x.ya - mer) / (x.ya - x.yb);
        }
        return m;
    }
    // WFS-380 : pente du fond et agitation au segment a, moyennées sur ±20 m (aucune couture d'un lieu à l'autre)
    float moyenneLieu(const MapDef& map, int64_t a, bool agit) const {
        constexpr int64_t W = 16; float s = 0;
        for (int64_t k = a - W; k <= a + W; k++) {
            const char* z = zoneId(map, mod(k), len_);
            if (agit) s += !std::strcmp(z, "marina") ? eau::AGIT_PORT : eau::AGIT_MER;
            else s += !std::strcmp(z, "marina") ? eau::PENTE_QUAI : (!std::strcmp(z, "rochers") || solA(k) == S_FALAISE) ? eau::PENTE_ROCHE : eau::PENTE_SABLE;
        }
        return s / (float)(2 * W + 1);
    }
    float penteFond(const MapDef& map, int64_t a) const { return moyenneLieu(map, a, false); }
    float agitation(const MapDef& map, int64_t a) const { return moyenneLieu(map, a, true); }

    // WFS-383 (RG-03) : pin d'Alep (Pinus halepensis, garrigue et pentes de la côte méditerranéenne) : 10 à 20 m, tronc penché,
    // houppier irrégulier, clair et aéré, branches grises, pied brun-rouge crevassé. Générateur veg::pinAlep (avis de l'agent 3D, D :
    // touffes d'aiguilles en pinceau au bout des rameaux, écorce en dégradé), 2 niveaux de détail (lod).
    void pinAlep(vec3 b, float h, uint32_t graine, bool lod, Geo out[P_COUNT]) const {
        Mulberry32 R(graine);
        veg::pinAlep(out[P_ALEP_TRONC], out[P_ALEP_AIG], b, h, R, 0.06f, 0.94f, lod);
    }
    // WFS-383 (RG-03) : pins d'Alep semés au hasard sur les pentes (jamais en grille) : bosquets de 30 à 60 m (bruit le long de la
    // route), position latérale et avancée tirées, seulement sur un sol naturel (sols.glsl) de pente < 40°, à 32 m de l'axe au moins
    // (ni sur la route, ni sur les villas du bord). Même tirage à chaque construction (graine = segment du tour).
    void pinsPentes(Track& t, int64_t a0, int64_t a1, bool lod, Geo out[P_COUNT]) {
        const float R0 = (float)RW;
        for (int64_t a = a0; a < a1; a++) {
            const int64_t m = mod(a);
            Mulberry32 D((uint32_t)(m * 2654435761u + 97));
            // bosquets : densité lissée entre deux tirages tous les 40 segments (≈ 48 m)
            auto dens = [&](int64_t k) { Mulberry32 G((uint32_t)(k * 40503u + 11)); return (float)G.next(); };
            const int64_t k0 = m / 40; const float f = (float)(m % 40) / 40.f, ff = f * f * (3 - 2 * f);
            const float bosquet = dens(k0) + (dens(k0 + 1) - dens(k0)) * ff;
            if ((float)D.next() > 0.32f * std::max(0.f, bosquet * 1.8f - 0.5f)) continue;   // ≈ 1 pin pour 9 m dans un bosquet
            for (int side : {-1, 1}) {
                if ((float)D.next() < 0.5f) continue;
                Band b[8] = {}; float mer = 1e9f;
                const int n = bandes(t, a, a, side, b, mer);
                const float lat = R0 + 32 + (float)D.next() * 110, avance = ((float)D.next() - 0.5f) * (float)SEG_M;
                for (int i = 0; i < n; i++) {
                    if (lat < b[i].a || lat > b[i].b || b[i].col == C_ROCHER || partSol(b[i].col) != P_TERRE || b[i].b - b[i].a < 0.5f) continue;
                    if (lat >= mer) break;   // dans la mer
                    const float pente = std::atan2(std::fabs(b[i].yb - b[i].ya), b[i].b - b[i].a) * 180.f / PI;
                    if (pente > 40) break;
                    const float y = b[i].ya + (b[i].yb - b[i].ya) * (lat - b[i].a) / (b[i].b - b[i].a);
                    const TrackPoint p = t.point((double)a * SEG, side * lat);
                    const Frame fr = frameAt(t, (double)a * SEG);
                    const vec3 pied = vec3{(float)p.x, (float)p.y + y - 0.15f, (float)p.z} + fr.f * avance;
                    pinAlep(pied, 10 + (float)D.next() * 8, (uint32_t)(m * 31 + (side > 0 ? 7 : 3)), lod || lat > R0 + 70, out);
                    break;
                }
            }
        }
    }

    void buildChunk(Track& t, int64_t c, bool lod, Geo out[P_COUNT]) {
        const MapDef& map = *t.map();
        const int64_t len = (int64_t)t.segmentCount();
        const int64_t a0 = c * CH, a1 = std::min(a0 + CH, limiteTour_);   // WFS-268 : borné au tour à la préparation
        // sol et mer, segment par segment (WFS-139 : forme du bas-côté selon la section du tracé 2, bandes rabotées au bord
        // permis ; roche texturée, uv en mètres / ROC_TUILE)
        const bool t2 = !trace::sections(t).empty();
        if (gir_.ok) trottoirs(t, c, out[P_TROTTOIR]);   // WFS-248 : trottoirs de Game (remplaceTrottoir), coupés sur le giratoire
        // WFS-383 (avis de l'agent 3D, B) : part de roche de chaque sommet du sol naturel (uv.x, 0 à 1) : 1 dans une bande de rochers,
        // fondu sur 25 m en travers, moyennée sur ± 30 m le long de la route : plus de limite droite d'une bande ou d'une zone à l'autre
        constexpr int64_t PAS_R = 5, NB_R = 5;   // 11 échantillons, tous les 6 m
        const int64_t M0 = a0 - PAS_R * NB_R, NM = a1 + 1 + PAS_R * NB_R - M0 + 1;
        std::vector<std::array<vec2, 3>> rocs((size_t)NM * 2); std::vector<int8_t> nrocs((size_t)NM * 2, -1);
        auto partRoche = [&](int64_t a, int side, float lat) {
            float s = 0;
            for (int64_t j = -NB_R; j <= NB_R; j++) {
                const int64_t k = a + j * PAS_R; const size_t q = (size_t)(k - M0) * 2 + (side > 0 ? 1 : 0);
                if (nrocs[q] < 0) {
                    Band bb[8] = {}; float mer = 1e9f; int8_t nr = 0;
                    const int n = bandes(t, k, k, side, bb, mer);
                    for (int i = 0; i < n && nr < 3; i++) if (bb[i].col == C_ROCHER && bb[i].b > bb[i].a) rocs[q][(size_t)nr++] = {bb[i].a, bb[i].b};
                    nrocs[q] = nr;
                }
                float w = 0;
                for (int i = 0; i < nrocs[q]; i++) {
                    const vec2 r = rocs[q][(size_t)i];
                    const float d = lat < r.x ? r.x - lat : lat > r.y ? lat - r.y : 0.f, x = std::clamp(d / 25.f, 0.f, 1.f);
                    w = std::max(w, 1 - x * x * (3 - 2 * x));
                }
                s += w;
            }
            return s / (float)(2 * NB_R + 1);
        };
        for (int64_t a = a0; a < a1; a++) {
            const double s0 = (double)a * SEG, s1 = (double)(a + 1) * SEG;
            const float v0 = (float)std::fmod((double)a * SEG_M, 400.0) / ROC_TUILE, v1 = v0 + (float)SEG_M / ROC_TUILE;
            for (int side : {-1, 1}) {
                Band b0[8] = {}, b1[8] = {}; float m0 = 1e9f, m1 = 1e9f;
                const int n = bandes(t, a, a, side, b0, m0);
                const int n1 = bandes(t, a, a + 1, side, b1, m1);
                auto P = [&](double s, float lat, float y) { TrackPoint p = t.point(s, side * lat); return vec3{(float)p.x, (float)p.y + y, (float)p.z}; };
                float u0 = 0, u1 = 0;
                for (int i = 0; i < n; i++) {
                    const Band &x = b0[i], &y = b1[i];
                    const float l0 = std::hypot(x.b - x.a, x.yb - x.ya), l1 = std::hypot(y.b - y.a, y.yb - y.ya);
                    if (l0 < 0.01f && l1 < 0.01f) continue;   // bande rabotée à rien
                    vec3 A = P(s0, x.a, x.ya), B = P(s0, x.b, x.yb), C = P(s1, y.b, y.yb), Dd = P(s1, y.a, y.ya);
                    const int sol = x.col == ROC ? -1 : partSol(x.col);   // WFS-383 : sol naturel (uv nuls : sommets soudés, normales lissées)
                    const vec2 uvSol = sol >= 0 ? vec2{0, 0} : palUv(x.col == ROC ? 0 : x.col);
                    if (x.col == ROC) {
                        const vec2 ua{u0 / ROC_TUILE, v0}, ub{(u0 + l0) / ROC_TUILE, v0}, uc{(u1 + l1) / ROC_TUILE, v1}, ud{u1 / ROC_TUILE, v1};
                        if (side > 0) quadUv(out[P_ROC], A, B, C, Dd, ua, ub, uc, ud); else quadUv(out[P_ROC], A, Dd, C, B, ua, ud, uc, ub);
                    } else if (gir_.ok && giratoire::distanceCentre(gir_, P(s0, 0, 0)) < giratoire::R_EXT + (float)RW + 45) {
                        // WFS-248 : près du giratoire, bande découpée en pas de 1 m : rien sur l'ouvrage reconstruit
                        const int nc = std::max(1, (int)std::ceil(std::max(x.b - x.a, y.b - y.a)));
                        for (int k = 0; k < nc; k++) {
                            auto L = [&](const Band& bb, float f) { return bb.a + (bb.b - bb.a) * f; };
                            auto H = [&](const Band& bb, float f) { return bb.ya + (bb.yb - bb.ya) * f; };
                            const float f0 = (float)k / nc, f1 = (float)(k + 1) / nc;
                            const vec3 a2 = P(s0, L(x, f0), H(x, f0)), b2 = P(s0, L(x, f1), H(x, f1)), c2 = P(s1, L(y, f1), H(y, f1)), d2 = P(s1, L(y, f0), H(y, f0));
                            if (giratoire::dansOuvrage(gir_, (a2 + b2 + c2 + d2) * 0.25f, 0.2f)) continue;
                            if (side > 0) quad(out[sol >= 0 ? sol : P_UNI], a2, b2, c2, d2, uvSol); else quad(out[sol >= 0 ? sol : P_UNI], a2, d2, c2, b2, uvSol);
                        }
                    } else if (sol >= 0) {   // WFS-383 : sol naturel, part de roche de chaque sommet (uv.x)
                        const vec2 ua{partRoche(a, side, x.a), 0}, ub{partRoche(a, side, x.b), 0}, uc{partRoche(a + 1, side, y.b), 0}, ud{partRoche(a + 1, side, y.a), 0};
                        if (side > 0) quadUv(out[sol], A, B, C, Dd, ua, ub, uc, ud); else quadUv(out[sol], A, Dd, C, B, ua, ud, uc, ub);   // face vers le haut
                    } else { const int pu = (x.col == C_SABLE || x.col == C_MOUILLE) ? P_SABLE : P_UNI;   // WFS-594 (accroche) : sable texturé (la promenade C_PROM, dallée au village et à la marina, garde le sien)
                        if (side > 0) quad(out[pu], A, B, C, Dd, uvSol); else quad(out[pu], A, Dd, C, B, uvSol); }   // face vers le haut
                    u0 += l0; u1 += l1;
                }
                // mer : à altitude fixe au tracé 2 (la route monte jusqu'à 60 m au-dessus), jusqu'au bord permis
                if (side < 0 || m0 > 1e8f || m1 > 1e8f) continue;
                const float f0 = std::min((float)RW + OCEAN_W, bordSol(t, a, 1)), f1 = std::min((float)RW + OCEAN_W, bordSol(t, a + 1, 1));
                if (f0 <= m0 || f1 <= m1) continue;
                auto Q = [&](double s, float lat) { TrackPoint p = t.point(s, lat); return vec3{(float)p.x, t2 ? OCEAN_Y : (float)p.y + OCEAN_Y, (float)p.z}; };
                // WFS-380 (RG-03, RG-04) : distance au bord de l'eau (point du profil qui passe sous la mer), fond et agitation du lieu
                const float e0 = bordEau(b0, n, m0, t2 ? OCEAN_Y - (float)t.pose(a).y : OCEAN_Y);
                const float e1 = bordEau(b1, n1, m1, t2 ? OCEAN_Y - (float)t.pose(a + 1).y : OCEAN_Y);
                const float pente = penteFond(map, a), agit = agitation(map, a);
                const float l0 = (float)((double)a * SEG_M), l1 = (float)((double)(a + 1) * SEG_M);   // abscisse le long du bord (m)
                eau::quad(out[P_OCEAN], {Q(s0, m0), Q(s0, f0), Q(s1, f1), Q(s1, m1)}, {m0 - e0, f0 - e0, f1 - e1, m1 - e1}, {l0, l0, l1, l1}, pente, agit);
                // D5 (avis de l'agent 3D) : plage de sable : nappe du ressac posée sur le sable, de 0,5 m dans l'eau à 4 m sur la plage
                // (bord irrégulier, sable mouillé qui sèche) : le trait de côte n'est plus une droite
                if (!lod && pente < 0.08f && agit > 0.6f && e0 < m0 + 30 && e1 < m1 + 30) {
                    const float mer0 = t2 ? OCEAN_Y - (float)t.pose(a).y : OCEAN_Y, mer1 = t2 ? OCEAN_Y - (float)t.pose(a + 1).y : OCEAN_Y;
                    auto H = [&](const Band* b, int nb, float lat, float mer) {   // hauteur du sable (ou de l'eau) + 3 cm
                        float y = mer;
                        for (int k = 0; k < nb; k++) if (lat >= b[k].a && lat <= b[k].b && b[k].b > b[k].a) y = b[k].ya + (b[k].yb - b[k].ya) * (lat - b[k].a) / (b[k].b - b[k].a);
                        return std::max(y, mer) + 0.03f;
                    };
                    const float rr[3] = {-0.5f, 0.f, 4.f};
                    for (int k = 0; k < 2; k++) {
                        const float la0 = e0 - rr[k], la1 = e0 - rr[k + 1], lb0 = e1 - rr[k], lb1 = e1 - rr[k + 1];
                        eau::nappe(out[P_NAPPE], {P(s0, la0, H(b0, n, la0, mer0)), P(s0, la1, H(b0, n, la1, mer0)), P(s1, lb1, H(b1, n1, lb1, mer1)), P(s1, lb0, H(b1, n1, lb0, mer1))},
                                   {rr[k], rr[k + 1], rr[k + 1], rr[k]}, {l0, l0, l1, l1});
                    }
                }
                // WFS-380 (RG-09, ANO-218) : côte rocheuse et pied de falaise (hors port) : blocs d'enrochement tous les 3,6 m et galets
                // tous les 2,4 m, à moitié dans l'eau autour du trait de côte (morceaux détaillés seulement)
                if (!lod && pente >= 0.15f && agit > 0.6f && !rochersRivage_.empty()) {
                    Mulberry32 D((uint32_t)(map.seed * 131 + mod(a) * 2654435761u));
                    auto pierre = [&](bool bloc) {
                        const float lat = e0 + (bloc ? -1.5f + 3.5f * D.next() : -0.5f + 2.5f * D.next()), al = (float)D.next();
                        const float tl = bloc ? 0.6f + 1.8f * D.next() : 0.15f + 0.3f * D.next(), rot = 6.2831853f * D.next();
                        const TrackPoint p = t.point(s0 + al * (s1 - s0), lat);
                        const vec3 rr{(float)std::cos(p.th), 0, (float)std::sin(p.th)}, ff{(float)std::sin(p.th), 0, (float)-std::cos(p.th)};
                        const vec3 x = rr * std::cos(rot) + ff * std::sin(rot), z = cross(x, vec3{0, 1, 0});
                        const vec3 c{(float)p.x, (t2 ? OCEAN_Y : (float)p.y + OCEAN_Y) + tl * (0.05f - 0.35f * (float)D.next()), (float)p.z};
                        const rivage::Maille& m = rochersRivage_[(size_t)(bloc ? D.next() * 5.99 : 6 + D.next() * 3.99)];
                        rivage::poser(m, c, x * tl, vec3{0, tl, 0}, z * tl, ROC_TUILE, out[P_RIVAGE].v, out[P_RIVAGE].i);
                    };
                    if (mod(a) % 3 == 0) pierre(true);
                    if (mod(a) % 2 == 0) pierre(false);
                }
            }
            if (t2) decorFalaise(t, a, lod, out);
            if (gir_.ok && mod(a) == mod((gir_.entree + gir_.sortie) / 2)) {   // WFS-248 : l'ouvrage reconstruit
                std::vector<giratoire::Tri> tris; giratoire::geometrie(gir_, t, tris);
                const int col[giratoire::NB_SURFACES] = {C_PROM, C_ENDUIT, C_PROM, C_PROM, C_GAZON};
                for (const giratoire::Tri& tr : tris) {
                    if (tr.s != giratoire::ASPHALTE) { tri(out[P_UNI], tr.a, tr.b, tr.c, palUv(tr.s == giratoire::MARQUAGE ? C_ENDUIT : col[tr.s])); continue; }
                    Geo& G = out[P_GIR];
                    const uint32_t k0 = (uint32_t)G.v.size();
                    for (const vec3& q : {tr.a, tr.b, tr.c}) { const vec2 u = giratoire::uvChaussee(gir_, q); G.v.push_back({q.x, q.y, q.z, 0, 1, 0, u.x, u.y}); }
                    G.i.insert(G.i.end(), {k0, k0 + 1, k0 + 2});
                }
            }
            for (const Bouchon& bo : bouchons_) if (bo.seg == mod(a)) {   // WFS-212 (RG-03) : sol fermé au centre de l'épingle
                const int N = 16;
                for (int k = 0; k < N; k++) {
                    const float a0 = 2 * PI * k / N, a1 = 2 * PI * (k + 1) / N;
                    const vec3 p0 = bo.c + vec3{std::cos(a0), 0, std::sin(a0)} * bo.r, p1 = bo.c + vec3{std::cos(a1), 0, std::sin(a1)} * bo.r;
                    if (partSol(bo.col) >= 0) tri(out[partSol(bo.col)], bo.c, p1, p0, {0, 0});   // WFS-383 : même sol que les bandes (jamais retourné)
                    else { tri(out[P_UNI], bo.c, p1, p0, palUv(bo.col)); tri(out[P_UNI], bo.c, p0, p1, palUv(bo.col)); }   // deux faces
                }
            }
            decorLieux(t, a, lod, out);   // WFS-180
            if (!lod) laisseDeMer(t, a, out);   // WFS-371 (D4)
            decorEtabs(t, a, lod, out);   // WFS-181
        }
        const int64_t lap = (int64_t)std::floor((double)a0 / len) * len;
        auto inChunk = [&](int64_t seg, int64_t& abs) {
            for (int64_t L : {lap, lap + len}) { const int64_t a = seg + L; if (a >= a0 && a < a1) { abs = a; return true; } }
            return false;
        };
        for (const Palm& pm : palms_) {
            int64_t a; if (!inChunk(pm.seg, a)) continue;
            const int side = pm.lat > 0 ? 1 : -1;
            TrackPoint p = t.point((double)a * SEG, pm.lat);
            Band b[8] = {}; const int n = profil(zoneId(map, a, len), side, b);
            float gy = 0.15f;   // trottoir de Game
            const float al = std::fabs(pm.lat);
            for (int i = 0; i < n; i++) if (al >= b[i].a && al <= b[i].b) gy = b[i].ya + (b[i].yb - b[i].ya) * (al - b[i].a) / (b[i].b - b[i].a);
            const vec3 base{(float)p.x, (float)p.y + gy - 0.05f, (float)p.z};
            Mulberry32 R((uint32_t)((int)(pm.h * 977) + (int)(pm.rot * 1000)));
            const vec3 top = veg::palmier(out[P_STIPE], out[P_PALME], out[P_SECHE], base, pm.h, pm.rot, pm.lean, R, lod);
            // WFS-371 : gaines des palmes (manchon fibreux et pétioles) et grappe de noix de coco Ø 0,20 × 0,26 m, sous la couronne
            const int kg = (int)(std::fabs(pm.rot) * 1000) % 4;
            const float cg = std::cos(pm.rot), sg = std::sin(pm.rot);
            poserModele(out, mGaines_[kg][lod ? 1 : 0], top, vec3{cg, 0, sg}, vec3{-sg, 0, cg});
        }
        // WFS-81 : lampadaire de la promenade à RW + 0,8 ; WFS-371 (R4) : candélabre de style en fonte (socle mouluré, fût cannelé,
        // crosse à volute) et lanterne vitrée à 4 faces au-dessus du trottoir, verres éclairés centrés à 5,6 m (lumière de nuit.cpp)
        for (const Lampe& l : lamps_) {
            int64_t a; if (!inChunk(l.seg, a)) continue;
            const Frame fr = frameAt(t, (double)a * SEG);
            const vec3 b = fr.o + fr.r * (l.side * ((float)RW + 0.8f)) + vec3{0, 0.1f, 0};
            poserModele(out, mCandelabre_[lod ? 1 : 0], b, fr.r * (float)l.side, fr.f);
        }
        for (const Objet& o : objets_) {   // WFS-94 ; WFS-383 : les pins sont des pins d'Alep (plus de cônes)
            int64_t a; if (!inChunk(o.seg, a)) continue;
            if (o.t == O_PIN || o.t == O_ARBRE) {   // WFS-371 : l'arbre rond (tronc et deux boules) devient aussi un pin d'Alep
                const Frame fr = frameAt(t, (double)a * SEG);
                const vec3 b = fr.o + fr.r * ((float)o.side * o.lat) + fr.f * o.along + vec3{0, solY(zoneId(map, a, len_), o.side, o.lat) - 0.1f, 0};
                pinAlep(b, o.h + 3, (uint32_t)(mod(a) * 13 + 5), lod, out);
            } else dessineObjet(t, o, a, lod, out);
        }
        pinsPentes(t, a0, a1, lod, out);   // WFS-383 (RG-03)
        if (!lod) for (const Umbrella& u : umbrellas_) {   // petits objets : pas au-delà de 200 m
            int64_t a; if (!inChunk(u.seg, a)) continue;
            const Frame fr = frameAt(t, (double)a * SEG);
            const vec3 b = fr.o + fr.r * u.lat + fr.f * u.along + vec3{0, sableY(u.lat), 0};
            // WFS-371 : parasol de plage Ø 1,80 m à 8 baleines et bain de soleil (tête vers la promenade, pieds vers la mer), au
            // pied du parasol ; version allégée en Basse (objets très nombreux)
            const int v = basse_ ? 1 : 0;
            poserModele(out, mParasol_[v], b, fr.r, fr.f, C_PARASOL0 + u.col);
            const vec3 bt = fr.o + fr.r * (u.lat + 1.25f) + fr.f * (u.along + 0.35f) + vec3{0, sableY(u.lat + 1.25f), 0};
            poserModele(out, mTransat_[v], bt, fr.f, fr.r * -1.f);
        }
        // WFS-383 (RG-01) : normales du terrain lissées (plus de grandes facettes : la pente lue par sols.glsl varie en douceur)
        sols::lisserNormales(out[P_TERRE].v, out[P_TERRE].i);
    }

    // banc d'essai (WFS-139) : vue de dessus de la Corniche avec son décor (route et voiture du joueur dessinées par Game)
    bool scene(FrameParams& fp, SceneDediee& sd, const GameView& g) override {
        if (!active_ || !g_vueDessus.actif) return false;
        const float aspect = g.uiWidth / std::max(1.f, g.uiHeight);
        fp.view = lookAt(g_vueDessus.oeil, g_vueDessus.cible, g_vueDessus.haut);
        fp.proj = perspectiveVk(g_vueDessus.fov * PI / 180.f, aspect, 0.5f);
        fp.camPos = g_vueDessus.oeil; fp.fogDensity = 0; fp.shadows = false; fp.hasFocus = false;
        if (length(g_vueDessus.soleil) > 0.5f) {   // WFS-380 (banc de la mer) : soleil bas, couleur transmise par l'atmosphère
            const atmosphere::Ciel c = atmosphere::ciel(g_vueDessus.soleil); const double y = std::max(atmosphere::lumY(c.soleil), 1e-9);
            fp.sunDir = g_vueDessus.soleil; fp.sunColor = {(float)(c.soleil[0] / y), (float)(c.soleil[1] / y), (float)(c.soleil[2] / y)};
        }
        sd.route = true; sd.joueur = true; sd.cible = g_vueDessus.cible;
        return true;
    }

    void render(Renderer& r, const GameView& g) override {
        if (!active_ || (g.sceneDediee && !g_vueDessus.actif)) return;
        frame_++;
        Track& t = *g.track;
        const int64_t pc = (int64_t)std::floor(g.player->dist / SEG) / CH;
        int draws = 0;
        auto dessinPart = [&](int p, const Mesh& m, const mat4& M) {
            if (p == P_NAPPE && r.qualiteBasse) return;   // WFS-380 (RG-07) : en Basse, pas de nappe du ressac (eau simplifiée)
            if (p == P_ROUTE) r.draw(m, mats_[p], M, 4.5f);   // rue transversale : 9 m
            else if (p == P_GIR) r.draw(m, mats_[p], M, 100.f);   // WFS-248 : anneau (aucun marquage de la chaussée)
            else r.draw(m, mats_[p], M);
            draws++;
        };
        if (lots::g_lotsDecor && lots_.pret()) {   // WFS-268 : blocs préparés au chargement, aucune création en course
            lots_.dessiner(t, pc * CH, BEHIND * CH, (AHEAD + 1) * CH - 1, lots::lodLoin(r, LOD_FAR_M), dessinPart);
        } else {   // ancienne gestion (repli) : morceaux construits en course
        for (auto it = chunks_.begin(); it != chunks_.end();) {
            const bool far = std::abs(it->first - pc) * CH * SEG_M > LOD_FAR_M;
            if (it->first < pc - BEHIND || it->first > pc + AHEAD || far != it->second.lod) {
                for (Mesh& m : it->second.m) if (m.vb.buf) graveyard_.push_back({frame_, m});
                it = chunks_.erase(it);
            } else ++it;
        }
        std::vector<int64_t> missing; std::vector<char> lods;
        for (int64_t c = pc - BEHIND; c <= pc + AHEAD; c++) if (!chunks_.count(c)) { missing.push_back(c); lods.push_back(std::abs(c - pc) * CH * SEG_M > LOD_FAR_M); }
        if (!missing.empty()) {
            // poses calculées ici (thread principal) ; les threads ne font que lire la piste
            t.pose(missing.front() * CH - 2); t.pose((missing.back() + 1) * CH + 40);
            std::vector<std::array<Geo, P_COUNT>> cpu(missing.size());
            jobs().parallelFor((int)missing.size(), 1, [&](int b, int e) { for (int i = b; i < e; i++) buildChunk(t, missing[i], lods[i], cpu[i].data()); });
            for (size_t i = 0; i < missing.size(); i++) {
                Chunk& ch = chunks_[missing[i]]; ch.lod = lods[i];
                for (int p = 0; p < P_COUNT; p++) if (!cpu[i][p].i.empty()) ch.m[p] = r.makeMesh(cpu[i][p].v, cpu[i][p].i, true);
            }
        }
        for (auto it = graveyard_.begin(); it != graveyard_.end();) {
            if (frame_ > it->first + 3) { r.destroy(it->second); it = graveyard_.erase(it); } else ++it;
        }
        const mat4 I = mat4::identity();
        for (auto& [k, ch] : chunks_) for (int p = 0; p < P_COUNT; p++) if (ch.m[p].indexCount) dessinPart(p, ch.m[p], I);
        }
        draws += dessineLentilles(r, t, (int64_t)std::floor(g.player->dist / SEG));
        draws += dessineMer(r, t, (int64_t)std::floor(g.player->dist / SEG), g.time, !trace::sections(t).empty());   // WFS-180
        draws += dessineAnimaux(r, t, (int64_t)std::floor(g.player->dist / SEG), g.time);   // WFS-181
        lastDraws_ = draws;
        if (frame_ % 300 == 1) { unsigned long long cm, cmat; lots_.creationsEnCourse(r, cm, cmat); WFS_LOG("Plage : %d appels de dessin (%zu morceaux, %d blocs préparés) ; créations en course (tout le jeu) : %llu maillages, %llu matériaux", draws, chunks_.size(), lots_.blocs(), cm, cmat); }
    }

    // WFS-139 (RG-01) : lampes du feu tricolore, allumées selon trace::feuA (rouge, orange, vert) ; maillages construits à
    // l'occurrence du carrefour la plus proche du joueur (le tour change la position dans le monde)
    int dessineLentilles(Renderer& r, Track& t, int64_t segJoueur) {
        lentilles_.resize(feux_.size());
        int draws = 0;
        for (size_t i = 0; i < feux_.size(); i++) {
            const FeuDecor& fd = feux_[i];
            int64_t abs = segJoueur - mod(segJoueur) + mod(fd.ligne);
            if (abs - segJoueur > len_ / 2) abs -= len_; else if (segJoueur - abs > len_ / 2) abs += len_;
            if (std::abs(abs - segJoueur) * SEG_M > 400) continue;
            // WFS-268 : décor préparé : lentilles construites une fois dans le tour 0 (init), dessinées avec la matrice du tour
            const bool tour0 = lots::g_lotsDecor && lots_.pret();
            const int64_t kt = tour0 ? lots_.tourDe(abs) : 0;
            abs -= kt * len_;
            const mat4 M = tour0 ? lots_.matrice(t, kt) : mat4::identity();
            Lentilles& le = lentilles_[i];
            if (le.abs != abs) {
                for (Mesh& m : le.m) if (m.vb.buf) { graveyard_.push_back({frame_, m}); m = Mesh{}; }
                le.abs = abs;
                t.pose(abs - 2); t.pose(abs + 2);
                const Frame fr = frameAt(t, (double)abs * SEG);
                for (int k = 0; k < 3; k++) {   // optiques de 200 mm, rouge en haut ; face aux conducteurs qui arrivent
                    Geo gk;
                    for (float sd : {-1.f, 1.f}) {
                        const vec3 c = fr.o + fr.r * (sd * ((float)RW + 0.7f)) - fr.f * 0.23f + vec3{0, 3.2f - 0.3f * k, 0};
                        ball(gk, c, {0.1f, 0.1f, 0.1f}, {0, 0});
                    }
                    le.m[k] = r.makeMesh(gk.v, gk.i, true);   // Évol (ANO-311) : construit en course, sans attente du GPU
                }
            }
            const trace::Feu f = trace::feuA(fd.feu);
            const int allume = f == trace::Feu::Rouge ? 0 : f == trace::Feu::Orange ? 1 : f == trace::Feu::Vert ? 2 : -1;
            for (int k = 0; k < 3; k++) if (le.m[k].indexCount) { r.draw(le.m[k], k == allume ? lentille_[k] : lentilleEteinte_, M); draws++; }
        }
        return draws;
    }

    void shutdown(Renderer& r) override {
        if (!active_) return;
        WFS_LOG("Plage : %d appels de dessin à la dernière image", lastDraws_);
        r.vk().waitIdle();
        for (auto& [k, ch] : chunks_) for (Mesh& m : ch.m) if (m.vb.buf) r.destroy(m);
        chunks_.clear();
        lots_.liberer(r);   // WFS-268
        for (auto& gm : graveyard_) r.destroy(gm.second);
        graveyard_.clear();
        for (Material& m : mats_) r.destroy(m);
        for (Material* m : {&lentilleEteinte_, &lentille_[0], &lentille_[1], &lentille_[2], &coqueMat_, &sillageMat_, &eclabMat_, &flammeMat_, &dauphinMat_}) r.destroy(*m);   // WFS-181 : + dauphin (textes : copies de l'atlas, rendus une fois)
        for (int k = 0; k < 3; k++) { r.destroy(faisceauMat_[k]); r.destroy(lyreMat_[k]); }   // WFS-187 (accroche) : jeux de descripteurs rendus
        for (Mesh* m : {&modeleBateau_[0], &modeleBateau_[1], &modeleBateau_[2], &modeleBateau_[3], &sillage_, &faisceau_, &flamme_, &lyre_})
            if (m->vb.buf) { r.destroy(*m); *m = Mesh{}; }   // WFS-180
        for (Lentilles& le : lentilles_) for (Mesh& m : le.m) if (m.vb.buf) r.destroy(m);
        lentilles_.clear();
        for (std::vector<Mesh>* v : {&mouette_, &dauphin_}) { for (Mesh& m : *v) if (m.vb.buf) r.destroy(m); v->clear(); }   // WFS-181
        if (ecume_.vb.buf) { r.destroy(ecume_); ecume_ = Mesh{}; }
        atlas_.detruire(r);
        for (Image* im : {&palTex_, &leafTex_, &barkTex_, &alepTex_, &rocTex_, &rocNrm_, &rocMr_, &pailleTex_, &boisTex_}) if (im->img) { r.vk().destroy(*im); *im = Image{}; }
        active_ = false;
    }

private:
    bool active_ = false, night_ = false;
    std::vector<Palm> palms_; std::vector<Umbrella> umbrellas_; std::vector<Lampe> lamps_;
    std::vector<Objet> objets_;   // WFS-94
    marina::Bateau modeles_[marina::NB_MODELES];   // WFS-376 : voilier, vedette, yacht (préparés une fois, lus par les morceaux)
    marina::Maille bitte_, ponton_, pontonLoin_;   // WFS-376
    // WFS-139 : analyse du tracé 2 (preparer), textures de roche, feux tricolores
    bool basse_ = false;
    std::vector<uint8_t> sol_, cache_;   // nature du sol (Sol), côtés à dégager (bit 1 : gauche, 2 : droite)
    std::vector<float> touche_, autreY_;   // [segment · 2 + (côté > 0)] : latéral où l'on touche une autre branche, son altitude
    int64_t tunDeb_ = -1, tunFin_ = -1, rpSeg_ = -1, rpDeb_ = -1, rpFin_ = -1, rpEntree_ = -1;   // rpEntree_ : WFS-223
    giratoire::Giratoire gir_;   // WFS-248
    struct Bouchon { int64_t seg; vec3 c; float r; int col; };   // WFS-212 : sol au centre d'une épingle
    std::vector<Bouchon> bouchons_;
    struct FeuDecor { int64_t ligne, croise; int feu; };
    std::vector<FeuDecor> feux_;
    Image rocTex_{}, rocNrm_{}, rocMr_{};
    Material lentilleEteinte_, lentille_[3];
    struct Lentilles { int64_t abs = INT64_MIN; Mesh m[3]{}; };   // lampes rouge, orange, vert des deux têtes d'un feu
    std::vector<Lentilles> lentilles_;
    // WFS-180 : bateaux animés (repère local, un maillage par type, dessiné à chaque instance), faisceaux, flammes
    enum TypeBateau { B_VOILIER, B_YACHT, B_JETSKI, B_PAQUEBOT, B_NB };
    struct Bateau { int type; int64_t seg; float lat, rot, phase; int64_t base = 0; };
    std::vector<Bateau> bateaux_;
    Mesh modeleBateau_[B_NB]{}, sillage_{}, faisceau_{}, flamme_{}, lyre_{};
    // WFS-371 : modèles de la plage, construits une fois au chargement ([0] proche, [1] loin / Basse), recopiés à chaque pose
    corniche::Modele mParasol_[2], mTransat_[2], mPaille_[2], mPoste_[2], mScene_[2], mEnceinte_[2], mCandelabre_[2], mGaines_[4][2];
    corniche::Modele mTabouret_, mTable_, mPouf_, mBouteille_, mPoteauGl_, mMatG_, mAmpoule_, mBuche_[3], mRondin_[3], mComptoir_, mEtagere_;
    std::vector<vec2> lisse_;   // WFS-371 : profil de la lisse à double onde
    std::vector<rivage::Maille> rochersRivage_;   // WFS-380 (RG-09) : modèles des pierres du rivage (faits une fois)
    Material coqueMat_, sillageMat_, eclabMat_, faisceauMat_[3], lyreMat_[3], flammeMat_;
    // WFS-181 : établissements posés, textures de chaume et de bois, atlas des enseignes, animaux
    std::vector<plage::Etab> etabs_;
    Image pailleTex_{}, boisTex_{};
    vie::AtlasTextes atlas_;
    struct Oiseau { int64_t seg = 0; float lat = 0, alt = 0, rayon = 20, phase = 0, sens = 1, vitesse = 10, yaw = 0; bool pose = false; };
    struct Dauphin { int64_t seg; float lat, decal; };
    std::vector<Oiseau> oiseaux_; std::vector<Dauphin> dauphins_;
    std::vector<Mesh> mouette_, dauphin_; Mesh ecume_{};
    Material dauphinMat_;
    int64_t len_ = 1, depart_ = 0;
    bool cuisson_ = false;   // WFS-426 : instance de cuisson (plage::poserVillasKit), jamais enregistrée comme système
    Material mats_[P_COUNT];
    Image palTex_{}, leafTex_{}, barkTex_{}, alepTex_{};   // WFS-383 : écorce du pin d'Alep
    struct Chunk { std::array<Mesh, P_COUNT> m{}; bool lod = false; };
    std::map<int64_t, Chunk> chunks_;   // ancienne gestion (repli, lots::g_lotsDecor = false)
    lots::DecorFixe lots_;   // WFS-268 : décor du tour 0, préparé au chargement
    int64_t limiteTour_ = INT64_MAX;   // WFS-268 : fin des morceaux (longueur du tour pendant la préparation)
    std::vector<std::pair<uint64_t, Mesh>> graveyard_;
    uint64_t frame_ = 0;
    int lastDraws_ = 0;
};

} // namespace

WFS_SYSTEM(Plage, 105)

// WFS-426 : villas de la Corniche posées dans le kit (archi::carte::vider puis poser), sans carte graphique : lues par la cuisson du
// paquet (cartes_v2::cuire). Instance à part, jamais enregistrée : la partie en cours n'est pas touchée.
void plage::poserVillasKit(Track& t) {
    auto p = std::make_unique<Plage>();
    p->poserPourCuisson(t);
}

// ---------------------------------------------------------------- banc d'essai (WFS-139, RG-C5)
// Corniche au tracé 2 en caméra de course (pilote automatique), de jour et de nuit, devant chaque lieu des sections :
// carte-plage-falaise, -tunnel, -tunnel-dedans, -rond-point, -feu, -marina (RG-A), -village (RG-B), et deux vues de dessus
// (carte-plage-montee-dessus, carte-plage-rond-point-dessus) pour vérifier qu'aucun décor ne touche la chaussée.
// WFS-379 : les lacets sont remplacés par une montée simple (« la » : 1re section en montée) : -falaise y est prise, et
// carte-plage-montee-dessus / -montee-courbe-dessus remplacent carte-plage-lacets-dessus / -epingle-dessus.
// WFS-379 (captures demandées au ticket) : WFS_CORNICHE=montee : seulement la montée de la Corniche (ex-lacets) et le parcours
// complet, pour les captures avant (main, lacets) / après (montée simple). Lieux pris de la même façon sur les deux tracés :
// c0 = début de la 1re section qui monte (lacets sur main, montée ici), tunnel = section tunnel :
//  1. montee-<proche|capot>-<jour|nuit>-<1..3> : c0 + 150 m, c0 + 550 m, 120 m avant le tunnel (vue Proche et vue Capot, jour et nuit) ;
//  2. montee-suite-<1..6> : 6 images en roulant, une toutes les 3 s depuis 60 m avant c0, vue Proche, mode Checkpoint (HUD,
//     mini-carte et guidage visibles) ;
//  3. parcours-<proche|capot>-<NNNN> : tour complet en pilote automatique, une image tous les 200 m (NNNN : mètres depuis le départ) ;
//  4. montee-dessus : toute la montée vue de dessus, du début de la montée au tunnel.
// Chaque image est regardée : aucun terrain, rocher, route ni plaque en l'air (RG-03).
static void benchMontee(Game& g, Renderer& r, const std::string& out) {
    ui::chargerPolice(r);
    Track t; t.build(mapById("plage"), trace::versionCarte("plage"));
    const int64_t L = (int64_t)t.segmentCount();
    int64_t c0 = -1, tun = -1;
    for (const trace::Section& s : t.sections()) {
        if (c0 < 0 && s.denivele > 1) c0 = s.debut;
        if (tun < 0 && s.type == trace::Type::Tunnel) tun = s.debut;
    }
    if (c0 < 0 || tun < 0) { WFS_ERR("banc montée (WFS-379) : montée ou tunnel introuvable"); return; }
    auto seg = [](double metres) { return (int64_t)std::lround(metres / SEG_M); };
    WFS_LOG("banc montée (WFS-379) : %lld segments ; montée à %lld (%.0f m), tunnel à %lld (%.0f m)", (long long)L, (long long)c0, c0 * SEG_M, (long long)tun, tun * SEG_M);
    modeCourse() = ModeCourse::Checkpoint;
    const bool regles = courseBenchRulesOn();
    courseBenchRules(true);   // course du banc : HUD, mini-carte et guidage dessinés (comme le banc de la mini-carte)
    auto rouler = [&](int n, double& temps) { for (int i = 0; i < n; i++) { g.update(1.0 / 60); temps += 1.0 / 60; if (i % 30 == 0) g.render(temps); } };
    const int64_t LIEUX[3] = {c0 + seg(150), c0 + seg(550), tun - seg(120)};
    for (bool nuit : {false, true}) for (int v = 0; v < 2; v++) for (int k = 0; k < 3; k++) {
        setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, LIEUX[k] - seg(45))).c_str(), 1);
        if (!g.init(r, "golf", "plage")) continue;
        g.setAutopilot(true); g.camMode = 0; choisirVue(v ? VueCamera::Capot : VueCamera::Proche); g.allerA(Ecran::Course);
        double temps = 400; rouler(60 * 5, temps);
        g.render(temps); g.render(temps + 0.02);
        const std::string nom = std::string("montee-") + (v ? "capot" : "proche") + (nuit ? "-nuit-" : "-jour-") + std::to_string(k + 1);
        r.capturePng(out + "/" + nom + ".png");
        WFS_LOG("capture %s : départ %lld, joueur à %.0f m, altitude %.1f m", nom.c_str(), (long long)LIEUX[k], g.player().dist * M, t.point(g.player().dist, 0).y);
        g.shutdown();
    }
    {   // 2. suite de 6 images en roulant sur la montée
        setenv("WFS_MOMENT", "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, c0 - seg(60))).c_str(), 1);
        if (g.init(r, "golf", "plage")) {
            g.setAutopilot(true); g.camMode = 0; choisirVue(VueCamera::Proche); g.allerA(Ecran::Course);
            double temps = 400; rouler(60 * 4, temps);
            for (int k = 1; k <= 6; k++) {
                rouler(60 * 3, temps); g.render(temps); g.render(temps + 0.02);
                const std::string nom = "montee-suite-" + std::to_string(k);
                r.capturePng(out + "/" + nom + ".png");
                WFS_LOG("capture %s : joueur à %.0f m (montée de %.0f à %.0f m), %.0f km/h, altitude %.1f m", nom.c_str(), g.player().dist * M, c0 * SEG_M, tun * SEG_M, g.player().kmh(), t.point(g.player().dist, 0).y);
            }
            g.shutdown();
        }
    }
    {   // 4. vue de dessus de toute la montée, jusqu'au tunnel (≈ 1,1 km sur main : lacets ; ≈ 1,4 km ici)
        setenv("WFS_MOMENT", "jour", 1);
        setenv("WFS_DEPART", std::to_string(c0).c_str(), 1);
        if (g.init(r, "golf", "plage")) {
            g.setAutopilot(false); g.camMode = 0;
            double temps = 400; rouler(30, temps);
            const Pose a = t.pose(c0), b = t.pose(tun);
            const vec3 cible{(float)(a.x + b.x) / 2, (float)(a.y + b.y) / 2, (float)(a.z + b.z) / 2};
            const float h = std::max(450.f, 0.95f * (float)std::hypot(b.x - a.x, b.z - a.z));
            g_vueDessus.actif = true; g_vueDessus.cible = cible; g_vueDessus.oeil = cible + vec3{0, h, 0.01f}; g_vueDessus.haut = {0, 0, -1}; g_vueDessus.fov = 50;
            g.render(temps); g.render(temps + 0.02); r.capturePng(out + "/montee-dessus.png");
            g_vueDessus.actif = false;
            WFS_LOG("capture montee-dessus : vue de dessus à %.0f m, de %.0f à %.0f m", h, c0 * SEG_M, tun * SEG_M);
            g.shutdown();
        }
    }
    for (int v = 0; v < 2; v++) {   // 3. parcours complet, une image tous les 200 m
        setenv("WFS_MOMENT", "jour", 1); unsetenv("WFS_DEPART");
        if (!g.init(r, "golf", "plage")) continue;
        g.setAutopilot(true); g.camMode = 0; choisirVue(v ? VueCamera::Capot : VueCamera::Proche); g.allerA(Ecran::Course);
        double temps = 400, prochain = 200;
        const double tour = L * SEG_M;
        for (int i = 0; i < 60 * 60 * 8 && prochain < tour; i++) {
            g.update(1.0 / 60); temps += 1.0 / 60;
            const double d = g.player().dist * M;
            if (d < prochain) { if (i % 120 == 0) g.render(temps); continue; }
            g.render(temps); g.render(temps + 0.02);
            char nom[64]; std::snprintf(nom, sizeof nom, "parcours-%s-%04d", v ? "capot" : "proche", (int)prochain);
            r.capturePng(out + "/" + nom + ".png");
            WFS_LOG("capture %s : joueur à %.0f m, altitude %.1f m", nom, d, t.point(g.player().dist, 0).y);
            prochain += 200;
        }
        if (prochain < tour) WFS_ERR("banc montée (WFS-379) : parcours %s arrêté à %.0f m sur %.0f", v ? "capot" : "proche", prochain, tour);
        g.shutdown();
    }
    courseBenchRules(regles);
    unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
}

// WFS-383 (avis agent 3D, RG-01) : sols de la Corniche vus de près, côté terre (s = −1), de jour : pré / garrigue (< 25°), terre et
// maquis (25 à 40°), roche calcaire (> 40°) et leurs fondus, pins d'Alep. Lieux : la montée (colline de 12° au-dessus de la falaise taillée, garrigue et pins, vue
// depuis 30 m : carte-plage-talus) et la zone « rochers » (bandes rocheuses de 15,5°, lues à 40,5° : terre et maquis mêlés de roche calcaire :
// carte-plage-rochers) ; pour chacun, vue depuis l'accotement vers le talus et vue plongeante à 60 m (-haut).
// Les pentes de plus de 40° de la Corniche sont les falaises taillées (bande ROC, texture de roche de WFS-139, inchangée).
// WFS_PLAGE_SOLS=1 : seulement ces vues.
static void vuesSolsCorniche(Game& g, Renderer& r, const std::string& out, Track& t, const char* lieu, int64_t seg) {
    if (seg < 0) { WFS_ERR("banc Corniche : lieu absent pour carte-plage-%s", lieu); return; }
    for (int haut = 0; haut < 2; haut++) {
        setenv("WFS_MOMENT", "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, seg - 30)).c_str(), 1);
        if (!g.init(r, "golf", "plage")) continue;
        g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 60; i++) { g.update(1.0 / 60); if (i % 30 == 0) g.render(400 + i / 60.0); }
        const float m = (float)SEG_M;
        const TrackPoint o = t.point(((double)seg - (haut ? 40 : 15) / m) * SEG, -((float)RW + (haut ? 10.f : 3.f)));
        const TrackPoint c = t.point(((double)seg + (haut ? 60 : 45) / m) * SEG, -((float)RW + (haut ? 90.f : 60.f)));
        g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + (haut ? 60.f : std::strcmp(lieu, "talus") ? 2.5f : 30.f), (float)o.z};
        g_vueDessus.cible = {(float)c.x, (float)c.y + (haut ? 0.f : std::strcmp(lieu, "talus") ? 12.f : 25.f), (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = 60;
        g.render(404); g.render(404.02);
        const std::string nom = std::string("carte-plage-") + lieu + (haut ? "-haut" : "");
        r.capturePng(out + "/" + nom + ".png");
        g_vueDessus.actif = false;
        WFS_LOG("capture %s : sols côté terre (segment %lld)", nom.c_str(), (long long)seg);
        g.shutdown();
    }
}

void benchCorniche(Game& g, Renderer& r, const std::string& out) {
    if (const char* e = std::getenv("WFS_CORNICHE"); e && !std::strcmp(e, "montee")) { benchMontee(g, r, out); return; }   // WFS-379
    Track t; t.build(mapById("plage"), trace::versionCarte("plage"));
    const auto& S = t.sections();
    if (S.empty()) { WFS_ERR("banc Corniche (WFS-139) : la Corniche n'est pas au tracé 2"); return; }
    const int64_t L = (int64_t)t.segmentCount();
    const trace::Section *la = nullptr, *tu = nullptr, *rp = nullptr, *fx = nullptr;
    for (const trace::Section& s : S) {
        if (s.type == trace::Type::Montee && !la) la = &s;   // WFS-379 : début de la montée de la Corniche
        if (s.type == trace::Type::Tunnel && !tu) tu = &s;
        if ((s.type == trace::Type::RondPoint || s.exRondPoint) && !rp) rp = &s;   // WFS-283 : carrefour simple, même place
        if (s.type == trace::Type::Feux && !fx) fx = &s;
    }
    auto vuesSols = [&] {   // WFS-383 : sols de la montée et de la zone « rochers »
        int64_t roc = -1;
        for (int64_t a = 200; a + 200 < L && roc < 0; a += 5) if (!std::strcmp(zoneId(mapById("plage"), a, L), "rochers") && !std::strcmp(zoneId(mapById("plage"), a + 80, L), "rochers")) roc = a + 30;
        vuesSolsCorniche(g, r, out, t, "talus", la ? la->debut + 400 : -1);
        vuesSolsCorniche(g, r, out, t, "rochers", roc);
    };
    if (std::getenv("WFS_PLAGE_SOLS")) { vuesSols(); unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART"); return; }
    if (const char* e = std::getenv("WFS_CORNICHE"); e && !std::strcmp(e, "enseignes")) {   // WFS-568 : enseignes sur mâts, caméra de course
        std::vector<vie::PanneauRoute> P = vie::panneauxRoute(mapById("plage"), t);
        std::stable_sort(P.begin(), P.end(), [](const vie::PanneauRoute& a, const vie::PanneauRoute& b) {   // « NUIT BLANCHE » d'abord (ANO-316)
            return !std::strcmp(vie::textePanneauRoute(a.texte), "NUIT BLANCHE") && std::strcmp(vie::textePanneauRoute(b.texte), "NUIT BLANCHE"); });
        // 2e : « PNEUS 24/7 » (le seul fond qui s'allume la nuit) s'il y en a, sinon un autre commerce
        bool pneus = false;
        for (size_t k = 1; k < P.size() && !pneus; k++) if (!std::strcmp(vie::textePanneauRoute(P[k].texte), "PNEUS 24/7")) { std::swap(P[1], P[k]); pneus = true; }
        if (!pneus) for (size_t k = 1; k < P.size(); k++) if (P[k].texte != P[0].texte) { std::swap(P[1], P[k]); break; }
        for (size_t k = 0; k < P.size() && k < 2; k++) for (int nuit = 0; nuit < 2; nuit++) {
            const std::string nom = "carte-plage-enseigne-" + std::to_string(k + 1) + (nuit ? "-nuit" : "");
            setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
            setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, P[k].seg - (int64_t)(45 / SEG_M))).c_str(), 1);
            g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0; g.allerA(Ecran::Course);
            for (int i = 0; i < 90; i++) { g.update(1.0 / 60); if (i % 30 == 0) g.render(400 + i / 60.0); }
            g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + ".png");
            WFS_LOG("capture %s : « %s », segment %lld", nom.c_str(), vie::textePanneauRoute(P[k].texte), (long long)P[k].seg);
            g.shutdown();
        }
        // WFS-590 (RG-02) : enseignes bandeau en façade du premier café et de la location de scooters, vues du bord de la chaussée
        // côté terre (œil à 1,6 m, 12 m avant), jour et nuit : carte-plage-enseigne-facade-<cafe|scooters>[-nuit]
        for (int ty : {plage::E_CAFE, plage::E_SCOOTERS}) {
            const plage::Etab* e = nullptr;
            for (const plage::Etab& x : plage::etablissements(mapById("plage"), L)) if (x.type == ty && x.seg > 60) { e = &x; break; }
            if (!e) { WFS_ERR("banc corniche-enseignes : établissement %d absent", ty); continue; }
            for (int nuit = 0; nuit < 2; nuit++) {
                const std::string nom = std::string("carte-plage-enseigne-facade-") + (ty == plage::E_CAFE ? "cafe" : "scooters") + (nuit ? "-nuit" : "");
                setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
                setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, e->seg - 30)).c_str(), 1);
                g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
                for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
                const float fl = plage::FACADE_LAT;   // côté terre : latéral négatif (X = −r)
                const TrackPoint o = t.point(((double)e->seg - 12 / SEG_M) * SEG, -((float)RW + 1.f)), c = t.point((double)e->seg * SEG, -fl);
                g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + 1.6f, (float)o.z};
                g_vueDessus.cible = {(float)c.x, (float)c.y + 3.2f, (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = 50;
                g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + ".png");
                g_vueDessus.actif = false;
                WFS_LOG("capture %s : segment %lld", nom.c_str(), (long long)e->seg);
                g.shutdown();
            }
        }
        unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
        return;
    }
    int64_t village = -1;   // village au tracé 2 : sur la descente de la falaise, hors de la montée
    for (int64_t a = 0; a < L && village < 0; a++) {
        const trace::Section* s = trace::sectionA(t, a * SEG);
        if (!std::strcmp(zoneName(mapById("plage"), a, L), "Village de pêcheurs") && s && s->type != trace::Type::Montee && t.pose(a).y > 3) village = a + 40;
    }
    int64_t fete = -1, jeux = -1;
    for (const plage::Lieu& l : plage::lieux(mapById("plage"), L).lieux) { if (l.fete && fete < 0 && l.seg >= 60) fete = l.seg; if (!l.fete && jeux < 0 && l.seg >= 60) jeux = l.seg; }
    if (const char* e = std::getenv("WFS_CORNICHE"); e && !std::strcmp(e, "objets")) {   // WFS-371 : gros plans des objets modélisés
        setenv("WFS_MOMENT", "jour", 1); setenv("WFS_DEPART", "0", 1);
        g.init(r, "golf", "plage"); g.shutdown();   // place les objets : g_objetsBanc
        const OuObjets ob = g_objetsBanc;
        int ecarts = 0;
        // vue libre : œil et cible (latéral signé, décalage le long de la route, hauteur au-dessus de la route) au segment seg
        auto gros = [&](const char* nom, int64_t seg, float latO, float alO, float hO, float latC, float alC, float hC, bool nuit, float fov = 50) {
            if (seg < 0) { ecarts++; WFS_ERR("banc corniche-objets : objet absent pour %s", nom); return; }
            setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
            setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, seg - 30)).c_str(), 1);
            g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
            for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
            const TrackPoint o = t.point(((double)seg + alO / SEG_M) * SEG, latO), c = t.point(((double)seg + alC / SEG_M) * SEG, latC);
            g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + hO, (float)o.z};
            g_vueDessus.cible = {(float)c.x, (float)c.y + hC, (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = fov;
            g.render(404); g.render(404.02); r.capturePng(out + "/corniche-objets-" + nom + (nuit ? "-nuit" : "") + ".png");
            g_vueDessus.actif = false;
            WFS_LOG("capture corniche-objets-%s%s : segment %lld", nom, nuit ? "-nuit" : "", (long long)seg);
            g.shutdown();
        };
        const float R = (float)RW;
        const float pl = ob.parasolLat, pa = ob.parasolAlong;
        gros("parasol", ob.parasol, pl - 4.5f, pa - 3.f, 1.7f + sableY(pl - 4.5f), pl + 0.6f, pa, 1.1f + sableY(pl), false);
        gros("transat", ob.parasol, pl + 3.8f, pa - 2.2f, 1.3f + sableY(pl + 3.8f), pl + 1.25f, pa + 0.35f, 0.35f + sableY(pl + 1.25f), false);
        const float bl = plage::BAR_LAT;
        gros("bar-comptoir", ob.bar, bl - 7.f, -3.5f, 1.8f + sableY(bl - 7), bl - 1.6f, 0.5f, 1.0f + sableY(bl), false);
        gros("bar-comptoir", ob.bar, bl - 7.f, -3.5f, 1.8f + sableY(bl - 7), bl - 1.6f, 0.5f, 1.0f + sableY(bl), true);
        gros("bar-paille", ob.bar, bl + 15.f, -9.f, 1.7f + sableY(bl + 15), bl + 9.f, -3.f, 1.2f + sableY(bl + 9), false);
        gros("poste", ob.poste, ob.posteLat - 9.f, -6.f, 2.0f + sableY(ob.posteLat - 9), ob.posteLat, 0.f, 2.8f + sableY(ob.posteLat), false);
        gros("glissiere", ob.gliss, ob.glissLat - 2.6f, -3.f, 1.1f, ob.glissLat, 1.5f, 0.45f, false);
        gros("rocher", ob.rocher, ob.rocherLat - ob.rocherH * 2.5f - 3.f, -3.f, 1.7f, ob.rocherLat, 0.f, ob.rocherH * 0.3f, false);
        const float lc = (float)ob.lampeCote;
        gros("lampadaire", ob.lampe, lc * (R - 3.5f), -6.f, 1.7f, lc * (R + 0.5f), 0.f, 4.3f, false);
        gros("lampadaire", ob.lampe, lc * (R - 3.5f), -6.f, 1.7f, lc * (R + 0.5f), 0.f, 4.3f, true);
        gros("palmier", ob.palmier, R - 1.f, -7.f, 3.f, ob.palmLat, 0.f, ob.palmH - 0.6f, false);
        gros("scene", fete, plage::SCENE_LAT - 13.f, -9.f, 1.7f + sableY(plage::SCENE_LAT - 13), plage::SCENE_LAT, 0.f, 3.0f + sableY(plage::SCENE_LAT), false);
        gros("scene", fete, plage::SCENE_LAT - 13.f, -9.f, 1.7f + sableY(plage::SCENE_LAT - 13), plage::SCENE_LAT, 0.f, 3.0f + sableY(plage::SCENE_LAT), true);
        gros("feu-de-camp", fete, plage::FETE_LAT - 4.f, 11.f, 1.6f + sableY(plage::FETE_LAT - 4), plage::FETE_LAT - 1.f, 14.f, 0.2f + sableY(plage::FETE_LAT - 1), false);
        WFS_LOG("banc corniche-objets : %d écart(s) %s", ecarts, ecarts ? "ÉCHEC" : "OK");
        unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
        return;
    }
    struct Lieu { const char* nom; int64_t depart; bool nuit; int images = 240; };
    const Lieu LIEUX[] = {
        {"carte-plage-falaise", la ? la->debut + 260 : -1, false}, {"carte-plage-falaise-nuit", la ? la->debut + 260 : -1, true},
        {"carte-plage-tunnel", tu ? tu->debut - 75 : -1, false}, {"carte-plage-tunnel-nuit", tu ? tu->debut - 75 : -1, true},
        {"carte-plage-tunnel-dedans", tu ? tu->debut + 30 : -1, false},
        {"carte-plage-rond-point", rp ? rp->debut - 70 : -1, false}, {"carte-plage-feu", fx ? fx->ligneArret - 30 : -1, false, 40},
        {"carte-plage-marina", rp ? rp->fin + 30 : -1, false}, {"carte-plage-village", village, false},
        // WFS-180 : fête (jour, nuit), jeux de plage, bateaux et jet-skis
        {"carte-plage-fete", fete >= 0 ? fete - 45 : -1, false, 60}, {"carte-plage-fete-nuit", fete >= 0 ? fete - 45 : -1, true, 60},
        {"carte-plage-jeux", jeux >= 0 ? jeux - 40 : -1, false, 60}, {"carte-plage-bateaux", jeux >= 0 ? jeux + 30 : -1, false, 60}};
    for (const Lieu& l : LIEUX) {
        if (l.depart < 0) { WFS_ERR("banc Corniche : section absente pour %s", l.nom); continue; }
        setenv("WFS_MOMENT", l.nuit ? "nuit" : "jour", 1);
        setenv("WFS_DEPART", std::to_string(l.depart).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(true); g.camMode = 0;
        for (int i = 0; i < l.images; i++) { g.update(1.0 / 60); if (i % 60 == 0) g.render(400 + i / 60.0); }
        g.render(404); g.render(404.02); r.capturePng(out + "/" + l.nom + ".png");
        WFS_LOG("capture %s : plage, caméra de course, départ %lld segments, %.0f m", l.nom, (long long)l.depart, g.player().dist * M);
        g.shutdown();
    }
    // vues de dessus : toute la montée (≈ 1,1 km de long, WFS-379), sa 1re courbe, rond-point
    auto dessus = [&](const char* nom, int64_t depart, int64_t centre, float h) {
        setenv("WFS_MOMENT", "jour", 1);
        setenv("WFS_DEPART", std::to_string(depart).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 30; i++) { g.update(1.0 / 60); if (i % 15 == 0) g.render(400 + i / 60.0); }
        const Pose& p = t.pose(centre);
        // la partie reconstruit la même piste : même repère que t (construction déterministe)
        g_vueDessus.actif = true; g_vueDessus.cible = {(float)p.x, (float)p.y, (float)p.z}; g_vueDessus.oeil = g_vueDessus.cible + vec3{0, h, 0.01f};
        g_vueDessus.haut = {0, 0, -1}; g_vueDessus.fov = 50;
        g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + ".png");
        g_vueDessus.actif = false;
        WFS_LOG("capture %s : vue de dessus à %.0f m", nom, h);
        g.shutdown();
    };
    if (la) {   // WFS-379 : centre de la montée (fin de la dernière section en montée avant le tunnel) et milieu de sa 1re courbe
        int64_t fin = la->fin, courbe = -1;
        for (const trace::Section& s : S) { if (s.type == trace::Type::Tunnel) break; if (s.type == trace::Type::Montee && s.debut >= la->debut) { fin = s.fin; if (s.rayon > 0 && courbe < 0) courbe = (s.debut + s.fin) / 2; } }
        dessus("carte-plage-montee-dessus", la->debut + 150, (la->debut + fin) / 2, 1100);
        if (courbe >= 0) dessus("carte-plage-montee-courbe-dessus", courbe - 60, courbe, 260);
    }
    if (rp) dessus("carte-plage-rond-point-dessus", rp->debut - 20, (rp->debut + rp->fin) / 2, 110);
    vuesSols();   // WFS-383
    // WFS-180 : vues depuis la promenade (1,7 m au-dessus du trottoir, à RW + 3 m), tournées vers la fête, les jeux et la mer
    auto promenade = [&](const char* nom, int64_t seg, float recul, float latCible, float hCible, bool nuit, float fov = 55, const vec3* vise = nullptr) {
        if (seg < 0) { WFS_ERR("banc Corniche : lieu absent pour %s", nom); return; }
        setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, seg - 30)).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
        const TrackPoint o = t.point(((double)seg - recul / SEG_M) * SEG, (float)RW + 3), c = t.point((double)seg * SEG, latCible);
        g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + 1.85f, (float)o.z};
        g_vueDessus.cible = {(float)c.x, (float)c.y + hCible, (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = fov;
        if (vise) { g_vueDessus.actif = false; g.render(404); g_vueDessus.actif = true; g_vueDessus.cible = *vise + vec3{0, hCible, 0}; }   // WFS-216 : position dessinée du bateau au temps de la capture (dessineMer)
        g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + ".png");
        g_vueDessus.actif = false;
        WFS_LOG("capture %s : vue depuis la promenade", nom);
        g.shutdown();
    };
    promenade("carte-plage-fete-vue", fete, 22, plage::SCENE_LAT, 1.5f, false);
    promenade("carte-plage-fete-vue-nuit", fete, 22, plage::SCENE_LAT, 1.5f, true);
    promenade("carte-plage-jeux-vue", jeux, 14, plage::VOLLEY_LAT + 8, 0.f, false);
    // WFS-216 (RG-02, ANO-105) : bateaux reconnaissables, à leur taille réelle, seul le cadrage change : jet-skis et leurs sillages
    // (62 à 92 m du bord, ± 60 m le long du rivage : le plus proche, champ de 35°), le yacht le plus proche (30°), le paquebot de
    // 290 m (30°) ; la caméra vise la position dessinée du bateau (dessineMer)
    promenade("carte-plage-bateaux-vue", jeux, 0, (float)RW + 75, 0.f, false, 35, &g_bateaux.jetPos);
    {   // positions des bateaux : lues après un premier chargement de la carte (tirages de la carte, déterministes)
        setenv("WFS_MOMENT", "jour", 1); unsetenv("WFS_DEPART");
        g.init(r, "golf", "plage"); const OuBateaux ob = g_bateaux; g.shutdown();
        WFS_LOG("banc Corniche : yacht le plus proche au segment %lld à %.0f m, paquebot %lld", (long long)ob.yachtSeg, ob.yachtLat, (long long)ob.paquebotSeg);
        if (ob.yachtSeg >= 0) promenade("carte-plage-yacht-vue", ob.yachtSeg, 0, ob.yachtLat, 2.f, false, 30, &g_bateaux.yachtPos);
        else WFS_ERR("banc Corniche : aucun yacht pour carte-plage-yacht-vue");
        if (ob.paquebotSeg >= 0) promenade("carte-plage-paquebot-vue", ob.paquebotSeg, 0, ob.paquebotLat, 15.f, false, 30, &g_bateaux.paquebotPos);
        else WFS_ERR("banc Corniche : pas de paquebot pour carte-plage-paquebot-vue");
    }
    // WFS-181 : bars de plage, casino, cafés, galerie, location de scooters (caméra de course, jour et nuit), mouettes
    // (caméra de course au premier bar, vue de la promenade sur un rocher), dauphins (vue de la promenade, en plein saut).
    // WFS_PLAGE_AVANT=1 : mêmes vues sans WFS-181, suffixe « -avant » (preuve avant / après, lancée en local)
    const bool avant = plage::sansEtabs();
    const std::string suf = avant ? "-avant" : "";
    auto course = [&](const std::string& nom, int64_t depart, bool nuit) {
        setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, depart)).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(true); g.camMode = 0;
        for (int i = 0; i < 60; i++) { g.update(1.0 / 60); if (i % 30 == 0) g.render(400 + i / 60.0); }
        g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + suf + ".png");
        WFS_LOG("capture %s%s : plage, caméra de course, départ %lld segments", nom.c_str(), suf.c_str(), (long long)depart);
        g.shutdown();
    };
    const auto& E = plage::etablissements(mapById("plage"), L);
    auto premier = [&](int type) { for (const plage::Etab& e : E) if (e.type == type) return e.seg; return (int64_t)-1; };
    const struct { const char* nom; int type; } ETABS[] = {{"carte-plage-bar", plage::E_BAR}, {"carte-plage-casino", plage::E_CASINO},
        {"carte-plage-cafe", plage::E_CAFE}, {"carte-plage-galerie", plage::E_GALERIE}, {"carte-plage-scooters", plage::E_SCOOTERS}};
    for (const auto& et : ETABS) {
        const int64_t sg = premier(et.type);
        if (sg < 0) { WFS_ERR("banc Corniche : établissement absent pour %s", et.nom); continue; }
        const int64_t dep = sg - (int64_t)((plage::ETAB_L[et.type] / 2 + 22) / SEG_M);   // 22 m avant le début du lieu
        course(et.nom, dep, false); course(std::string(et.nom) + "-nuit", dep, true);
    }
    if (premier(plage::E_BAR) >= 0) { course("carte-plage-mouettes", premier(plage::E_BAR) - 30, false); course("carte-plage-mouettes-nuit", premier(plage::E_BAR) - 30, true); }
    // positions des animaux : lues dans une partie avec WFS-181 (même en « avant »)
    if (avant) unsetenv("WFS_PLAGE_AVANT");
    setenv("WFS_MOMENT", "jour", 1); setenv("WFS_DEPART", "0", 1);
    g.init(r, "golf", "plage"); const OuAnimaux ou = g_animaux; g.shutdown();
    if (avant) setenv("WFS_PLAGE_AVANT", "1", 1);
    auto vue = [&](const std::string& nom, int64_t seg, float recul, float alCible, float latCible, float hCible, bool nuit, double temps, float fov, float latOeil = (float)RW + 3) {
        if (seg < 0) { WFS_ERR("banc Corniche : animal absent pour %s", nom.c_str()); return; }
        setenv("WFS_MOMENT", nuit ? "nuit" : "jour", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, seg - 30)).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(temps - 2 + i / 60.0); }
        const TrackPoint o = t.point(((double)seg - recul / SEG_M) * SEG, latOeil), c = t.point(((double)seg + alCible / SEG_M) * SEG, latCible);
        g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + 1.85f, (float)o.z};
        g_vueDessus.cible = {(float)c.x, hCible, (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = fov;
        g.render(temps - 0.02); g.render(temps); r.capturePng(out + "/" + nom + suf + ".png");
        g_vueDessus.actif = false;
        WFS_LOG("capture %s%s : vue depuis la promenade", nom.c_str(), suf.c_str());
        g.shutdown();
    };
    // vues de face depuis le trottoir d'en face (1,85 m), de jour et de nuit
    for (const auto& et : ETABS) {
        const int64_t sg = premier(et.type);
        if (sg < 0) continue;
        const bool bar = et.type == plage::E_BAR;
        const float yv = (float)t.pose(sg).y + (bar ? 2.2f : 4.5f), lat = bar ? plage::BAR_LAT : -(plage::FACADE_LAT + 2);
        const float rec = std::max(14.f, plage::ETAB_L[et.type] * 0.75f);
        for (bool nuit : {false, true})
            vue(std::string(et.nom) + "-vue" + (nuit ? "-nuit" : ""), sg, rec, 0, lat, yv, nuit, 404, 60, bar ? -((float)RW + 3) : (float)RW + 3);
    }
    if (ou.rocherSeg >= 0) {
        const float yr = (float)t.pose(ou.rocherSeg).y + ou.rocherY + 0.25f;
        vue("carte-plage-mouettes-posees", ou.rocherSeg, 12, 0, ou.rocherLat, yr, false, 404, 9);
    }
    // saut du premier dauphin au milieu de sa course (même calcul que dessineAnimaux : saut k = 37, 18 m plus loin)
    vue("carte-plage-dauphins", ou.dauphinSeg, 30, 18, ou.dauphinLat, OCEAN_Y + 0.4f, false, 37 * plage::DAUPHIN_P + plage::DAUPHIN_T / 2, 14);
    vue("carte-plage-dauphins-nuit", ou.dauphinSeg, 30, 18, ou.dauphinLat, OCEAN_Y + 0.4f, true, 37 * plage::DAUPHIN_P + plage::DAUPHIN_T / 2, 14);
    unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
}

} // namespace wfs

// ---------------------------------------------------------------- banc d'essai WFS-376 : marina (WFS_BANC=marina)
// Captures du ticket : vues Cockpit et Poursuite depuis la route du port à 80 et 120 km/h, à midi et à l'heure dorée (coucher du
// soleil) ; suite de 4 images en roulant à 120 km/h vers le port (aucun bateau ne doit clignoter au changement de niveau de
// détail, blocs à 200 m) ; gros plan depuis la promenade (coques dans l'eau, poupes au quai, places), vue d'en haut du bassin
// (pontons, chenal, espacement), vue de loin (≥ 200 m) ; une vue en qualité Basse. Triangles et appels de dessin du décor de chaque
// vue au journal. Le banc n'utilise que l'API du jeu et la vue libre de la carte : il tourne aussi sur main (captures « avant »).
namespace wfs {
void benchMarina(Game& g, Renderer& r, const std::string& out) {
    const MapDef& carte = mapById("plage");
    Track t; t.build(carte, trace::versionCarte("plage"));
    const int64_t L = (int64_t)t.segmentCount();
    int64_t m0 = -1;   // début du port de plaisance au bord de l'eau (route au niveau de la promenade)
    for (int64_t a = 0; a < L && m0 < 0; a++) if (!std::strcmp(zoneName(carte, a, L), "Port de plaisance") && std::fabs(t.pose(a).y) < 0.5) m0 = a;
    if (m0 < 0) { WFS_ERR("banc marina (WFS-376) : port de plaisance introuvable"); return; }
    const int64_t cible = m0 + (int64_t)(140 / SEG_M);   // la voiture à 140 m dans le port
    const int64_t depart = std::max<int64_t>(0, cible - (int64_t)(600 / SEG_M));
    auto comptes = [&](const std::string& nom) {
        const Renderer::ComptesImage& c = r.comptesImage();
        WFS_LOG("%s : décor %u triangles en %u appels de dessin ; image entière %u triangles", nom.c_str(), c.triangles[Renderer::FAM_DECOR],
                c.appels[Renderer::FAM_DECOR], c.triangles[0] + c.triangles[1] + c.triangles[2]);
    };
    auto capture = [&](const std::string& nom) { g.render(404); g.render(404.02); r.capturePng(out + "/" + nom + ".png"); comptes(nom); };
    const char* seul = std::getenv("WFS_MARINA_SEUL");   // essai local : seulement les captures dont le nom commence par ce préfixe
    auto garder = [&](const std::string& nom) { return !seul || nom.rfind(seul, 0) == 0; };
    // roule jusqu'au segment voulu à la vitesse voulue : pilote automatique (plein gaz) sous la vitesse, roue libre au-dessus
    auto rouler = [&](int64_t jusque, double kmh, int imagesMax = 6000) {
        for (int i = 0; i < imagesMax; i++) {
            g.setAutopilot(g.player().kmh() < kmh);
            g.update(1.0 / 60);
            if (i % 60 == 0) g.render(400 + i / 60.0);
            if ((int64_t)std::floor(g.player().dist / SEG) >= jusque) break;
        }
        g.setAutopilot(true);
    };
    auto lancer = [&](const char* moment, VueCamera v) {
        setenv("WFS_MOMENT", moment, 1);
        setenv("WFS_DEPART", std::to_string(depart).c_str(), 1);
        choisirVue(v);
        g.init(r, "golf", "plage"); g.camMode = 0;
    };
    const struct { const char* nom; VueCamera v; } VUES[] = {{"cockpit", VueCamera::Cockpit}, {"poursuite", VueCamera::Poursuite}};
    for (const char* mo : {"midi", "doree"}) for (const auto& vu : VUES) for (int kmh : {80, 120}) {
        const std::string nom = std::string("marina-") + vu.nom + "-" + std::to_string(kmh) + "-" + mo;
        if (!garder(nom)) continue;
        lancer(mo, vu.v);
        rouler(cible, kmh);
        capture(nom);
        WFS_LOG("capture %s : %.0f km/h, %.0f m", nom.c_str(), g.player().kmh(), g.player().dist * M);
        g.shutdown();
    }
    if (garder("marina-suite")) {   // suite de 6 images à 120 km/h (0,5 s, 16,7 m entre deux images) en roulant dans le port, la
        // rangée du quai à l'écran : les blocs du port devant passent un à un le seuil de détail (point le plus proche à moins de
        // 200 m de la voiture). L'image où un bloc passe le seuil se voit au saut du nombre de triangles du décor (> 2 000).
        lancer("midi", VueCamera::Poursuite);
        rouler(m0 + (int64_t)(30 / SEG_M), 120);
        uint32_t avant = 0;
        for (int k = 1; k <= 6; k++) {
            rouler(INT64_MAX, 120, 30);
            const std::string nom = "marina-suite-" + std::to_string(k);
            capture(nom);
            const uint32_t tri = r.comptesImage().triangles[Renderer::FAM_DECOR];
            WFS_LOG("%s : %.0f m dans le port%s", nom.c_str(), g.player().dist * M - (double)m0 * SEG_M,
                    k > 1 && tri > avant + 2000 ? " — un bloc du port passe ici au niveau détaillé (seuil de 200 m)" : "");
            avant = tri;
        }
        g.shutdown();
    }
    if (garder("marina-poursuite-120-midi-basse")) {   // qualité Basse (téléphone de l'utilisateur) : comme marina-poursuite-120-midi
        const int qualite = ecrans::reglages().qualite; const bool basse = r.qualiteBasse;
        ecrans::reglages().qualite = ecrans::QUALITE_BASSE; r.qualiteBasse = true;
        lancer("midi", VueCamera::Poursuite);
        rouler(cible, 120);
        capture("marina-poursuite-120-midi-basse");
        g.shutdown();
        ecrans::reglages().qualite = qualite; r.qualiteBasse = basse;
    }
    choisirVue(VueCamera::Poursuite);
    // vues libres, voiture arrêtée : œil (segment, distance à l'axe, hauteur au-dessus de la route) et point visé (segment, distance à
    // l'axe, altitude) ; le niveau de détail du décor suit la VOITURE (segment sV, par défaut celui de l'œil), pas la caméra
    auto vueLibre = [&](const std::string& nom, const char* moment, int64_t sO, float latO, float hO, int64_t sC, float latC, float yC, float fov, int64_t sV = -1) {
        if (!garder(nom)) return;
        setenv("WFS_MOMENT", moment, 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, (sV >= 0 ? sV : sO) - 30)).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
        for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
        const TrackPoint o = t.point((double)sO * SEG, latO), c = t.point((double)sC * SEG, latC);
        g_vueDessus.actif = true; g_vueDessus.oeil = {(float)o.x, (float)o.y + hO, (float)o.z};
        g_vueDessus.cible = {(float)c.x, yC, (float)c.z}; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = fov;
        capture(nom);
        g_vueDessus.actif = false;
        g.shutdown();
    };
    const float R = (float)RW;
    const int64_t s15 = (int64_t)(15 / SEG_M), s40 = (int64_t)(40 / SEG_M), s100 = (int64_t)(100 / SEG_M), s260 = (int64_t)(260 / SEG_M);
    if (garder("marina-poursuite-80-nuit")) {   // nuit : coques et mâts éclairés par les lampadaires du quai
        lancer("nuit", VueCamera::Poursuite);
        rouler(cible, 80);
        capture("marina-poursuite-80-nuit");
        g.shutdown();
    }
    for (const char* mo : {"midi", "doree", "nuit"})   // promenade : personne debout (1,7 m) au bord du trottoir, regard vers les poupes
        vueLibre(std::string("marina-gros-plan-") + mo, mo, cible, R + 4.5f, 1.8f, cible + s15, R + 15, OCEAN_Y + 1.2f, 55);
    vueLibre("marina-bassin", "midi", cible - s40, R - 5, 28, cible + s40, R + 28, OCEAN_Y, 60);   // vue d'en haut (28 m)
    // de loin : voiture 260 m avant le port (tout le port dans les blocs allégés), œil sur l'eau à 250 m du quai
    vueLibre("marina-loin", "midi", m0 + s100, R + 250, OCEAN_Y + 6 - (float)t.pose(m0 + s100).y, m0 + s100, R + 15, OCEAN_Y + 5, 24, m0 - s260);
    // même cadrage, voiture dans le port (blocs détaillés) : comparaison des deux niveaux de détail
    vueLibre("marina-loin-detail", "midi", m0 + s100, R + 250, OCEAN_Y + 6 - (float)t.pose(m0 + s100).y, m0 + s100, R + 15, OCEAN_Y + 5, 24, m0 + s100);
    unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
}
} // namespace wfs

// ---------------------------------------------------------------- banc d'essai WFS-380 : vraie mer (WFS_BANC=mer)
// Captures du ticket (RG, « Captures demandées ») : front de mer depuis la promenade, soleil dans le dos (1) et face au soleil (2) ;
// bord de l'eau en gros plan, jour (3) et nuit (4, reflets des lampadaires), suite de 4 images à 0,25 s (5, les vagues bougent),
// bassin de la marina, sillage d'un jet-ski. La rivière de la Ville : banc « ville » (WFS_VILLE_LIEU=carte-ville-pont). Le banc
// n'utilise que l'API du jeu et la vue libre de la carte : il tourne aussi sur main (captures « avant »).
namespace wfs {
void benchMer(Game& g, Renderer& r, const std::string& out) {
    const MapDef& carte = mapById("plage");
    Track t; t.build(carte, trace::versionCarte("plage"));
    const int64_t L = (int64_t)t.segmentCount();
    const float R = (float)RW;
    const bool t2 = !trace::sections(t).empty();
    // soleil des vues du banc (scène dédiée : soleil du jeu, game.cpp, direction VERS le soleil) projeté au sol : plage la mieux
    // orientée pour avoir le soleil dans le dos ; la vue face au soleil pose un soleil bas au-dessus du large (VueDessus::soleil)
    const vec3 S = normalize(vec3{-0.45f, 0.f, -0.5f});
    int64_t dos = -1; float bDos = -2;
    for (int64_t a = 200; a + 200 < L; a += 5) {
        const char* z = zoneId(carte, a, L);
        if (!std::strcmp(z, "marina") || !std::strcmp(z, "rochers") || std::fabs(t.pose(a).y) > 0.3) continue;
        bool plat = true;   // plage droite sur ±60 m (pas de virage serré, route au niveau de la promenade)
        for (int64_t k = a - 50; k <= a + 50 && plat; k += 10) plat = std::fabs(t.pose(k).y) < 0.3 && !std::strcmp(zoneId(carte, k, L), z);
        if (!plat) continue;
        const TrackPoint p = t.point((double)a * SEG, 0);
        const vec3 rr{(float)std::cos(p.th), 0, (float)std::sin(p.th)};
        if (-dot(rr, S) > bDos) { bDos = -dot(rr, S); dos = a; }
    }
    if (dos < 0) { WFS_ERR("banc mer (WFS-380) : aucune plage au niveau de la route"); return; }
    WFS_LOG("banc mer : plage soleil dans le dos au segment %lld (%.2f)", (long long)dos, bDos);
    const char* seul = std::getenv("WFS_MER_SEUL");   // essai local : seulement les captures dont le nom commence par ce préfixe
    auto garder = [&](const std::string& nom) { return !seul || nom.rfind(seul, 0) == 0; };
    const float merY = t2 ? OCEAN_Y : 0.f;   // niveau de la mer (absolu au tracé 2, sinon par rapport à la route)
    // vue libre : œil (segment, distance à l'axe, hauteur au-dessus de la route), point visé (segment, distance à l'axe, altitude) ;
    // temps : instants des images (une capture par instant). Caméra du banc de l'eau (eau_banc.h) : la carte est dessinée comme en
    // course (éclairage physique, lampadaires allumés la nuit autour de la voiture, arrêtée 36 m avant l'œil) ; soleil bas et visée
    // d'un bateau : vue libre de la Corniche (scène dédiée, soleil choisi)
    auto vue = [&](const std::string& nom, const char* moment, int64_t sO, float latO, float hO, int64_t sC, float latC, float yC, float fov,
                   std::vector<double> temps = {404.0}, const vec3* vise = nullptr) {
        if (!garder(nom)) return;
        const bool dediee = vise || !std::strcmp(moment, "soleil-bas");
        setenv("WFS_MOMENT", !std::strcmp(moment, "nuit") ? "nuit" : "midi", 1);
        setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, sO - 30)).c_str(), 1);
        g.init(r, "golf", "plage"); g.setAutopilot(false); g.camMode = 0;
        if (!dediee) g.allerA(Ecran::Course);
        g.modeManette = !dediee;   // commandes tactiles masquées (comme à la manette) : rien devant l'eau
        for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
        const TrackPoint o = t.point((double)sO * SEG, latO), c = t.point((double)sC * SEG, latC);
        const vec3 oeil{(float)o.x, (float)o.y + hO, (float)o.z};
        vec3 cible{(float)c.x, yC, (float)c.z};
        if (vise) { g.render(temps[0]); cible = *vise; }
        if (dediee) { g_vueDessus.actif = true; g_vueDessus.oeil = oeil; g_vueDessus.cible = cible; g_vueDessus.haut = {0, 1, 0}; g_vueDessus.fov = fov; }
        else eau::vueBanc(true, oeil, cible, fov);
        if (!std::strcmp(moment, "soleil-bas")) {   // soleil 5° au-dessus du large, droit devant : traînée de reflets (RG-02)
            const TrackPoint m = t.point((double)sC * SEG, 0); const vec3 rr{(float)std::cos(m.th), 0, (float)std::sin(m.th)};
            g_vueDessus.soleil = normalize(rr * std::cos(0.087f) + vec3{0, std::sin(0.087f), 0});
        }
        for (int i = 0; i < 90 && !dediee; i++) g.render(temps[0] - 1.6 + i / 60.0);   // exposition de l'œil adaptée à la nouvelle vue
        for (size_t k = 0; k < temps.size(); k++) {
            const std::string n = temps.size() > 1 ? nom + "-" + std::to_string(k + 1) : nom;
            g.render(temps[k] - 0.02); g.render(temps[k]); r.capturePng(out + "/" + n + ".png");
            WFS_LOG("capture %s (t = %.2f s)", n.c_str(), temps[k]);
        }
        g_vueDessus.actif = false; g_vueDessus.soleil = {}; eau::vueBanc(false); g.modeManette = false;
        g.shutdown();
    };
    const int64_t s30 = (int64_t)(30 / SEG_M), s8 = (int64_t)(8 / SEG_M);
    // 1, 2 : depuis la promenade (1,7 m au-dessus du trottoir), regard vers le large
    vue("mer-promenade-dos", "midi", dos, R + 3, 1.85f, dos + s30, R + 160, merY, 60);
    vue("mer-promenade-soleil", "soleil-bas", dos, R + 3, 1.85f, dos + s30, R + 160, merY, 60);
    // 3, 4 : bord de l'eau en gros plan (debout sur le sable mouillé, 1,7 m), écume et turquoise ; la nuit, les lampadaires
    const float hSable = sableY(R + 40) + 1.7f;
    vue("mer-bord", "midi", dos, R + 40, hSable, dos + s8, R + 54, merY, 60);
    vue("mer-bord-nuit", "nuit", dos, R + 40, hSable, dos + s8, R + 54, merY, 60);
    // nuit, depuis l'eau (baigneur, 1,5 m au-dessus de la mer, 15 m du bord) vers la promenade : les lampadaires se reflètent en
    // traînées sur l'eau entre lui et la plage (RG-02)
    vue("mer-reflets-nuit", "nuit", dos, R + 62, merY + 1.5f, dos + s30, R + 6, 3.f + (t2 ? 0.f : 0.f), 60);
    // 5 : suite de 4 images à 0,25 s : même cadrage, les vagues et l'écume bougent
    vue("mer-suite", "midi", dos, R + 40, hSable, dos + s8, R + 54, merY, 60, {404.0, 404.25, 404.5, 404.75});
    // marina (bassin calme, RG-05) : vue depuis la promenade du port
    int64_t m0 = -1;
    for (int64_t a = 0; a < L && m0 < 0; a++) if (!std::strcmp(zoneName(carte, a, L), "Port de plaisance") && std::fabs(t.pose(a).y) < 0.5) m0 = a;
    if (m0 >= 0) vue("mer-marina", "midi", m0 + (int64_t)(140 / SEG_M), R + 4.5f, 1.8f, m0 + (int64_t)(155 / SEG_M), R + 15, OCEAN_Y + 0.2f, 55);
    // B1 (lead dev) : 2e vue du port, d'en haut (28 m), tout le bassin entre les pontons : eau calme, sans écume
    if (m0 >= 0) vue("mer-marina-bassin", "midi", m0 + (int64_t)(100 / SEG_M), R - 5, 28, m0 + (int64_t)(180 / SEG_M), R + 28, OCEAN_Y, 60);

    // sillage d'un jet-ski (RG-04) : le plus proche du point de vue, champ de 35°
    {
        setenv("WFS_MOMENT", "jour", 1); setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, dos - 30)).c_str(), 1);
        g.init(r, "golf", "plage"); g.render(404); g.shutdown();
    }
    vue("mer-sillage", "midi", dos, R + 3, 8.f, dos, R + 75, merY, 14, {404.0}, &g_bateaux.jetPos);
    // éclaboussure d'un dauphin qui sort de l'eau (RG-04) : 0,15 s après la sortie, depuis la promenade (champ de 14°)
    {
        setenv("WFS_MOMENT", "jour", 1); unsetenv("WFS_DEPART");
        g.init(r, "golf", "plage"); const OuAnimaux ou = g_animaux; g.shutdown();
        if (ou.dauphinSeg >= 0)
            vue("mer-eclaboussure", "midi", ou.dauphinSeg - (int64_t)(30 / SEG_M), R + 3, 1.85f, ou.dauphinSeg, ou.dauphinLat, OCEAN_Y + 0.3f, 14,
                {37.0 * plage::DAUPHIN_P + 0.15});
        if (ou.dauphinSeg >= 0)   // WFS-401 (RG-04) : gros plan depuis l'eau (22 m, 1,6 m), sortie du saut k = 37 (15,25 m plus loin), 0,2 et 0,45 s
            vue("mer-eclaboussure-pres", "midi", ou.dauphinSeg + (int64_t)(4 / SEG_M), ou.dauphinLat - 22, OCEAN_Y + 1.6f - (float)t.pose(ou.dauphinSeg).y, ou.dauphinSeg + (int64_t)(15.25f / SEG_M), ou.dauphinLat, OCEAN_Y + 0.4f, 35, {37.0 * plage::DAUPHIN_P + 0.2, 37.0 * plage::DAUPHIN_P + 0.45});
        else WFS_ERR("banc mer : aucun dauphin pour mer-eclaboussure");
    }
    // côte rocheuse (RG-09) : blocs d'enrochement et galets au bord de l'eau, écume contre la roche, vue depuis l'eau (2,5 m)
    int64_t roc = -1;
    for (int64_t a = 200; a + 200 < L && roc < 0; a += 5) if (!std::strcmp(zoneId(carte, a, L), "rochers") && !std::strcmp(zoneId(carte, a + 60, L), "rochers")) roc = a + 30;
    if (roc >= 0) {
        vue("mer-rochers", "midi", roc, R + 75, merY + 2.5f, roc + s30, R + 36, merY, 55);
        vue("mer-rochers-nuit", "nuit", roc, R + 75, merY + 2.5f, roc + s30, R + 36, merY, 55);
        vue("mer-lune-suite", "nuit", roc, R + 75, merY + 2.5f, roc + s30, R + 36, merY, 55, {404.0, 404.25, 404.5, 404.75});   // WFS-401 (B3) : paillettes de lune
    } else WFS_ERR("banc mer : aucune côte rocheuse");
    int64_t fal = -1;   // WFS-401 (R8) : pied de la falaise (route à plus de 12 m au-dessus de la mer sur ± 48 m), vue depuis l'eau
    for (int64_t a = 100; t2 && a + 100 < L && fal < 0; a += 10) { bool h = true; for (int64_t k = a - 40; k <= a + 40 && h; k += 10) h = t.pose(k).y - OCEAN_Y > 12; if (h) fal = a; }
    const float D = fal >= 0 ? (float)t.pose(fal).y - OCEAN_Y : 0, pied = R + 4.8f + std::max(3.f, 0.25f * D) + std::max(3.f, 0.3f * D);   // pied (profilFalaise)
    if (fal >= 0) { vue("mer-falaise", "midi", fal, R + 32, OCEAN_Y + 1.6f - (float)t.pose(fal).y, fal + s8, R + 15, OCEAN_Y + 0.5f, 55);
        vue("mer-falaise-blocs", "midi", fal + s30, pied + 9, OCEAN_Y + 1.2f - (float)t.pose(fal + s30).y, fal + s30 + s8, pied - 1, OCEAN_Y + 0.2f, 45); } else WFS_ERR("banc mer : aucune falaise");   // R8 : blocs dans l'eau
    // RG-05 : la même eau dans la Ville : rivière sous le pont, vue depuis l'eau vers le pont et ses quais, jour et nuit
    if (trace::carteActive("ville")) {
        Track tv; tv.build(mapById("ville"), trace::versionCarte("ville"));
        int64_t pont = -1, pontFin = -1;
        for (const trace::Section& sc : trace::sections(tv)) if (sc.type == trace::Type::Pont) { pont = sc.debut; pontFin = sc.fin; break; }
        if (pont >= 0) for (const char* mo : {"midi", "nuit"}) {
            const std::string nom = std::string("mer-ville-riviere") + (std::strcmp(mo, "nuit") ? "" : "-nuit");
            if (!garder(nom)) continue;
            const int64_t mil = (pont + pontFin) / 2;
            setenv("WFS_MOMENT", mo, 1);
            setenv("WFS_DEPART", std::to_string(std::max<int64_t>(0, mil - 30)).c_str(), 1);
            g.init(r, "golf", "ville"); g.setAutopilot(false); g.camMode = 0; g.allerA(Ecran::Course); g.modeManette = true;
            for (int i = 0; i < 120; i++) { g.update(1.0 / 60); if (i % 40 == 0) g.render(400 + i / 60.0); }
            // depuis la rivière (60 m en aval, 2,5 m au-dessus de l'eau), regard vers le pont : le tablier, les deux quais, l'eau trouble
            const float yEau = (float)tv.point((double)mil * SEG, 0).y - 5.5f;
            const TrackPoint o = tv.point((double)mil * SEG, R + 60), c = tv.point((double)mil * SEG, 0);
            eau::vueBanc(true, {(float)o.x, yEau + 2.5f, (float)o.z}, {(float)c.x, yEau + 2.f, (float)c.z}, 70);
            for (int i = 0; i < 90; i++) g.render(402.4 + i / 60.0);
            g.render(403.98); g.render(404); r.capturePng(out + "/" + nom + ".png");
            WFS_LOG("capture %s : rivière de la Ville sous le pont", nom.c_str());
            eau::vueBanc(false); g.modeManette = false;
            g.shutdown();
        } else WFS_ERR("banc mer : pont de la Ville introuvable");
    }
    unsetenv("WFS_MOMENT"); unsetenv("WFS_DEPART");
}
} // namespace wfs
