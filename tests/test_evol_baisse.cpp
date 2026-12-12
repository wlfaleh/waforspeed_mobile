// Évol (ANO-310) : baisse du moteur sous un choc (src/audio/baisse_choc.h). Vérifie, à 48 kHz :
//  - profondeur : petit choc à 30 km/h −6 dB (±0,3), à 10 km/h entre −3 et −6 dB, accident −9 dB (±0,3) ;
//  - aucun clic : le gain ne bouge jamais de plus de 1 dB d'un échantillon au suivant ;
//  - retour : moins de 0,5 dB de baisse 0,8 s après le choc ; sans choc, gain exactement 1 ;
//  - deux chocs rapprochés : la baisse la plus profonde l'emporte.
// usage : test_evol_baisse
#include <cmath>
#include <cstdio>
#include "../src/audio/baisse_choc.h"
using namespace wfs::baisse;

static float db(float g) { return 20.f * std::log10(std::max(g, 1e-6f)); }

int main() {
    int ecarts = 0;
    auto verifier = [&](bool ok, const char* quoi, float val) { std::printf("%-58s %7.2f %s\n", quoi, val, ok ? "OK" : "ÉCART"); ecarts += !ok; };
    const float dt = 1.f / 48000.f;
    auto essai = [&](float v, bool accident, float& minDb, float& sautMax, float& apres08) {
        Enveloppe e; e.declencher(dbVersGain(profondeurDb(v, accident)));
        minDb = 0; sautMax = 0; apres08 = 0; float avant = 0;
        for (int i = 0; i < 48000; i++) {
            const float g = db(e.pas(dt));
            minDb = std::min(minDb, g); sautMax = std::max(sautMax, std::abs(g - avant)); avant = g;
            if (i == (int)(0.8f * 48000)) apres08 = g;
        }
    };
    float m, s, a;
    essai(30 / 3.6f, false, m, s, a);
    verifier(std::abs(m + 6) <= 0.3f, "petit choc à 30 km/h : baisse (dB)", m);
    verifier(s <= 1.f, "petit choc : saut maxi d'un échantillon (dB)", s);
    verifier(a >= -0.5f, "petit choc : baisse restante à 0,8 s (dB)", a);
    essai(10 / 3.6f, false, m, s, a);
    verifier(m <= -3.f + 0.05f && m >= -6.f, "petit choc à 10 km/h : baisse (dB)", m);
    essai(60 / 3.6f, true, m, s, a);
    verifier(std::abs(m + 9) <= 0.3f, "accident : baisse (dB)", m);
    verifier(s <= 1.f, "accident : saut maxi d'un échantillon (dB)", s);
    verifier(a >= -0.5f, "accident : baisse restante à 0,8 s (dB)", a);
    {   // sans choc
        Enveloppe e; float g = 1; for (int i = 0; i < 4800; i++) g = std::min(g, e.pas(dt));
        verifier(g == 1.f, "sans choc : gain le plus bas", g);
    }
    {   // accident puis petit choc 50 ms après : la plus profonde reste
        Enveloppe e; e.declencher(dbVersGain(ACCIDENT_DB)); for (int i = 0; i < 2400; i++) e.pas(dt);
        e.declencher(dbVersGain(PETIT_DB_MIN)); float g = 1; for (int i = 0; i < 2400; i++) g = std::min(g, e.pas(dt));
        verifier(db(g) <= -8.7f, "accident puis petit choc : baisse gardée (dB)", db(g));
    }
    std::printf("test_evol_baisse : %d écart(s)\n", ecarts);
    return ecarts ? 1 : 0;
}
