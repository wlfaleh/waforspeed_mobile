// WaForSpeed — WFS-615 (RG-06) : agrandissement net de la scène dans la passe finale (sceneNette, shaders/post.frag).
// Refait sur le processeur, avec des lectures bilinéaires comme le GPU (centre du texel i à i + 0,5, bords recopiés) :
//  - les poids de Catmull-Rom font 1 pour toute position (aucune teinte ni clarté changée sur une surface unie) ;
//  - les 9 lectures bilinéaires regroupées donnent le même résultat que les 16 lectures du filtre complet ;
//  - le filtre est interpolant : au centre d'un texel, il rend la valeur du texel ;
//  - borné : jamais en dessous du plus petit ni au-dessus du plus grand des 4 texels voisins (aucun anneau autour d'un lampadaire) ;
//  - plus net que le bilinéaire sur une arête (pente plus forte au bord) ;
//  - post.frag contient bien la fonction et la condition « scène plus petite que l'écran » (scène à 100 % : lecture directe).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {
int echecs = 0;
void verifier(bool ok, const char* quoi) {
    if (!ok) { std::printf("ÉCHEC : %s\n", quoi); echecs++; }
}
struct Img {
    int w, h;
    std::vector<float> v;
    float at(int x, int y) const { return v[(size_t)std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1)]; }
};
float bilin(const Img& im, float u, float v) {   // coordonnées en texels
    float x = u - 0.5f, y = v - 0.5f;
    int x0 = (int)std::floor(x), y0 = (int)std::floor(y);
    float fx = x - x0, fy = y - y0;
    return (im.at(x0, y0) * (1 - fx) + im.at(x0 + 1, y0) * fx) * (1 - fy) + (im.at(x0, y0 + 1) * (1 - fx) + im.at(x0 + 1, y0 + 1) * fx) * fy;
}
void poids(float f, float w[4]) {
    w[0] = f * (-0.5f + f * (1.0f - 0.5f * f));
    w[1] = 1.0f + f * f * (-2.5f + 1.5f * f);
    w[2] = f * (0.5f + f * (2.0f - 1.5f * f));
    w[3] = f * f * (-0.5f + 0.5f * f);
}
// filtre complet : 16 texels
float complet(const Img& im, float u, float v) {
    float cx = std::floor(u - 0.5f) + 0.5f, cy = std::floor(v - 0.5f) + 0.5f, wx[4], wy[4];
    poids(u - cx, wx); poids(v - cy, wy);
    float s = 0;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) s += im.at((int)(cx - 0.5f) - 1 + i, (int)(cy - 0.5f) - 1 + j) * wx[i] * wy[j];
    return s;
}
// même calcul que sceneNette : 9 lectures bilinéaires, puis bornes des 4 texels voisins
float nette(const Img& im, float u, float v, bool borne = true) {
    float cx = std::floor(u - 0.5f) + 0.5f, cy = std::floor(v - 0.5f) + 0.5f, wx[4], wy[4];
    poids(u - cx, wx); poids(v - cy, wy);
    const float w12x = wx[1] + wx[2], w12y = wy[1] + wy[2];
    const float x0 = cx - 1, x3 = cx + 2, x12 = cx + wx[2] / w12x, y0 = cy - 1, y3 = cy + 2, y12 = cy + wy[2] / w12y;
    const float c = (bilin(im, x0, y0) * wx[0] + bilin(im, x12, y0) * w12x + bilin(im, x3, y0) * wx[3]) * wy[0]
                  + (bilin(im, x0, y12) * wx[0] + bilin(im, x12, y12) * w12x + bilin(im, x3, y12) * wx[3]) * w12y
                  + (bilin(im, x0, y3) * wx[0] + bilin(im, x12, y3) * w12x + bilin(im, x3, y3) * wx[3]) * wy[3];
    if (!borne) return c;
    const int i0 = std::clamp((int)(cx - 0.5f), 0, im.w - 1), j0 = std::clamp((int)(cy - 0.5f), 0, im.h - 1);
    const int i1 = std::min(i0 + 1, im.w - 1), j1 = std::min(j0 + 1, im.h - 1);
    const float a = im.at(i0, j0), b = im.at(i1, j0), d = im.at(i0, j1), e = im.at(i1, j1);
    return std::clamp(c, std::min({a, b, d, e}), std::max({a, b, d, e}));
}
unsigned graine = 615u;
float hasard() { graine = graine * 1664525u + 1013904223u; return (graine >> 8) / 16777216.f; }
std::string lireFichier(const std::string& c) { std::ifstream f(c); std::stringstream s; s << f.rdbuf(); return s.str(); }
}  // namespace

int main() {
    for (int k = 0; k <= 100; k++) {
        float w[4]; poids(k / 100.f, w);
        verifier(std::fabs(w[0] + w[1] + w[2] + w[3] - 1.f) < 1e-5f, "poids de Catmull-Rom : somme 1");
    }
    Img im{48, 32, {}};
    im.v.resize((size_t)im.w * im.h);
    for (float& x : im.v) x = hasard() < 0.03f ? 20.f + 40.f * hasard() : hasard();   // fond et quelques points très lumineux (HDR)
    double ecart916 = 0;
    int horsBornes = 0;
    for (int n = 0; n < 20000; n++) {
        const float u = 2.f + hasard() * (im.w - 4), v = 2.f + hasard() * (im.h - 4);
        ecart916 = std::max(ecart916, (double)std::fabs(nette(im, u, v, false) - complet(im, u, v)) / 60.0);
        const float c = nette(im, u, v);
        const float cx = std::floor(u - 0.5f), cy = std::floor(v - 0.5f);
        const float a = im.at((int)cx, (int)cy), b = im.at((int)cx + 1, (int)cy), d = im.at((int)cx, (int)cy + 1), e = im.at((int)cx + 1, (int)cy + 1);
        if (c < std::min({a, b, d, e}) - 1e-5f || c > std::max({a, b, d, e}) + 1e-5f) horsBornes++;
    }
    std::printf("9 lectures contre 16 : écart relatif max %.2e ; hors des bornes : %d\n", ecart916, horsBornes);
    verifier(ecart916 < 1e-4, "9 lectures bilinéaires = filtre complet de 16 texels");
    verifier(horsBornes == 0, "borné par les 4 texels voisins : aucun anneau");
    for (int j = 3; j < im.h - 3; j++) for (int i = 3; i < im.w - 3; i++)
        if (std::fabs(nette(im, i + 0.5f, j + 0.5f) - im.at(i, j)) > 1e-4f) { verifier(false, "interpolant : valeur du texel en son centre"); j = im.h; break; }
    {   // arête : 0 à gauche, 1 à droite ; pente au milieu plus forte qu'en bilinéaire
        Img a{16, 4, {}};
        for (int j = 0; j < 4; j++) for (int i = 0; i < 16; i++) a.v.push_back(i < 8 ? 0.f : 1.f);
        const float pb = bilin(a, 8.25f, 2) - bilin(a, 7.75f, 2), pn = nette(a, 8.25f, 2) - nette(a, 7.75f, 2);
        std::printf("arête : pente bilinéaire %.3f, nette %.3f\n", pb, pn);
        verifier(pn > pb * 1.1f, "plus net que le bilinéaire sur une arête");
    }
    const std::string post = lireFichier(std::string(WFS_SOURCE_DIR) + "/shaders/post.frag");
    verifier(post.find("vec3 sceneNette(vec2 uv)") != std::string::npos, "post.frag : sceneNette");
    verifier(post.find("(agrandie && !rapide) ? sceneNette(uvS) : texture(hdr, uvS).rgb") != std::string::npos, "post.frag : lecture directe à 100 % (évol : bilinéaire en Basse rapide)");
    if (echecs) { std::printf("test_agrandissement_net : %d échec(s)\n", echecs); return 1; }
    std::printf("test_agrandissement_net : OK\n");
    return 0;
}
