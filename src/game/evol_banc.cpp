// WaForSpeed — Évol (ANO-318) : banc « evol-crabe » (WFS_BANC=evol-crabe). Rejoue dans la vraie partie (Corniche, GT5, vue
// poursuite) la vidéo de l'utilisateur : départ arrêté, gaz jusqu'à 55 km/h, volant tenu à 60 % vers la droite (côté plage, comme la vidéo) jusqu'à la
// glissière, puis frein tenu. Deux passes : « avant » (g_avantEvol318 et g_avantEvolAdherence : comportement de main) puis « apres ». 8 captures
// toutes les 0,15 s à partir du contact : evol-crabe-avant-NN.png / evol-crabe-apres-NN.png ; dérive (cap − trajectoire),
// vitesse et écart au journal ; échec si, après la correction, la dérive dépasse 10° 0,5 s après le contact.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../core/log.h"
#include "../render/renderer.h"
#include "../ui/text.h"
#include "course_system.h"
#include "game.h"
#include "track.h"
#include "direction.h"   // courbePouce

namespace wfs {

int benchEvolCrabe(Game& g, Renderer& r, const std::string& out) {
    ui::chargerPolice(r);
    const bool aideAvant = reglagesConduite().aideDirection, reglesAvant = courseBenchRulesOn();
    int ecarts = 0;
    double temps = 9000;
    for (int apres = 0; apres < 2; apres++) {
        g_avantEvol318 = !apres; g_avantEvolAdherence = !apres;   // avant : aussi l'ancienne limite en virage (≈ 2 g)
        const char* q = apres ? "apres" : "avant";
        reglagesConduite().aideDirection = false;   // comme sur la vidéo : le joueur braque lui-même
        courseBenchRules(true);
        if (!g.init(r, "mustang", "plage")) { WFS_ERR("banc evol-crabe : chargement impossible"); ecarts++; continue; }
        g.setAutopilot(false); g.modeManette = true; g.manette = DriveInput{}; g.camMode = 0;
        g.allerA(Ecran::Course);
        for (int i = 0; i < 60 * 4; i++) { g.update(1.0 / 60); temps += 1.0 / 60; if (i % 20 == 0) g.render(temps); }   // décompte
        const Player& p = g.player();
        const double edge = mapById("plage").edge;
        bool lance = false; double tContact = -1, tJeu = 0, deriveApres = 0, tLance = -1, cap05 = 0; int pris = 0;
        for (int n = 0; n < 60 * 30 && pris < 8; n++, tJeu += 1.0 / 60) {
            DriveInput in;
            if (!lance) { in.gas = true; if (p.kmh() >= 55) { lance = true; tLance = tJeu; } }
            else { in.steer = apres ? courbePouce(0.6f) : 0.6f; in.gas = tContact < 0;   // pouce à 60 % du pavé (après : courbe de réponse)
                    in.brake = tContact >= 0; }
            g.manette = in; g.update(1.0 / 60); temps += 1.0 / 60;
            if (lance && tContact < 0 && std::abs(p.playerX) >= edge - 1e-6) tContact = tJeu;
            const double derive = std::abs(std::atan2(p.monde.v(), std::max(std::abs(p.monde.u()), 0.5))) * 180 / 3.14159265358979;
            if (tContact >= 0 && tJeu > tContact + 0.5 && p.monde.u() > 2) deriveApres = std::max(deriveApres, derive);
            if (tLance >= 0 && cap05 == 0 && tJeu >= tLance + 0.5) cap05 = std::abs(p.heading + p.spinYaw) * 180 / 3.14159265358979;
            // ancienne conduite (celle du jeu) : suite d'images du coup de volant lui-même, toutes les 0,15 s
            const bool prendre = tLance >= 0 && tJeu >= tLance + 0.05 + pris * 0.15;
            if (n % 10 == 0 || prendre) g.render(temps);
            if (!prendre) continue;
            g.render(temps + 0.005);
            char nom[64]; std::snprintf(nom, sizeof nom, "evol-crabe-%s-%02d.png", q, pris);
            r.capturePng(out + "/" + nom);
            WFS_LOG("capture %s : %+.2f s après le coup de volant, %3.0f km/h, dérive %4.1f°, cap / route %+5.1f°, écart %+5.2f m%s", nom, tJeu - tLance,
                    p.kmh(), derive, (p.heading + p.spinYaw) * 180 / 3.14159265358979, p.playerX * RW, p.braking ? ", FREIN" : p.reversing ? ", R" : "");
            pris++;
        }
        WFS_LOG("banc evol-crabe %s : cap gagné 0,5 s après le coup de volant %.1f° ; contact à %.2f s, dérive 0,5 s après le contact %.1f°", q, cap05, tContact, deriveApres);
        if (pris < 8) { WFS_ERR("banc evol-crabe %s : %d capture(s) sur 8", q, pris); ecarts++; }
        if (apres && deriveApres > 10) { WFS_ERR("banc evol-crabe : dérive %.1f° > 10° contre la glissière", deriveApres); ecarts++; }
        g.manette = DriveInput{}; g.modeManette = false; g.shutdown(); courseBenchRules(reglesAvant);
    }
    g_avantEvol318 = false; g_avantEvolAdherence = false;
    reglagesConduite().aideDirection = aideAvant;
    WFS_LOG("banc evol-crabe : %d écart(s)%s", ecarts, ecarts ? " ÉCHEC" : " OK");
    return ecarts;
}

} // namespace wfs
