// WaForSpeed — Évol (ANO-310, skill audio-design « ducking ») : le moteur baisse un court instant sous le bruit d'un choc.
// Constat de la recette VABF du 2026-11-17 (lotB n° 23) : le son ajouté par un choc culmine vers −20 dBFS, sous le pic du
// moteur : on entend à peine qu'on a touché quelque chose. Plutôt que de pousser le choc (qui saturerait la sortie), on fait
// comme un mixage de jeu : le bus du moteur s'efface sous l'impact (attaque très courte, tenue, relâche de 0,45 s, dans la
// fourchette 300-500 ms qui évite l'effet de « pompe »), puis revient seul à son niveau. Le coup sourd, le son de l'obstacle,
// la musique et l'ambiance ne sont pas touchés.
//  - petit choc : −3 à −6 dB selon la vitesse d'impact (−6 dB dès 30 km/h) ; accident : −9 dB ;
//  - deux chocs rapprochés : la baisse la plus profonde l'emporte, la tenue repart ;
//  - calcul par échantillon, sans allocation ni verrou (thread audio) ; le jeu ne fait que poser une demande atomique.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace wfs::baisse {

constexpr float PETIT_DB_MAX = -6.f, PETIT_DB_MIN = -3.f, ACCIDENT_DB = -9.f;
constexpr float V_PLEINE = 30.f / 3.6f;   // m/s : vitesse d'impact où le petit choc atteint −6 dB
constexpr float ATTAQUE = 0.008f, TENUE = 0.12f, RELACHE = 0.45f;   // s

inline float dbVersGain(float db) { return std::pow(10.f, db / 20.f); }
// profondeur (dB, ≤ 0) d'une baisse pour un choc à v m/s
inline float profondeurDb(float v, bool accident) {
    if (accident) return ACCIDENT_DB;
    const float t = std::clamp(v / V_PLEINE, 0.f, 1.f);
    return PETIT_DB_MIN + (PETIT_DB_MAX - PETIT_DB_MIN) * t;
}

// enveloppe de la baisse, propre au thread audio
struct Enveloppe {
    float gain = 1.f;      // gain appliqué au moteur (linéaire)
    float cible = 1.f;     // gain visé pendant la tenue
    float tenue = 0.f;     // s restantes de tenue
    void declencher(float gainCible) {
        cible = std::min(gainCible, tenue > 0 ? cible : 1.f);   // la plus profonde l'emporte
        tenue = TENUE;
    }
    // un échantillon (dt = 1 / fréquence) : descend vers la cible (attaque), la tient, puis remonte vers 1 (relâche)
    float pas(float dt) {
        if (tenue > 0) {
            tenue -= dt;
            gain += (cible - gain) * std::min(1.f, dt / ATTAQUE);
        } else {
            cible = 1.f;
            gain += (1.f - gain) * std::min(1.f, dt / (RELACHE / 3.f));   // ≈ 95 % du chemin en RELACHE
        }
        return gain;
    }
};

// demande posée par le thread du jeu (atomique), lue par le thread audio
struct Demande {
    std::atomic<uint32_t> numero{0};
    std::atomic<float> gain{1.f};
    void poser(float v, bool accident) { gain.store(dbVersGain(profondeurDb(v, accident)), std::memory_order_relaxed); numero.fetch_add(1, std::memory_order_release); }
};

} // namespace wfs::baisse
