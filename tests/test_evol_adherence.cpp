// Évol (ANO-318 / WFS-600) : adhérence réaliste de la conduite du jeu (ancienne conduite, celle du téléphone), voiture du joueur.
// Mesures avant (g_avantEvolAdherence : ≈ 2 g, direction d'avant) / après, sans GPU :
//  1. accélération latérale la plus forte (volant à fond, 1 s) à 60, 90, 130 et 180 km/h : après, de 0,85 à 1,05 g (vraie voiture
//     de série au cercle) ; avant, ≈ 2 g ;
//  2. le « pivot » de la vidéo (GT5, 57 km/h, pouce à 60 % après la courbe de réponse) : cap gagné en 0,5 s, au plus 20° après ;
//  3. la direction reste progressive à 90 km/h : un quart, une moitié, trois quarts de volant demandent de plus en plus
//     (au moins 15 % d'écart entre deux paliers sous la limite) ; le quart de volant ne sature pas l'adhérence ;
//  4. un tour de chaque carte, aide activée, volant lâché, gaz tenu : aucune image sur le bas-côté (l'aide ralentit à temps
//     pour 1 g) ; temps du tour avant / après au journal ;
//  5. ordinateurs (Aide::Web) : rien ne change dans leur conduite (limite de toujours).
// usage : test_evol_adherence
#include <cmath>
#include <cstdio>
#include "../src/game/trace_cartes.h"
#include "../src/game/virages_banc.h"
using namespace wfs;
using namespace wfs::banc_virages;

static int echecs = 0;
#define VERIFIE(c, ...) do { if (!(c)) { std::printf("ÉCHEC : " __VA_ARGS__); std::printf("\n"); echecs++; } } while (0)

static float pouce(float x) {   // courbe de réponse du pouce (direction.h, courbePouce) : signe · |x|^1,5, zone morte 3 %
    const float a = std::fabs(x);
    if (a <= 0.03f) return 0.f;
    return (x > 0 ? 1.f : -1.f) * std::pow(std::min(1.f, (a - 0.03f) / 0.97f), 1.5f);
}

static Track ville;
static double lateral(const char* id, double kmh, float volant, Aide a = Aide::Desactivee) {   // g, le plus fort en 1 s
    Player p = voiture(id, a, ville, 50 / M, 0, kmh);
    double m = 0;
    for (int k = 0; k < 120; k++) { p.update(DT, tenir(p, kmh, volant), ville, true); m = std::max(m, std::abs(p.latAcc)); }
    return m / 9.81;
}
static double pivot(const char* id) {   // cap gagné (°) 0,5 s après un coup de pouce à 60 %, 57 km/h
    Player p = voiture(id, Aide::Desactivee, ville, 50 / M, 0, 57);
    for (int k = 0; k < 60; k++) p.update(DT, tenir(p, 57, pouce(0.6f)), ville, true);
    return std::abs(p.heading) * 180 / 3.14159265358979;
}

int main() {
    const bool mondeDefaut = g_conduiteMonde;
    g_conduiteMonde = false;   // conduite du jeu (celle du téléphone, WFS-258 RG-00)
    ville.build(mapById("ville"), trace::versionCarte("ville"));

    std::printf("## 1. accélération latérale la plus forte, volant à fond (g) : avant → après\n");
    for (const char* id : {"golf", "mustang", "gallardo", "compass"}) {
        std::printf("- %-9s", id);
        for (double kmh : {60.0, 90.0, 130.0, 180.0}) {
            g_avantEvolAdherence = true; const double a0 = lateral(id, kmh, 1.f);
            g_avantEvolAdherence = false; const double a1 = lateral(id, kmh, 1.f);
            std::printf(" | %3.0f km/h : %.2f → %.2f", kmh, a0, a1);
            VERIFIE(a1 >= 0.85 && a1 <= 1.05, "%s à %.0f km/h : %.2f g au volant à fond (attendu 0,85 à 1,05 g)", id, kmh, a1);
        }
        std::printf("\n");
    }

    std::printf("## 2. pivot de la vidéo : cap gagné 0,5 s après un coup de pouce à 60 %%, 57 km/h\n");
    for (const char* id : {"mustang", "golf"}) {
        g_avantEvolAdherence = true; const double c0 = pivot(id);
        g_avantEvolAdherence = false; const double c1 = pivot(id);
        std::printf("- %s : %.1f° → %.1f°\n", id, c0, c1);
        VERIFIE(c1 <= 20, "%s : le coup de pouce fait encore pivoter la caisse de %.1f° en 0,5 s", id, c1);
    }

    std::printf("## 3. direction progressive à 90 km/h (golf, g) : quart / moitié / trois quarts / à fond\n");
    for (int avant = 1; avant >= 0; avant--) {
        g_avantEvolAdherence = avant;
        double a[4]; int i = 0;
        for (float v : {0.25f, 0.5f, 0.75f, 1.f}) a[i++] = lateral("golf", 90, v);
        std::printf("- %s : %.2f / %.2f / %.2f / %.2f\n", avant ? "avant" : "après", a[0], a[1], a[2], a[3]);
        if (!avant) {
            VERIFIE(a[0] < 0.95 * a[3], "un quart de volant sature déjà l'adhérence (%.2f g pour %.2f g à fond)", a[0], a[3]);
            VERIFIE(a[1] > 1.15 * a[0], "moitié de volant pas plus forte qu'un quart (%.2f / %.2f g)", a[1], a[0]);
            VERIFIE(a[2] >= a[1], "trois quarts de volant moins forts que la moitié (%.2f / %.2f g)", a[2], a[1]);
        }
    }
    g_avantEvolAdherence = false;

    std::printf("## 4. un tour, aide activée, volant lâché, gaz tenu (golf) : temps avant → après, images sur le bas-côté\n");
    for (const char* carte : {"ville", "plage", "campagne", "circuit"}) {
        Track t; t.build(mapById(carte), trace::versionCarte(carte));
        const double lg = t.length();
        double tps[2] = {0, 0}; int herbe[2] = {0, 0}; double vmax[2] = {0, 0};
        for (int avant = 1; avant >= 0; avant--) {
            g_avantEvolAdherence = avant;
            Player p = voiture("golf", Aide::Activee, t, 20 / M, 0, 0);
            int k = 0;
            for (; k < 120 * 600 && p.dist < 20 / M + lg; k++) {
                DriveInput in; in.gas = true;
                p.update(DT, in, t, true);
                if (std::abs(p.playerX) > 1) herbe[avant]++;
                vmax[avant] = std::max(vmax[avant], p.kmh());
            }
            tps[avant] = k * DT;
        }
        g_avantEvolAdherence = false;
        std::printf("- %-9s : %.1f s → %.1f s ; bas-côté %d → %d images ; pointe %.0f → %.0f km/h\n", carte, tps[1], tps[0], herbe[1], herbe[0], vmax[1], vmax[0]);
        VERIFIE(herbe[0] == 0, "%s : %d images sur le bas-côté, aide activée, volant lâché", carte, herbe[0]);
        VERIFIE(tps[0] < 590, "%s : tour non fini", carte);
    }

    std::printf("## 5. ordinateurs (Aide::Web) : conduite inchangée\n");
    g_avantEvolAdherence = true; const double w0 = lateral("golf", 90, 1.f, Aide::Web);
    g_avantEvolAdherence = false; const double w1 = lateral("golf", 90, 1.f, Aide::Web);
    std::printf("- golf, ordinateur, 90 km/h, volant à fond : %.2f g → %.2f g\n", w0, w1);
    VERIFIE(w0 == w1, "la conduite des ordinateurs a changé (%.2f → %.2f g)", w0, w1);

    g_conduiteMonde = mondeDefaut;
    std::printf("adhérence réaliste (Évol) : %s\n", echecs ? "ÉCHEC" : "OK");
    return echecs ? 1 : 0;
}
