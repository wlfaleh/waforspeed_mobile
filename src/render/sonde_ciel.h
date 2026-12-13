// WaForSpeed — Évol (ANO-311, saccades) : quand refaire la sonde du ciel (eclairage_physique.cpp).
//
// La sonde du ciel (cube de 6 × 32 × 32 texels calculé sur le processeur, puis envoyé au GPU avec attente de la file) éclaire
// l'ambiance et les reflets quand aucune capture locale n'est prête. Elle était refaite dès que sa signature changeait d'un bit :
// la lune et le soleil avancent un peu à chaque image (heure du jeu), donc à CHAQUE image. Mesuré au banc PC (Ville et Campagne de
// nuit) : 40 recalculs sur 40 images, chacun 8 à 17 ms de processeur plus l'attente de l'image en cours du GPU.
// Règle : refaire seulement si une luminance ou une couleur change de plus de 3 % (≈ 0,04 IL, invisible dans l'ambiance), ou si la
// direction de l'astre tourne de plus de ≈ 0,3° ; la signature de référence est celle de la dernière sonde faite, donc une dérive
// lente finit toujours par la refaire. Le ciel visible (sky.frag) reste calculé exactement à chaque image.
// Signature (16 flottants, eclairage_physique.cpp) : 0..13 luminances et couleurs (≥ 0), 14 = s.x, 15 = s.y + s.z (direction).
#pragma once
#include <algorithm>
#include <cmath>

namespace wfs::sonde_ciel {

constexpr float ECART_RELATIF = 0.03f;     // 3 % sur une luminance ou une couleur
constexpr float ECART_DIRECTION = 0.005f;  // ≈ 0,3° sur la direction de l'astre (composantes d'un vecteur unité)
constexpr float PLANCHER = 1e-6f;          // valeur sous laquelle un écart absolu suffit (ciel noir)

inline bool aRefaire(const float* ref, const float* sig) {
    for (int i = 0; i < 16; i++) {
        const float a = ref[i], b = sig[i];
        if (!(std::isfinite(a) && std::isfinite(b))) { if (a != b) return true; continue; }
        if (i >= 14) { if (std::fabs(a - b) > ECART_DIRECTION) return true; continue; }
        const float m = std::max({std::fabs(a), std::fabs(b), PLANCHER});
        if (std::fabs(a - b) > ECART_RELATIF * m) return true;
    }
    return false;
}

} // namespace wfs::sonde_ciel
