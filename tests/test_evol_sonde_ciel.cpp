// WaForSpeed — Évol (ANO-311) : la sonde du ciel n'est plus refaite à chaque image (src/render/sonde_ciel.h).
//  - la lune qui avance d'une image (écarts mesurés au banc : 1e-6 sur la direction, 1e-5 relatif sur le sol) : pas refaite ;
//  - 1 000 images de dérive lente : refaite quelques fois seulement, jamais plus de 0,3° de retard ;
//  - changement de carte, de moment ou d'exposition franc (> 3 %) : refaite ; valeur non finie : refaite.
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../src/render/sonde_ciel.h"

namespace {
int echecs = 0;
void verifier(bool ok, const char* quoi) { std::printf("%s : %s\n", ok ? "ok" : "ÉCHEC", quoi); if (!ok) echecs++; }
}

int main() {
    using wfs::sonde_ciel::aRefaire;
    // signature relevée au banc (Ville de nuit, image 1) puis image 2
    const float s1[16] = {0.0025f, 0.108f, 2.97779159e-4f, 1.59389339e-4f, 6.41064325e-5f, 0.0314130001f, 0.0144069921f, 0.00425352482f,
                          3.38055979e-5f, 3.38055979e-5f, 9.50719914e-5f, 0.16507712f, 0.0757095665f, 0.0223525167f, 0.245599762f, 1.21410894f};
    float s2[16]; std::memcpy(s2, s1, sizeof s1);
    s2[8] = s2[9] = 3.38056161e-5f; s2[10] = 9.50720423e-5f; s2[14] = 0.245598733f; s2[15] = 1.2141093f;
    verifier(!aRefaire(s1, s2), "lune qui avance d'une image : sonde gardée (avant : refaite)");
    verifier(!aRefaire(s1, s1), "signature identique : sonde gardée");
    // dérive : la direction tourne de 1e-6 par image, la référence n'est remise qu'au recalcul
    float ref[16], cur[16]; std::memcpy(ref, s1, sizeof s1); std::memcpy(cur, s1, sizeof s1);
    int refaits = 0; float pireRetard = 0;
    for (int i = 0; i < 1000; i++) {
        cur[14] -= 1e-5f; cur[15] += 4e-6f; cur[8] *= 1.0001f;
        pireRetard = std::max(pireRetard, std::fabs(cur[14] - ref[14]));
        if (aRefaire(ref, cur)) { refaits++; std::memcpy(ref, cur, sizeof cur); }
    }
    char t[160]; std::snprintf(t, sizeof t, "1 000 images de dérive : %d recalculs (au lieu de 1 000), retard max %.4f (≤ 0,005)", refaits, pireRetard);
    verifier(refaits >= 1 && refaits <= 20 && pireRetard <= 0.0051f, t);
    float s3[16]; std::memcpy(s3, s1, sizeof s1); s3[1] *= 1.05f;
    verifier(aRefaire(s1, s3), "luminance du ciel +5 % : refaite");
    std::memcpy(s3, s1, sizeof s1); s3[11] *= 0.9f;
    verifier(aRefaire(s1, s3), "brume −10 % (exposition) : refaite");
    std::memcpy(s3, s1, sizeof s1); s3[14] += 0.01f;
    verifier(aRefaire(s1, s3), "astre tourné de ≈ 0,6° : refaite");
    std::memcpy(s3, s1, sizeof s1); s3[0] = NAN;
    verifier(aRefaire(s1, s3), "valeur non finie : refaite");
    const float noir[16] = {}; float presque[16] = {}; presque[2] = 1e-8f;
    verifier(!aRefaire(noir, presque), "ciel noir : écart sous le plancher ignoré");
    std::printf(echecs ? "test_evol_sonde_ciel : %d échec(s)\n" : "test_evol_sonde_ciel : tout est bon\n", echecs);
    return echecs ? 1 : 0;
}
