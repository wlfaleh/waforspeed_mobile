// WaForSpeed — Évol : voile lumineux du ciel de nuit au-dessus des villes (« skyglow »).
//
// Pourquoi : la nuit, le ciel physique (eclairage_physique.cpp) valait partout celui d'une nuit claire sans lune et sans ville
// (E_NUIT_SANS_LUNE / π ≈ 0,000 6 cd/m²) : au-dessus de la Ville, le ciel était un aplat noir, les toits se perdaient dedans.
// Au-dessus d'une ville, la lumière des rues diffusée par l'air rend le ciel 10 à 100 fois plus clair, bien plus près de
// l'horizon qu'au zénith, et encore 5 à 10 fois plus sous un ciel couvert (les nuages renvoient la lumière vers le sol).
//
// Sources (valeurs relues, unités converties par L = 10,8·10⁴ × 10^(−0,4 m), m en mag/arcsec²) :
//   - F. Falchi et al., « The new world atlas of artificial night sky brightness », Science Advances 2 (2016) : ciel naturel
//     ≈ 22,0 mag/arcsec² (0,17 mcd/m²) ; centre d'une ville moyenne d'Europe ≈ 17 à 18 mag/arcsec² (7 à 17 mcd/m²) ;
//   - C. Kyba et al., « Cloud coverage acts as an amplifier for ecological light pollution in urban ecosystems »,
//     PLoS ONE 6 (2011) : à Berlin, ciel couvert jusqu'à ≈ 10 fois plus clair que le ciel clair ;
//   - M. Kocifaj, modèle de luminance du ciel nocturne (2007) et mesures tout-ciel : près de l'horizon, côté ville, 5 à 10 fois
//     la luminance du zénith.
// Fichier pur (aucun Vulkan) : testé par tests/test_ciel_nuit.cpp. Même profil que shaders/eclairage_ciel.glsl (cielPhysique).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace wfs::ciel_nuit {

// luminance (cd/m²) d'un ciel de magnitude surfacique m (mag/arcsec²)
inline double luminanceMag(double m) { return 10.8e4 * std::pow(10.0, -0.4 * m); }

struct Voile {
    double zenith = 0;     // cd/m² au zénith (0 : aucun voile, ciel naturel seul)
    double horizon = 1;    // rapport horizon / zénith (≥ 1)
    double tHorizon = 0, tZenith = 0;   // températures de couleur (K) de la teinte à l'horizon et au zénith ; 0 : teinte de la carte
    bool brumeTeintee = false;          // la brume lointaine prend la teinte de l'horizon (ciel couvert de la Ville : nuages éclairés)
};

// voile d'une carte ; couvert : ciel couvert (pluie)
inline Voile voile(const char* carte, bool couvert) {
    Voile v;
    if (!carte) return v;
    if (!std::strcmp(carte, "ville")) {
        // centre d'une ville moyenne : 17,5 mag/arcsec² (≈ 0,011 cd/m²) ; horizon 8 fois plus clair ; lumière des rues (LED et
        // sodium mêlés) : horizon chaud ≈ 2 900 K, zénith plus froid (diffusion de Rayleigh) ≈ 4 000 K
        v.zenith = luminanceMag(17.5); v.horizon = 8; v.tHorizon = 2900; v.tZenith = 4000;
        if (couvert) { v.zenith *= 10; v.horizon = 2.5; v.tZenith = 3300; v.brumeTeintee = true; }   // Kyba 2011 : nuages éclairés par la ville, ciel presque uniforme
    } else if (!std::strcmp(carte, "plage")) {
        // ville balnéaire de la Corniche : 19 mag/arcsec² (≈ 2,7 mcd/m²), horizon 6 fois plus clair ; teinte de la carte gardée
        // (nuit claire au bord de la mer, ciel bleuté de la lune : essai d'une teinte chaude, toute la côte virait à l'orange)
        v.zenith = luminanceMag(19.0); v.horizon = 6;
    } else if (!std::strcmp(carte, "circuit")) {
        // circuit éclairé pour une course de nuit (projecteurs des tribunes et des stands) : 18 mag/arcsec² (≈ 6,8 mcd/m²)
        v.zenith = luminanceMag(18.0); v.horizon = 6; v.tHorizon = 5000; v.tZenith = 6500;   // projecteurs aux halogénures / LED blancs
    }
    if (couvert && v.zenith <= 0) v.horizon = 1;
    return v;
}

// profil vertical (même formule que cielPhysique) : 1 au zénith, `horizon` à l'horizon ; h = sinus de la hauteur (d.y)
inline double profil(double horizon, double h) {
    const double u = 1.0 - std::clamp(h, 0.0, 1.0);
    return 1.0 + std::max(horizon - 1.0, 0.0) * u * u * u * u * u;
}

} // namespace wfs::ciel_nuit
