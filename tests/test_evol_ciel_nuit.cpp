// WaForSpeed — Évol : voile lumineux du ciel de nuit au-dessus des villes (src/render/ciel_nuit.h).
//  - conversion des magnitudes (Falchi 2016 : ciel naturel 22,0 mag/arcsec² ≈ 0,17 mcd/m²) ;
//  - ordre des cartes : Ville (couverte, pluie) > Ville claire > circuit > Corniche ; Campagne et cartes inconnues : aucun voile ;
//  - profil : 1 au zénith, le rapport à l'horizon, croissant vers l'horizon, sans saut ;
//  - le shader (eclairage_ciel.glsl) porte le même profil (u^5) et lit cielP.x négatif la nuit seulement.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "../src/render/ciel_nuit.h"

namespace {
int echecs = 0;
void verifier(bool ok, const char* quoi) { if (!ok) { std::printf("ÉCHEC : %s\n", quoi); echecs++; } else std::printf("ok : %s\n", quoi); }
}

int main() {
    using namespace wfs::ciel_nuit;
    verifier(std::fabs(luminanceMag(22.0) - 1.71e-4) < 0.05e-4, "22 mag/arcsec² ≈ 0,17 mcd/m²");
    const Voile vc = voile("ville", true), vv = voile("ville", false), c = voile("circuit", false), p = voile("plage", false);
    verifier(vc.zenith > vv.zenith && vv.zenith > c.zenith && c.zenith > p.zenith, "Ville couverte > Ville claire > circuit > Corniche");
    verifier(vv.zenith > 0.005 && vv.zenith < 0.05, "Ville claire : 5 à 50 mcd/m² au zénith");
    verifier(voile("campagne", false).zenith == 0 && voile(nullptr, false).zenith == 0 && voile("neige", true).zenith == 0, "Campagne, carte inconnue : aucun voile");
    verifier(std::fabs(profil(8, 1.0) - 1) < 1e-12 && std::fabs(profil(8, 0.0) - 8) < 1e-12 && std::fabs(profil(8, -0.3) - 8) < 1e-12, "profil : 1 au zénith, rapport à l'horizon");
    bool croit = true, doux = true; double prec = profil(8, 1.0);
    for (int i = 999; i >= 0; i--) { const double v = profil(8, i / 1000.0); if (v < prec - 1e-12) croit = false; if (v - prec > 0.05) doux = false; prec = v; }
    verifier(croit && doux, "profil croissant vers l'horizon, sans saut");
    verifier(std::fabs(profil(1, 0.0) - 1) < 1e-12, "rapport 1 : ciel uniforme (comme avant)");
    std::ifstream f(std::string(WFS_SOURCE_DIR) + "/shaders/eclairage_ciel.glsl");
    std::stringstream ss; ss << f.rdbuf(); const std::string g = ss.str();
    verifier(g.find("max(F.cielP.x, 0.0) * cieF") != std::string::npos && g.find("max(-F.cielP.x, 0.0) * u2 * u2 * u") != std::string::npos, "shader : même profil u^5, cielP.x < 0 la nuit seulement");
    std::printf(echecs ? "test_evol_ciel_nuit : %d échec(s)\n" : "test_evol_ciel_nuit : tout est bon\n", echecs);
    return echecs ? 1 : 0;
}
