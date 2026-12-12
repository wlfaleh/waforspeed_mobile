// Évol (ANO-318, WFS-600) : plus de « glisse en crabe » contre la glissière ni de pivot au coup de volant.
// Scénario de la vidéo de l'utilisateur rejoué sans GPU sur la Corniche (départ arrêté, gaz jusqu'à 55 km/h) :
//  1. coup de volant à fond à gauche 0,3 s puis à droite 0,3 s, puis frein tenu : dérive (cap − trajectoire) ≤ 6° ;
//  2. volant tenu à 60 % jusqu'à la glissière, puis frein tenu : 0,5 s après le premier contact, la voiture est alignée
//     sur sa trajectoire (dérive ≤ 10°) tant qu'elle avance (avant la correction : 52° pendant plus d'une seconde) ;
//  3. accident à 90 km/h (impact 1) : la caisse tourne pour de vrai (aucun tête-à-queue seulement dessiné, spinYaw = 0) et
//     la dérive reste ≤ 30° (avant : rotation dessinée jusqu'à 290° pendant que la trajectoire allait tout droit).
// GT500 (propulsion 466 ch), 208 (traction), SF90 (4 roues motrices) ; aide à la direction activée et désactivée.
// usage : test_evol_glissiere
#include <cmath>
#include <cstdio>
#include "../src/game/conduite_banc.h"
using namespace wfs;

namespace {
struct Resultat { double deriveMax = 0, deriveApresContact = 0; bool contact = false; };

Resultat rouler(const char* voiture, int scenario, bool aide) {
    Track& t = banc_conduite::piste("plage");
    const bool avant = g_conduiteMonde; g_conduiteMonde = true;
    Player p; p.reset(carById(voiture)); p.aide = aide ? Aide::Activee : Aide::Desactivee;
    p.dist = 0; p.position = t.wrap(0); p.speed = 0;
    const double dt = 1.0 / 120, edge = t.map() ? t.map()->edge : 1.6;
    double tt = 0, t0 = -1, tContact = -1;
    Resultat r;
    for (int n = 0; n < 120 * 20; n++, tt += dt) {
        DriveInput in;
        if (t0 < 0) { in.gas = true; if (p.kmh() >= 55) t0 = tt; }
        else {
            const double k = tt - t0;
            if (k > 6) break;
            if (scenario == 1) { in.steer = k < 0.3 ? -1.f : k < 0.6 ? 1.f : 0.f; in.gas = k < 0.6; in.brake = k >= 0.6; }
            else { in.steer = -0.6f; in.gas = tContact < 0; in.brake = tContact >= 0; }
        }
        p.update(dt, in, t, true);
        if (t0 < 0) continue;
        if (tContact < 0 && std::abs(p.playerX) >= edge - 1e-6) { tContact = tt; r.contact = true; }
        if (p.monde.u() < 2) continue;   // en marche arrière ou presque arrêtée : arc de recul, hors mesure
        const double derive = std::abs(std::atan2(p.monde.v(), std::abs(p.monde.u()))) * 180 / 3.14159265358979;
        r.deriveMax = std::max(r.deriveMax, derive);
        if (tContact >= 0 && tt > tContact + 0.5) r.deriveApresContact = std::max(r.deriveApresContact, derive);
    }
    g_conduiteMonde = avant;
    return r;
}
}

static double accident(double& spinMax) {
    Track& t = banc_conduite::piste("plage");
    const bool avant = g_conduiteMonde; g_conduiteMonde = true;
    Player p; p.reset(carById("golf")); p.aide = Aide::Activee; p.dist = 0; p.position = t.wrap(0);
    double t0 = -1, tt = 0, maxB = 0; spinMax = 0;
    for (int n = 0; n < 120 * 20; n++, tt += 1.0 / 120) {
        DriveInput in; in.gas = true;
        if (t0 < 0 && p.kmh() >= 90) { t0 = tt; p.accident(1.0, 1); }
        p.update(1.0 / 120, in, t, true);
        if (t0 < 0) continue;
        maxB = std::max(maxB, std::abs(std::atan2(p.monde.v(), std::max(std::abs(p.monde.u()), 0.5))) * 180 / 3.14159265358979);
        spinMax = std::max(spinMax, std::abs(p.spinYaw));
        if (tt - t0 > 3) break;
    }
    g_conduiteMonde = avant;
    return maxB;
}

int main() {
    int ecarts = 0;
    {
        double spin = 0; const double b = accident(spin);
        const bool ok = b <= 30 && spin == 0;
        std::printf("accident à 90 km/h : dérive max %4.1f° (≤ 30°), tête-à-queue dessiné %.2f rad (0) %s\n", b, spin, ok ? "OK" : "ÉCART");
        ecarts += !ok;
    }
    for (const char* v : {"mustang", "p208", "sf90"})
        for (bool aide : {true, false}) {
            const Resultat a = rouler(v, 1, aide), b = rouler(v, 2, aide);
            const bool okA = a.deriveMax <= 6, okB = b.contact && b.deriveApresContact <= 10;
            std::printf("%-8s aide %-3s : coup de volant G/D puis frein, dérive max %4.1f° (≤ 6°) %s ; contre la glissière, dérive "
                        "0,5 s après le contact %4.1f° (≤ 10°) %s\n", v, aide ? "oui" : "non", a.deriveMax, okA ? "OK" : "ÉCART",
                        b.deriveApresContact, okB ? "OK" : (b.contact ? "ÉCART" : "ÉCART (pas de contact)"));
            ecarts += !okA + !okB;
        }
    std::printf("test_evol_glissiere : %d écart(s)\n", ecarts);
    return ecarts ? 1 : 0;
}
