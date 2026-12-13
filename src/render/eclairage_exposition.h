// WaForSpeed — WFS-213 (épic E13) : état de l'exposition automatique de WFS-151 rendu sûr d'une scène à l'autre.
// En-tête seul : utilisé par eclairage_physique.cpp et vérifié par tests/fidelite_lumiere.cpp (RG-03), sans Vulkan.
//   RG-01 : à chaque nouvelle scène (init, changement de carte ou de voiture), l'EV100 repart de la valeur du moment
//           (EV_REF_JOUR / EV_REF_NUIT) et se recale sur la première mesure valide ;
//   RG-02 : aucune valeur non finie ni absurde n'entre dans l'adaptation : mesure de luminance ou sonde invalide → la
//           dernière valeur juste est gardée ; une capture dont une face n'a pas d'exposition connue est abandonnée.
// WFS-230 : exposition de nuit selon l'éclairement reçu (evIncidentNuit).
#pragma once
#include <algorithm>
#include <cmath>
#include "eclairage_unites.h"

namespace wfs::lumiere {

// luminance moyenne plausible d'une scène ou d'une sonde (cd/m²) : de la nuit sans lune (≈ 10⁻⁴) au ciel le plus clair
// (≈ 10⁴), avec une marge ; le disque du soleil n'est pas dans les captures (WFS-151)
constexpr double L_MIN_PLAUSIBLE = 1e-7, L_MAX_PLAUSIBLE = 1e5;
inline bool luminanceValide(double L) { return std::isfinite(L) && L >= L_MIN_PLAUSIBLE && L <= L_MAX_PLAUSIBLE; }
inline bool kFacesValides(const double k[6]) {
    for (int f = 0; f < 6; f++) if (!std::isfinite(k[f]) || !(k[f] > 0)) return false;
    return true;
}

// ---- WFS-230 (RG-01) : exposition de nuit selon l'éclairement reçu (lampes + lune + ciel), pas de rayon fixe.
// Posemètre en lumière incidente à capteur plan : EV100 = log2(E × S / C), S = 100, C = 250 (ISO 2720:1974) : 20 lx (rue
// éclairée) → EV 3,0 ; 1 lx → −1,3 ; borne basse atteinte sous 0,22 lx (rase campagne au clair de lune) ; Thompson, Shirley et
// Ferwerda 2002, « A Spatial Post-Processing Algorithm for Images of Night Scenes », J. Graphics Tools 7(1) ; DA-realisme.md § 3.
// WFS-249 (ANO-128, décision du PO du 2026-11-07) : borne abaissée de −2 à −3,5. Mesuré : à −2, le paysage sous la lune
// (0,094 lx au sol, lune pleine à 16,8°) sortait 3,1 IL plus sombre que le même paysage à midi (107 250 lx, EV 15), soit 4 à
// 10 /255 hors phares : noir sur le téléphone (refus de l'utilisateur, WFS-225). À −3,5 : 1,6 IL sous le jour, lisible, et
// toujours une nuit (les lumières artificielles restent à l'aspect EV 3 : adaptation locale, eclairage_physique.cpp).
constexpr double EV_LUNE_MIN = -3.5, C_INCIDENTE = 250.0;
// WFS-276 : basses lumières de la nuit relevées dans la passe finale (shaders/post.frag, basseLumiereNuit, MÊMES valeurs : vérifié par
// test_fidelite_lumiere) : sous le seuil (luminance exposée), Y → seuil × (Y / seuil)^puissance ; au-dessus, rien ne change
constexpr double SEUIL_NUIT = 0.08, PUISSANCE_NUIT = 0.45;
inline double basseLumiereNuit(double Y) { return Y >= SEUIL_NUIT || Y <= 0 ? Y : SEUIL_NUIT * std::pow(Y / SEUIL_NUIT, PUISSANCE_NUIT); }
// adaptation locale (RG-03) : sous EV 3, les lumières artificielles gardent l'exposition d'une rue éclairée (eclairage_physique.cpp)
constexpr double EV_LUMIERES_MIN = 3.0;
// Évol (ANO-308) : part de l'adaptation due aux feux de croisement du joueur la nuit, en éclairement incident équivalent (lx) : la
// chaussée devant la voiture (5 à 20 lx sous les feux de croisement à 20-40 m, ECE R112) remplit le bas du champ de vision ; luminance
// d'adaptation de la conduite de nuit hors agglomération ≈ 0,1 à 0,5 cd/m² (CIE 191:2010, domaine mésopique). 1 lx → EV −0,9 avec
// la pleine lune seule (au lieu de −2,9 ; essai à 1,5 lx : Corniche trop sombre) ; rue éclairée (≥ 20 lx) : presque rien ne change
constexpr double E_PHARES_ADAPTATION = 1.0;
// lampadaire routier : éclairement horizontal sous la lampe 15 lx (classe P1 de l'EN 13201-2:2015, valeur moyenne [à vérifier])
constexpr double E_LAMPE_SOL = 15.0;
// éclairement horizontal à d mètres du pied d'une lampe ponctuelle de hauteur h (cosinus d'incidence : décroissance en 1/d³)
inline double eclairementLampe(double E0, double d, double h) {
    h = std::max(h, 1.0);
    const double q = 1.0 + (d / h) * (d / h);
    return E0 / (q * std::sqrt(q));
}
// part « rue éclairée » de 0 à 1 selon l'éclairement reçu : 1 à partir de 3 lx (classe la plus faible des routes éclairées, P6 de
// l'EN 13201-2:2015, ≈ 2 à 3 lx [à vérifier]), 0 sous 0,63 lx (EV −2 au posemètre incident), fondu en log entre les deux
constexpr double E_RUE_ECLAIREE = 3.0, E_RASE_CAMPAGNE = 0.625;
inline double partRue(double eclairement) {
    if (!std::isfinite(eclairement)) return 1;
    const double u = std::clamp(std::log2(std::max(eclairement, 1e-9) / E_RASE_CAMPAGNE) / std::log2(E_RUE_ECLAIREE / E_RASE_CAMPAGNE), 0.0, 1.0);
    return u * u * (3 - 2 * u);
}
// WFS-356 (RG-01, ANO-202) : part « rue éclairée » selon la carte : la Ville est éclairée partout (vitrines, enseignes, fenêtres) alors
// que le posemètre ne compte que les lampadaires (1,57 lx au départ de la Ville → EV 2,27, 1,8 IL au-dessus de la mesure du lieu) :
// dans la Ville, toujours 1 (EV 3 à 5) ; ailleurs (Campagne, Corniche, Grand Prix), selon l'éclairement reçu (WFS-230)
inline double partRueNuit(double eclairement, bool villeEclairee) { return villeEclairee ? 1.0 : partRue(eclairement); }
// WFS-356 (RG-02) : adaptation locale aux pièces éclairées vues de la rue (shaders/eclairage.glsl, pieceAdaptee, MÊMES valeurs :
// vérifié par test_fidelite_lumiere) : luminance exposée Y, rien sous le genou, épaule rationnelle (Reinhard) vers le plafond au-dessus
constexpr double PIECE_GENOU = 0.2, PIECE_PLAFOND_EXPO = 0.6;
inline double pieceAdaptee(double Y) {
    if (!(Y > PIECE_GENOU)) return Y;
    const double m = PIECE_PLAFOND_EXPO - PIECE_GENOU;
    const double x = Y - PIECE_GENOU;
    return PIECE_GENOU + m * x / (x + m);
}
// ---- WFS-214 (RG-05, arbitrage du PO du 2026-11-07 23:59:36 UTC) : vision de nuit (WFS-230 RG-04, shaders/post.frag, visionNuit, MÊMES
// valeurs : vérifié par test_post_wfs214) seulement LOIN des lumières. Avant, le poids scotopique ne dépendait que de la luminance du pixel :
// une peinture foncée SOUS un lampadaire (Golf bleue : 0,5 cd/m² sous 15 lx) était traitée comme un paysage sous la lune et virait au gris
// bleuté. L'œil s'adapte au champ qu'il regarde (CIE 191:2010 : système mésopique selon la luminance d'ADAPTATION, pas celle du point
// regardé) : la luminance d'adaptation est celle que l'exposition automatique a mesurée autour du joueur (EV100 → cd/m², posemètre K 12,5).
// Rue ou lampadaire (EV ≥ 3 : ≥ 1 cd/m²) : vision de jour presque entière ; rase campagne (EV −3,5 : 0,011 cd/m²) : vision de nuit
// comme avant. Le pixel plus clair que l'adaptation (phare, flaque de lumière) garde aussi sa couleur, comme avant.
constexpr double SCOTO_LOG_BAS = -2.3, SCOTO_LOG_PLAGE = 3.0, SCOTO_MAX = 0.9;   // log10 L de 0,005 à 5 cd/m², plafond 0,9 (WFS-230)
inline double luminanceAdaptationNuit(double ev) { return luminanceEv100(ev); }
inline double poidsScotopique(double Lpixel, double Ladapt) {
    const double L = std::max(Lpixel, Ladapt);
    if (!(L > 0)) return SCOTO_MAX;
    const double t = std::clamp((std::log10(L) - SCOTO_LOG_BAS) / SCOTO_LOG_PLAGE, 0.0, 1.0);
    return SCOTO_MAX * (1.0 - t * t * (3.0 - 2.0 * t));
}
// couleur linéaire pré-exposée c (L × k) → couleur vue avec la vision de nuit (même calcul que post.frag)
inline void visionNuit(const double c[3], double k, double Ladapt, double o[3]) {
    for (int i = 0; i < 3; i++) o[i] = c[i];
    if (!(k > 0)) return;
    const double r = std::max(c[0], 0.0), g = std::max(c[1], 0.0), b = std::max(c[2], 0.0);
    const double X = 0.4124 * r + 0.3576 * g + 0.1805 * b, Y = 0.2126 * r + 0.7152 * g + 0.0722 * b, Z = 0.0193 * r + 0.1192 * g + 0.9505 * b;
    if (Y <= 1e-8 || X <= 1e-8) return;
    const double V = std::max(Y * (1.33 * (1.0 + (Y + Z) / X) - 1.68), 0.0) / 2.573;
    const double s = poidsScotopique(Y / k, Ladapt);
    const double bat[3] = {0.706, 0.990, 1.966};
    for (int i = 0; i < 3; i++) { const double teinte = 1.0 + (bat[i] - 1.0) * 0.4; o[i] = c[i] + (V * teinte - c[i]) * s; }
}
// exposition de nuit visée : posemètre incident, de −3,5 (clair de lune, WFS-249) à 5 (rue très éclairée, borne haute de la nuit)
inline double evIncidentNuit(double eclairement) {
    if (!std::isfinite(eclairement)) return EV_REF_NUIT;
    return std::clamp(std::log2(std::max(eclairement, 1e-9) * 100.0 / C_INCIDENTE), EV_LUNE_MIN, EV_NUIT_MAX);
}

struct Exposition {
    double ev = EV_REF_JOUR; bool init = false, recaler = true;
    // RG-01 : nouvelle scène : valeur du moment, recalée sur la première mesure valide
    void nouvelleScene(bool nuit) { ev = nuit ? EV_REF_NUIT : EV_REF_JOUR; init = false; recaler = true; }
    // cible bornée ; mesure invalide (RG-02) : la valeur actuelle (dernière juste)
    double cible(double Lmes, double evMin, double evMax) const {
        const double c = luminanceValide(Lmes) ? ev100Luminance(Lmes) : ev;
        return std::clamp(c, evMin, evMax);
    }
    // une image : recalage direct (première mesure valide d'une scène, exposition forcée), sinon adaptation de l'œil
    void image(double Lmes, double evMin, double evMax, double dt, bool force = false, double evForce = 0) {
        const double c = force ? evForce : cible(Lmes, evMin, evMax);
        if (force || !init || (recaler && luminanceValide(Lmes))) { ev = c; init = true; }
        else ev = adapter(ev, c, dt);
        if (!std::isfinite(ev)) ev = std::clamp(EV_REF_JOUR, evMin, evMax);   // jamais de valeur non finie
    }
};

} // namespace wfs::lumiere
