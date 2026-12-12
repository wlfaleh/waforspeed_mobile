// WaForSpeed — Évol (ANO-318) : banc « evol-crabe » (WFS_BANC=evol-crabe). Rejoue dans la vraie partie (Corniche, GT5, vue
// poursuite) la vidéo de l'utilisateur : départ arrêté, gaz jusqu'à 55 km/h, volant tenu à 60 % vers la droite (côté plage, comme la vidéo) jusqu'à la
// glissière, puis frein tenu. Deux passes : « avant » (g_avantEvol318 : comportement de main) puis « apres ». 8 captures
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

namespace wfs {

int benchEvolCrabe(Game& g, Renderer& r, const std::string& out) {
    ui::chargerPolice(r);
    const bool aideAvant = reglagesConduite().aideDirection, reglesAvant = courseBenchRulesOn();
    int ecarts = 0;
    double temps = 9000;
    for (int apres = 0; apres < 2; apres++) {
        g_avantEvol318 = !apres;
        const char* q = apres ? "apres" : "avant";
        reglagesConduite().aideDirection = false;   // comme sur la vidéo : le joueur braque lui-même
        courseBenchRules(true);
        if (!g.init(r, "mustang", "plage")) { WFS_ERR("banc evol-crabe : chargement impossible"); ecarts++; continue; }
        g.setAutopilot(false); g.modeManette = true; g.manette = DriveInput{}; g.camMode = 0;
        g.allerA(Ecran::Course);
        for (int i = 0; i < 60 * 4; i++) { g.update(1.0 / 60); temps += 1.0 / 60; if (i % 20 == 0) g.render(temps); }   // décompte
        const Player& p = g.player();
        const double edge = mapById("plage").edge;
        bool lance = false; double tContact = -1, tJeu = 0, deriveApres = 0; int pris = 0;
        for (int n = 0; n < 60 * 30 && pris < 8; n++, tJeu += 1.0 / 60) {
            DriveInput in;
            if (!lance) { in.gas = true; if (p.kmh() >= 55) lance = true; }
            else { in.steer = 0.6f; in.gas = tContact < 0; in.brake = tContact >= 0; }
            g.manette = in; g.update(1.0 / 60); temps += 1.0 / 60;
            if (lance && tContact < 0 && std::abs(p.playerX) >= edge - 1e-6) tContact = tJeu;
            const double derive = std::abs(std::atan2(p.monde.v(), std::max(std::abs(p.monde.u()), 0.5))) * 180 / 3.14159265358979;
            if (tContact >= 0 && tJeu > tContact + 0.5 && p.monde.u() > 2) deriveApres = std::max(deriveApres, derive);
            const bool prendre = tContact >= 0 && tJeu >= tContact + 0.1 + pris * 0.15;
            if (n % 10 == 0 || prendre) g.render(temps);
            if (!prendre) continue;
            g.render(temps + 0.005);
            char nom[64]; std::snprintf(nom, sizeof nom, "evol-crabe-%s-%02d.png", q, pris);
            r.capturePng(out + "/" + nom);
            WFS_LOG("capture %s : %+.2f s après le contact, %3.0f km/h, dérive %4.1f°, cap / route %+5.1f°, écart %+5.2f m%s", nom, tJeu - tContact,
                    p.kmh(), derive, p.heading * 180 / 3.14159265358979, p.playerX * RW, p.braking ? ", FREIN" : p.reversing ? ", R" : "");
            pris++;
        }
        WFS_LOG("banc evol-crabe %s : contact à %.2f s, dérive maxi 0,5 s après le contact %.1f°", q, tContact, deriveApres);
        if (pris < 8) { WFS_ERR("banc evol-crabe %s : %d capture(s) sur 8 (pas de contact ?)", q, pris); ecarts++; }
        if (apres && deriveApres > 10) { WFS_ERR("banc evol-crabe : dérive %.1f° > 10° contre la glissière", deriveApres); ecarts++; }
        g.manette = DriveInput{}; g.modeManette = false; g.shutdown(); courseBenchRules(reglesAvant);
    }
    g_avantEvol318 = false;
    reglagesConduite().aideDirection = aideAvant;
    WFS_LOG("banc evol-crabe : %d écart(s)%s", ecarts, ecarts ? " ÉCHEC" : " OK");
    return ecarts;
}

} // namespace wfs
