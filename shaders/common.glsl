// WaForSpeed — données communes aux shaders de scène
// WFS-222 : SANS_DISCARD = vrai pour les pipelines des objets opaques sans découpe (ni alpha masqué, ni tramage de fondu,
// ni passe de reflet) : le pilote retire les « discard » du shader, et le test de profondeur se fait AVANT le shader
// (early-Z, LRZ des GPU mobiles) : les pixels cachés ne sont plus calculés. Faux par défaut : comportement d'avant.
layout(constant_id = 0) const bool SANS_DISCARD = false;
// WFS-263 (RG-01) : LEGER = vrai pour la variante légère de scene.frag (décor dont le point le plus proche est à plus de 70 m) :
// sans carte de normales, une seule lecture de la sonde (cube dominant) au lieu de trois ; faux par défaut
layout(constant_id = 1) const bool LEGER = false;
// Moteur 40 img/s : MASQUE_FAMILLE = drapeaux de matériau que ce pipeline sait dessiner (tous par défaut). Le moteur choisit,
// pour chaque objet, le plus petit pipeline dont le masque contient tous les drapeaux de son matériau : le pilote retire au
// chargement tout le code des autres familles (route, eau, peinture, vitres…). Le shader complet (≈ 20 000 instructions)
// gardait sinon les registres du pire cas pour chaque pixel : beaucoup moins de pixels en vol sur un GPU mobile (Adreno, Mali).
// Même image au pixel près : un matériau n'a jamais un drapeau absent du masque de son pipeline.
layout(constant_id = 2) const uint MASQUE_FAMILLE = 0xFFFFFFFFu;
// évol : A2C = vrai pour les pipelines à découpe dessinés avec MSAA et « alpha to coverage » : le bord du feuillage, des grillages et
// des clôtures découpés n'est plus un escalier d'un pixel (couverture partielle du pixel par les échantillons du MSAA)
layout(constant_id = 3) const bool A2C = false;
// vrai si le matériau porte un des drapeaux f ; faux à la compilation quand la famille du pipeline n'en a aucun
bool aF(uint flags, uint f) { return (MASQUE_FAMILLE & f) != 0u && (flags & f) != 0u; }
layout(set = 0, binding = 0) uniform Frame {
    mat4 viewProj;
    mat4 invViewProj;
    vec4 camPos;      // xyz caméra, w temps (s)
    vec4 sunDir;      // xyz direction VERS le soleil, w intensité
    vec4 sunColor;    // rgb
    vec4 skyTop;      // rgb zénith
    vec4 skyHorizon;  // rgb horizon
    vec4 groundCol;   // rgb sol (lumière renvoyée)
    vec4 fog;         // rgb couleur, a densité
    vec4 misc;        // x exposition, y nuit (0/1), z intensité ambiante, w réflexions
    mat4 shadowMat;   // monde → carte d'ombre du soleil (WFS-07)
    vec4 shadowP;     // x ombres actives (0/1), y taille d'un texel (uv), z décalage normal (m), w biais de profondeur
    // WFS-45 : projecteurs, lumière hémisphère, brouillard linéaire (three.js r128)
    vec4 camFwd;      // xyz direction regardée par la caméra (profondeur du brouillard linéaire)
    vec4 fogLin;      // x début, y fin du brouillard linéaire (three Fog) ; y = 0 : brouillard exponentiel
    vec4 hemiSky;     // rgb couleur du haut × intensité (HemisphereLight) ; w 1 = active, sinon ambiance du ciel
    vec4 hemiGround;  // rgb couleur du bas × intensité
    vec4 spotN;       // x nombre de projecteurs (0 à 12 : WFS-09, phares + lampadaires ; WFS-226 : phares des autres voitures)
    vec4 spotPos[12];  // xyz position, w portée (0 = infinie)
    vec4 spotDir[12];  // xyz direction éclairée, w décroissance
    vec4 spotCol[12];  // rgb couleur × intensité × PI
    vec4 spotCone[12]; // x cos(angle), y cos(angle × (1 − pénombre))
    // WFS-09 / WFS-16 : nuit, route mouillée, reflets
    vec4 nuitA;       // x route mouillée (0/1), y flaques (0/1, qualité haute), z reflets temps réel lisibles (0/1),
                      // w 1 = passe de reflet (vue miroir : faces inversées, rien sous le plan)
    vec4 nuitB;       // x hauteur du plan de reflet (m), y 1 / largeur, z 1 / hauteur de la scène (pixels),
                      // w force du reflet de la route mouillée (WFS-142, configgame ; −1 = aucun reflet, mesure du banc)
    // WFS-151 (accroche E13) : SH9 d'irradiance / π pré-exposées ; iblA x actif, y poids de la sonde B, z/w niveau max A/B ;
    vec4 iblSH[9]; vec4 iblA; vec4 iblB; vec4 cielP;   // iblB x k, y/z k / échelle A/B, w lumières artistiques ; cielP : eclairage_ciel.glsl
    // WFS-227 (accroche E13) : cascades d'ombre du soleil (src/render/eclairage_ombres.h) : matrices monde → cascade, fin de chaque
    // cascade le long du regard (m), demi-côté (m) ; ombreP x nombre de cascades, y qualité (1 Moyenne, 2 Haute, 3 Ultra),
    // z côté d'une tuile de l'atlas (texels), w tan(0,53°) (pénombre)
    mat4 ombreCasc[4]; vec4 ombreFin; vec4 ombreDemi; vec4 ombreP;
    // WFS-613 : lumières de nuit par tuile d'écran (src/render/tuiles_lumieres.h) : caméra principale et masques de 16 bits
    // (2 tuiles par mot), lus par masqueLumieres (eclairage.glsl)
    mat4 vpTuiles; uvec4 tuilesL[64];
} F;
// Évol (Basse rapide) : F.spotN.z = 4,25 en Basse (4 lectures du reflet mouillé, inchangé) : décor, sols et route en ombrage léger à
// toute distance (pas de carte de normales, une lecture de la sonde), et défauts fins de la chaussée. Voitures,
// vitres et transparents restent complets. WFS_EVOL_BASSE_COMPLETE=1 (banc) : Basse d'avant (4,0).
bool basseLegere() { return fract(F.spotN.z) > 0.1; }
layout(set = 0, binding = 1) uniform sampler2DShadow shadowMap;
layout(set = 0, binding = 2) uniform sampler2D reflTex;   // WFS-16 : reflet de la scène sur la chaussée mouillée
layout(set = 0, binding = 3) uniform samplerCube iblCubeA;   // WFS-151 : sondes préfiltrées GGX (A ancienne, B récente)
layout(set = 0, binding = 4) uniform samplerCube iblCubeB;
layout(set = 0, binding = 5) uniform sampler2D iblBrdf;      // WFS-151 : table BRDF du split-sum (NoV, rugosité)
vec3 iblPrefiltre(vec3 d, float r) {   // WFS-151 : luminance pré-exposée de l'environnement, rugosité r (une lecture hors mélange)
    if (F.iblA.y > 0.999) return textureLod(iblCubeB, d, r * F.iblA.w).rgb * F.iblB.z;
    return mix(textureLod(iblCubeA, d, r * F.iblA.z).rgb * F.iblB.y, textureLod(iblCubeB, d, r * F.iblA.w).rgb * F.iblB.z, F.iblA.y);
}

// ciel analytique : sert à la fois pour le fond et pour les reflets (voitures, vitres)
vec3 skyColor(vec3 d, float sunK) {
    if (F.iblA.x > 0.5) return iblPrefiltre(d, 0.0);   // WFS-151 (RG-04) : reflets de l'environnement réel (sonde)
    float h = clamp(d.y, -1.0, 1.0);
    vec3 col = mix(F.skyHorizon.rgb, F.skyTop.rgb, pow(clamp(h, 0.0, 1.0), 0.45));
    col = mix(col, F.groundCol.rgb * 0.6, smoothstep(0.0, -0.25, h));      // sous l'horizon : sol
    float s = max(dot(d, normalize(F.sunDir.xyz)), 0.0);
    col += F.sunColor.rgb * (pow(s, 900.0) * 60.0 * sunK + pow(s, 12.0) * 0.25) * F.sunDir.w;   // disque + halo
    return col;
}
vec3 skyColor(vec3 d) { return skyColor(d, 1.0); }
