#version 450
// WaForSpeed — passe finale : exposition, tonemapping ACES, vignette, gamma, tramage.
// WFS-100 : le même shader sert aussi aux passes du bloom (pc.bloom.x ≠ 0), dessinées hors écran avant la passe finale.
layout(set = 0, binding = 0) uniform sampler2D hdr;        // passe finale : scène HDR ; passes du bloom : image source
layout(set = 0, binding = 1) uniform sampler2D bloomTex;   // passe finale : bloom remonté ; remontée : niveau inférieur
layout(set = 0, binding = 2) uniform sampler2D haloTex;    // WFS-612 : passe finale : halo déjà flouté à demi-définition (passes 5 et 6)
// params : x exposition, y sortie sRGB matérielle, z force du bloom, w exposition physique k la nuit (WFS-230 : vision de nuit ;
//          0 de jour : image inchangée ; WFS-276 : négative dans la Ville = sans relèvement des basses lumières)
//          WFS-548 (fond flouté des écrans arrêtés) : passes du bloom : y = 1 → mode 1 SANS seuil (toute l'image) ;
//          passe finale : z < 0 → la scène est remplacée par le bloom flouté (bloomTex × −z), halo et ajout du bloom sautés
// bloom (WFS-100) : x mode (0 passe finale, 1 seuil + réduction, 2 flou horizontal, 3 flou vertical, 4 remontée,
//                   WFS-612 : 5 halo horizontal, 6 halo vertical ; params.w = k de nuit, comme la passe finale),
//                   y poids du niveau (remontée) ; passe finale : luminance d'adaptation de nuit en cd/m² (WFS-214, 0 de jour), z pas du flou en texels de la source / niveau inférieur présent (remontée)
layout(push_constant) uniform P { vec4 rot; vec4 params; vec4 bloom; } pc;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
// WFS-230 (RG-04) : vision de nuit (effet Purkinje), sur la luminance absolue L = pixel / k (cd/m²), avant la courbe de tons.
//  - luminance scotopique V = Y [1,33 (1 + (Y + Z) / X) − 1,68] (Larson, Rushmeier et Piatko 1997, « A Visibility Matching Tone
//    Reproduction Operator for High Dynamic Range Scenes », IEEE TVCG 3(4)), ramenée au blanc D65 (÷ 2,573) : un gris garde
//    sa clarté, les rouges s'assombrissent, les verts et les bleus restent lisibles ;
//  - poids scotopique s : courbe en S sur log10 L entre 0,005 et 5 cd/m² (vision mésopique, CIE 191:2010), plafonné à 0,9
//    (choix de jeu : l'herbe au clair de lune garde un peu de couleur) ;
//  - teinte des bâtonnets : chromaticité (0,25 ; 0,25) (Jensen et coll. 2001, « A Physically-Based Night Sky Model ») à 40 % seulement
//    (choix de jeu, pas de « nuit américaine ») ; aucun grain, aucune teinte globale. Avis expert-realisme-3d du 2026-11-07.
// WFS-214 (RG-05) : seulement LOIN des lumières : le poids suit la luminance d'adaptation de l'œil La (cd/m², mesurée par l'exposition
// automatique autour du joueur, pc.bloom.y) ou celle du pixel si elle est plus forte ; sous un lampadaire (La ≥ 1 cd/m²), une peinture
// foncée garde sa couleur ; en rase campagne (La ≈ 0,01), rien ne change. Copie C++ et test : eclairage_exposition.h, test_post_wfs214.
const float SCOTO_LOG_BAS = -2.3, SCOTO_LOG_PLAGE = 3.0, SCOTO_MAX = 0.9;
vec3 visionNuit(vec3 c, float k, float La) {
    if (k <= 0.0) return c;
    vec3 rgb = max(c, vec3(0.0));
    float X = dot(rgb, vec3(0.4124, 0.3576, 0.1805)), Y = dot(rgb, vec3(0.2126, 0.7152, 0.0722)), Z = dot(rgb, vec3(0.0193, 0.1192, 0.9505));
    if (Y <= 1e-8 || X <= 1e-8) return c;
    float V = max(Y * (1.33 * (1.0 + (Y + Z) / X) - 1.68), 0.0) / 2.573;
    float t = clamp((log(max(Y / k, La)) / log(10.0) - SCOTO_LOG_BAS) / SCOTO_LOG_PLAGE, 0.0, 1.0);
    float s = SCOTO_MAX * (1.0 - t * t * (3.0 - 2.0 * t));
    const vec3 BATONNETS = vec3(0.706, 0.990, 1.966);   // (0,25 ; 0,25) en sRGB linéaire, Y = 1
    vec3 teinte = mix(vec3(1.0), BATONNETS, 0.4);
    return mix(c, V * teinte, s);
}
// WFS-214 (RG-01) : fonctions de transfert sRGB exactes (IEC 61966-2-1:1999), les mêmes que l'encodeur matériel de l'écran
vec3 srgbCode(vec3 l) { l = clamp(l, 0.0, 1.0); return mix(l * 12.92, 1.055 * pow(l, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, l)); }
vec3 srgbLineaire(vec3 s) { return mix(s / 12.92, pow((s + 0.055) / 1.055, vec3(2.4)), step(0.04045, s)); }
// bruit triangulaire de −1 à +1 (densité en triangle), fixe à l'écran : deux hachages indépendants du pixel
float tramageTriangulaire(vec2 p) {
    float a = fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
    float b = fract(sin(dot(p, vec2(39.3468, 11.1353))) * 24634.6345);
    return a + b - 1.0;
}
vec3 eclatNuit(vec3 e) { return e / (1.0 + dot(e, vec3(0.2126, 0.7152, 0.0722)) / 0.35); }   // WFS-382 : voir main()
vec3 aces(vec3 x) { return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }

// WFS-276 (RG-01 à RG-03) : la nuit, adaptation de chaque pixel à sa propre luminance dans les basses lumières. Près d'une lampe,
// l'exposition globale montre la flaque (≈ 15 lx) mais le paysage sous la lune (≈ 0,1 lx, 7 IL plus bas) sortait noir (péage :
// 52 % de pixels noirs). Sous le seuil SEUIL_NUIT (0,08 : ≈ 1,17 IL sous le gris moyen 0,18, après exposition), la luminance est relevée
// en puissance PUISSANCE_NUIT (0,45) : clarté perçue ∝ L^0,33 à 0,5 aux faibles adaptations (S. S. Stevens, « To Honor Fechner and Repeal His Law »,
// Science 133, 1961 ; J. C. Stevens et S. S. Stevens 1963, exposant 0,33 à 0,5 dans l'obscurité). 7 IL d'écart deviennent
// ≈ 3,8 IL (test_fidelite_lumiere) : la flaque reste nettement plus claire (RG-02 : ≥ 2 IL) ; au-dessus du seuil (flaques, rues éclairées, phares),
// rien ne change ; continu au seuil (même valeur), teinte gardée ; aucun halo (rien de spatial) ; de jour (k = 0) : rien.
const float SEUIL_NUIT = 0.08, PUISSANCE_NUIT = 0.45;
vec3 basseLumiereNuit(vec3 c, float k) {
    if (k <= 0.0) return c;
    float Y = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
    if (Y >= SEUIL_NUIT || Y <= 1e-9) return c;
    return c * (SEUIL_NUIT * pow(Y / SEUIL_NUIT, PUISSANCE_NUIT) / Y);
}

// WFS-100 (RG-04) : seuil 1,0 avec genou doux 0,5 (courbe quadratique entre 0,5 et 1,5, puis linéaire)
vec3 seuilBloom(vec3 c) {
    const float t = 1.0, k = 0.5;
    float br = max(c.r, max(c.g, c.b));
    float rq = clamp(br - t + k, 0.0, 2.0 * k);
    rq = rq * rq / (4.0 * k);
    return c * (max(rq, br - t) / max(br, 1e-4));
}
// flou gaussien séparable à 9 prises contiguës (UnrealBloomPass : getSeperableBlurMaterial), poids normalisés
const float G9[5] = float[](0.2270270, 0.1945946, 0.1216216, 0.0540540, 0.0162162);

// WFS-612 : halo des zones très lumineuses, calculé à demi-définition au lieu de 16 lectures par pixel de l'écran.
// L'ancien halo (passe finale) : 4 × 4 lectures bilinéaires aux décalages o = 2i − 3,5 pixels (i = 0..3) autour du pixel, chacune
// plafonnée, seuillée (max(min(s, 24) − 2,5 ; 0)) et pondérée (1 de jour, gaussienne exp(−|o|² / 6) la nuit), puis divisée par la
// somme des poids. Une lecture bilinéaire à cheval sur 2 × 2 pixels vaut la moyenne d'un bloc de 2 × 2 pixels, c'est-à-dire un
// texel d'une image réduite de moitié : pour un pixel pair (k = 2m), les 4 lectures d'une ligne tombent exactement au centre des
// texels m − 2 … m + 1. La somme est séparable (poids gaussien = produit des poids en x et en y) : passe 5 = 4 lectures horizontales
// seuillées, passe 6 = 4 lectures verticales, sur un quart des pixels ; la passe finale ne fait plus qu'une lecture bilinéaire.
// Pixel pair : même valeur que l'ancien halo ; pixel impair : moyenne des deux voisins (écart mesuré au banc, écrit dans la PR).
float poidsHalo(float o) { return pc.params.w != 0.0 ? exp(-o * o / 6.0) : 1.0; }
vec4 passeHalo(int mode) {
    float somme = 0.0;
    for (int i = 0; i < 4; i++) somme += poidsHalo(float(i) * 2.0 - 3.5);
    vec3 s = vec3(0.0);
    if (mode == 5) {
        // texel (m, n) de l'image réduite = bloc de pixels (2m, 2n)…(2m + 1, 2n + 1) de la scène, centre au point 2 × gl_FragCoord
        vec2 px = 1.0 / vec2(textureSize(hdr, 0)), c = gl_FragCoord.xy * 2.0;
        for (int i = 0; i < 4; i++) {
            vec3 v = texture(hdr, (c + vec2(float(i) * 2.0 - 4.0, 0.0)) * px).rgb * pc.params.x;
            s += max(min(v, vec3(24.0)) - 2.5, 0.0) * poidsHalo(float(i) * 2.0 - 3.5);
        }
        return vec4(s / somme, 1.0);
    }
    vec2 q = 1.0 / vec2(textureSize(hdr, 0));   // passe 6 : la source est l'image de la passe 5 (même taille)
    for (int j = 0; j < 4; j++) s += texture(hdr, (gl_FragCoord.xy + vec2(0.0, float(j) - 2.0)) * q).rgb * poidsHalo(float(j) * 2.0 - 3.5);
    return vec4(s / somme, 1.0);
}

vec4 passeBloom(int mode) {
    vec2 px = 1.0 / vec2(textureSize(hdr, 0));
    if (mode == 1) {
        // seuil + réduction de moitié : 4 lectures bilinéaires à cheval sur 2 × 2 pixels → carré de 4 × 4 pixels sans trou ;
        // chaque lecture est plafonnée et seuillée avant la moyenne (un pixel isolé très brillant ne fait pas de tache)
        vec3 s = vec3(0.0);
        for (int i = 0; i < 4; i++) {
            vec2 o = vec2((i & 1) == 0 ? -1.0 : 1.0, (i & 2) == 0 ? -1.0 : 1.0) * px;
            vec3 v = min(texture(hdr, vUv * pc.bloom.w + o).rgb * pc.params.x, vec3(24.0));   // WFS-246 : bloom.w = part de la scène dessinée
            s += pc.params.y > 0.5 ? v : seuilBloom(v);   // WFS-548 (RG-02) : params.y = 1 : fond flouté, sans seuil (toute l'image)
        }
        return vec4(s * 0.25, 1.0);
    }
    if (mode == 2 || mode == 3) {
        vec2 d = (mode == 2 ? vec2(px.x, 0.0) : vec2(0.0, px.y)) * pc.bloom.z;
        vec3 s = texture(hdr, vUv).rgb * G9[0];
        for (int i = 1; i < 5; i++) s += (texture(hdr, vUv + d * float(i)).rgb + texture(hdr, vUv - d * float(i)).rgb) * G9[i];
        return vec4(s, 1.0);
    }
    // remontée : niveau flou × poids + niveau inférieur agrandi par un filtre en tente 3 × 3 (pas de marches ni de losanges)
    vec3 s = texture(hdr, vUv).rgb * pc.bloom.y;
    if (pc.bloom.z > 0.5) {
        vec2 q = 1.0 / vec2(textureSize(bloomTex, 0));
        vec3 u = vec3(0.0);
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
            u += texture(bloomTex, vUv + vec2(x, y) * q).rgb * float((2 - abs(x)) * (2 - abs(y)));
        s += u / 16.0;
    }
    return vec4(s, 1.0);
}

// WFS-615 : agrandissement net de la scène quand elle est dessinée plus petite que l'écran (Basse : 45 % du S21 FE, 1080 × 486
// pour un écran de 2400 × 1080). Avant : une lecture bilinéaire, image floue. Maintenant : filtre bicubique de Catmull-Rom
// (interpolant : passe par la valeur de chaque texel, garde les arêtes), calculé avec 9 lectures bilinéaires au lieu de 16
// (poids séparables regroupés deux à deux, méthode publique de Sigg et Hadwiger, GPU Gems 2, chap. 20). Ses lobes négatifs
// font des anneaux sombres ou clairs autour d'un point très lumineux (lampadaire, phare) : le résultat est borné par le plus petit
// et le plus grand des 4 texels qui entourent le point (même règle que les filtres temporels), aucun anneau possible.
vec3 sceneNette(vec2 uv) {
    vec2 taille = vec2(textureSize(hdr, 0)), px = 1.0 / taille;
    vec2 pos = uv * taille, centre = floor(pos - 0.5) + 0.5, f = pos - centre;
    // poids de Catmull-Rom des 4 texels de chaque axe (somme = 1)
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f)), w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f)), w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w12 = w1 + w2, o12 = w2 / w12;   // texels 1 et 2 lus ensemble par une lecture bilinéaire placée entre eux
    vec2 t0 = (centre - 1.0) * px, t3 = (centre + 2.0) * px, t12 = (centre + o12) * px;
    vec3 c = (texture(hdr, vec2(t0.x, t0.y)).rgb * w0.x + texture(hdr, vec2(t12.x, t0.y)).rgb * w12.x + texture(hdr, vec2(t3.x, t0.y)).rgb * w3.x) * w0.y
           + (texture(hdr, vec2(t0.x, t12.y)).rgb * w0.x + texture(hdr, vec2(t12.x, t12.y)).rgb * w12.x + texture(hdr, vec2(t3.x, t12.y)).rgb * w3.x) * w12.y
           + (texture(hdr, vec2(t0.x, t3.y)).rgb * w0.x + texture(hdr, vec2(t12.x, t3.y)).rgb * w12.x + texture(hdr, vec2(t3.x, t3.y)).rgb * w3.x) * w3.y;
    if (pc.bloom.z > 1.5) return max(c, vec3(0.0));   // évol : Basse rapide de jour (pas de lampe : anneaux invisibles), 4 lectures de moins
    // bornes : les 4 texels autour du point (bords de la cible recopiés)
    ivec2 i0 = clamp(ivec2(centre - 0.5), ivec2(0), ivec2(taille) - 1), i1 = min(i0 + 1, ivec2(taille) - 1);
    vec3 a = texelFetch(hdr, i0, 0).rgb, b = texelFetch(hdr, ivec2(i1.x, i0.y), 0).rgb;
    vec3 d = texelFetch(hdr, ivec2(i0.x, i1.y), 0).rgb, e = texelFetch(hdr, i1, 0).rgb;
    return clamp(c, min(min(a, b), min(d, e)), max(max(a, b), max(d, e)));
}

void main() {
    int mode = int(pc.bloom.x + 0.5);
    if (mode >= 5) { outColor = passeHalo(mode); return; }   // WFS-612
    if (mode != 0) { outColor = passeBloom(mode); return; }
    vec2 uvS = vUv * (pc.bloom.w > 0.0 ? pc.bloom.w : 1.0);   // WFS-246 (RG-07) : part de la cible de scène dessinée
    // WFS-548 (RG-02) : params.z < 0 : écran arrêté, la scène est remplacée par la chaîne du bloom calculée sans seuil (somme des
    // 5 niveaux flous, déjà exposée) : fond flouté ; −params.z = 1 / somme des poids des niveaux (même clarté que la scène)
    // WFS-615 : scène plus petite que l'écran (moins de 0,98 texel par pixel de l'écran) : agrandissement net ; à 100 % : lecture
    // directe, image identique à avant (la taille d'un pixel en texels est la même sur tout l'écran : branche uniforme)
    const vec2 texParPixel = fwidth(uvS * vec2(textureSize(hdr, 0)));
    const bool agrandie = max(texParPixel.x, texParPixel.y) < 0.98;
    // évol : Basse rapide (bloom.z = 2) : la scène a la taille de la swapchain (réduite, agrandie par Android) ; si la résolution
    // dynamique la réduit encore, simple lecture bilinéaire (1 lecture au lieu de 9)
    const bool rapide = pc.bloom.z > 1.5;
    vec3 scene = pc.params.z < 0.0 ? texture(bloomTex, vUv).rgb * (-pc.params.z) / max(pc.params.x, 1e-6) : (agrandie && !rapide) ? sceneNette(uvS) : texture(hdr, uvS).rgb;
    vec3 c = visionNuit(scene, abs(pc.params.w), pc.bloom.y) * pc.params.x;   // WFS-230 : vision de nuit (rien de jour)
    c = basseLumiereNuit(c, pc.params.w);   // WFS-276 : basses lumières de la nuit relevées (rien de jour ; params.w < 0 : Ville, rien)
    // léger halo autour des zones très lumineuses (soleil, reflets) : carré de 8 × 8 pixels autour du pixel, seuillé et plafonné
    // (WFS-32 : pas de grille de points ; WFS-382 : rond la nuit). WFS-612 : déjà sommé à demi-définition (passes 5 et 6, voir
    // passeHalo) ; ici une seule lecture bilinéaire : coordonnée réduite (X + 0,5) / 2, X = coordonnée du pixel dans la scène
    // (pixel pair : centre d'un texel, même valeur qu'avant ; impair : entre deux texels).
    vec3 glow = vec3(0.0);
    // WFS-419 : diagnostic « sans post » (bloom.z = 1 dans la passe finale, 0 par défaut) : halo sauté
    if (pc.bloom.z < 0.5 && pc.params.z >= 0.0) {
        vec2 X = uvS * vec2(textureSize(hdr, 0));
        glow = texture(haloTex, (X + 0.5) * 0.5 / vec2(textureSize(haloTex, 0))).rgb;
    }
    // WFS-382 (RG-03, ANO-222) : la nuit (params.w ≠ 0), halo et bloom compressés en douceur sur leur luminance Y : e / (1 + Y / 0,35),
    // presque rien sous 0,05, jamais plus de 0,35 ajouté ; continu, sans palier ni changement de teinte (2e revue du lead dev : un
    // min() par canal faisait un disque gris, un carré et un anneau irisé autour des sources vives) ; le jour, rien ne change
    c += pc.params.w != 0.0 ? eclatNuit(glow * 0.35) : glow * 0.35;   // WFS-612 : glow déjà divisé par la somme des poids
    // bloom (WFS-15, WFS-100 : UnrealBloomPass du jeu web) : chaîne « dual filter » de 5 niveaux calculée avant cette passe
    // (Renderer::passesBloom) ; force 0 (qualité basse, GPU logiciel) : rien n'est lu, image identique
    if (pc.params.z > 0.0) { vec3 b = texture(bloomTex, vUv).rgb * pc.params.z; c += pc.params.w != 0.0 ? eclatNuit(b) : b; }   // WFS-382
    c = aces(c);
    vec2 q = vUv - 0.5;
    c *= 1.0 - dot(q, q) * 0.35;
    // WFS-214 (RG-01, ANO-109) : tramage AVANT la conversion 8 bits, dans l'espace des codes de l'écran. Avant : ±0,5 / 255 ajouté
    // en lumière linéaire même quand l'écran encode en sRGB (sortie matérielle, cas du téléphone et du banc) : dans un ciel clair
    // (code sRGB ≈ 0,7), un pas de code vaut ≈ 1,6 / 255 en linéaire, le bruit ne couvrait qu'un tiers de pas → paliers (anneaux
    // autour du soleil). Maintenant : bruit triangulaire (somme de deux bruits uniformes) de ±1 code, ajouté au code sRGB puis
    // ramené en linéaire si l'écran réencode : la marche disparaît à toute clarté, sans biais de teinte (moyenne nulle).
    // Réf. : R. A. Wannamaker, S. P. Lipshitz, J. Vanderkooy, « A Theory of Nonsubtractive Dither », IEEE Trans. Signal Proc. 48(2), 2000.
    if (rapide) {
        // évol : Basse rapide : tramage bon marché (bruit entrelacé : aucun sinus) au lieu de deux hachages en sinus ; même rôle
        // (pas de paliers dans le ciel). Sortie matérielle sRGB : tramage dans un espace gamma 2 approché (racine carrée), sans
        // les deux conversions sRGB exactes ; sortie 8 bits brute (cas du téléphone) : même courbe gamma 2,2 qu'avant
        float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
        if (pc.params.y >= 0.5) { vec3 g = sqrt(clamp(c, 0.0, 1.0)) + n / 255.0; outColor = vec4(g * g, 1.0); }
        else outColor = vec4(pow(c, vec3(1.0 / 2.2)) + n / 255.0, 1.0);
        return;
    }
    c = pc.params.y < 0.5 ? pow(c, vec3(1.0 / 2.2)) : srgbCode(c);
    c += tramageTriangulaire(gl_FragCoord.xy) / 255.0;
    if (pc.params.y >= 0.5) c = srgbLineaire(clamp(c, 0.0, 1.0));
    outColor = vec4(c, 1.0);
}
