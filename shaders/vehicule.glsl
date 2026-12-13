// WaForSpeed — WFS-149 (RG-05) : code de scene.frag déplacé tel quel (rien de réécrit), inclus par scene.frag et
// scene_skin.frag après leurs entrées, uniformes et drapeaux F_* (il les lit directement).
// Domaine : E10 Véhicules. Fondu des versions allégées, ombre de contact, tache des phares, vernis, vitres, fantôme.

// WFS-134 (RG-12) : fondu entre la voiture complète et sa version allégée (tramage écran 4×4 complémentaire)
void fonduLod() {
    ivec2 q = ivec2(gl_FragCoord.xy) & 3;
    const float B[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
    float seuil = (B[q.y * 4 + q.x] + 0.5) / 16.0, w = -pc.emissive.w;
    if (!SANS_DISCARD && (w < 2.5 ? seuil >= w - 1.0 : seuil < w - 3.0)) discard;   // WFS-222
}
// WFS-09 : tache des phares sur la route (beamTex('pool') de js/cars/models.js) ; bloc F_POOL de main
vec4 tachePhares() {
    // uv.x = travers (0..1 sur BEAM.wid = 26 m), uv.y = distance devant le pare-chocs / BEAM.len (110 m) ;
    // mélange multiplicatif : sol × (1 + faisceau), comme MAT.headPool (DstColor + One)
    float dm = vUv.y * 110.0, xm = (vUv.x - 0.5) * 26.0;
    float rise = min(1.0, dm / 2.5);
    float fall = 1.0 / (1.0 + pow(dm / 32.0, 2.0)) * (1.0 - max(0.0, (dm - 110.0 * 0.82) / (110.0 * 0.18)));
    float spread = 0.9 + dm * 0.32, spotW = 0.8 + dm * 0.06;
    float wide = exp(-0.5 * pow(xm / spread, 4.0));
    float hot = 0.3 * exp(-0.5 * pow((dm - 36.0) / 22.0, 2.0)) * exp(-0.5 * pow(xm / spotW, 2.0));
    float a = clamp(rise * (fall * wide * 0.7 + hot), 0.0, 1.0);
    return vec4(pc.color.rgb * a * (1.0 - fogAt(vWorld)), 1.0);
}
// ombre de contact (F_SHADOW) : rectangle aux bords très doux
vec4 ombreContact() {
    vec2 q = abs(vUv * 2.0 - 1.0);
    float a = (1.0 - smoothstep(0.55, 1.0, q.x)) * (1.0 - smoothstep(0.6, 1.0, q.y));
    return vec4(0.0, 0.0, 0.0, a * pc.color.a);
}
// WFS-270 (RG-01, RG-02) : éclairement moyen de la chaussée autour de la voiture la nuit (phares, lampadaires), en lux
// pré-exposés : 3 points au sol (4 m, 6,5 m et 10 m devant le centre de la voiture), lumières de l'image (E13, lecture seule).
// Même valeur pour tous les pixels d'une voiture (branche cohérente) ; 0 de jour (aucun projecteur, et appel réservé à la nuit).
vec3 eclairementRouteAutour() {
    vec3 o = pc.model[3].xyz;
    vec3 av = vec3(pc.model[2].x, 0.0, pc.model[2].z);   // avant du modèle = −Z local (phares en −L/2, nuit.cpp)
    av = dot(av, av) > 1e-8 ? -normalize(av) : vec3(0.0, 0.0, 1.0);
    int n = int(F.spotN.x + 0.5);
    vec3 E = vec3(0.0);
    const float DEVANT[3] = float[3](4.0, 6.5, 10.0);   // m devant le centre de la voiture
    for (int j = 0; j < 3; j++) {
        vec3 p = o + av * DEVANT[j] + vec3(0.0, 0.02, 0.0);
        for (int i = 0; i < 12; i++) {
            if (i >= n) break;
            vec3 Lv = F.spotPos[i].xyz - p;
            float d = length(Lv);
            vec3 L = Lv / max(d, 1e-4);
            float cosT = dot(L, -F.spotDir[i].xyz), NoL = max(L.y, 0.0);
            bool croisement = F.spotCone[i].z > 0.5;
            if ((!croisement && cosT <= F.spotCone[i].x) || (croisement && (d > F.spotPos[i].w || cosT < 0.17)) || NoL <= 0.0) continue;
            if (d < 2.0) continue;   // champ proche d'une optique (1/d² non borné) : pas un éclairement de la chaussée voisine
            float range = F.spotPos[i].w, decay = F.spotDir[i].w;
            float att = (range > 0.0 && decay > 0.0) ? pow(clamp(1.0 - d / range, 0.0, 1.0), decay) : 1.0;
            E += F.spotCol[i].rgb * (croisement ? feuCroisement(-L, F.spotDir[i].xyz, d, range) : smoothstep(F.spotCone[i].x, F.spotCone[i].y, cosT) * att) * NoL;
        }
    }
    return E / 3.0;
}
// WFS-488 (RG-04, RG-05) : couleur de la peinture au pixel. Couleur 2 (toit, coques de rétroviseurs) posée par la partie dans
// pc.color.w = −(0xRRGGBB + 1) (src/render/vehicule_peinture2.h ; ≥ 0 : une seule couleur, aspect d'avant) ; pièces en couleur 2
// repérées au chargement par une normale de longueur 4 (sommets dédoublés au bord : limite nette sur le joint). Même vernis, même
// rugosité et même métal que la couleur principale ; sRGB → linéaire comme hexColor (game.cpp) : puissance 2,2.
bool marquePeinture2() { return length(vNrm) >= 2.0 * length(pc.model[1].xyz); }
vec4 couleurPeinture() {
    if (pc.color.w > -0.5) return pc.color;
    if (!marquePeinture2()) return vec4(pc.color.rgb, 1.0);
    uint h = uint(-pc.color.w) - 1u;   // entier exact (−0,5 serait perdu au-delà de 2²³)
    vec3 c = vec3(float((h >> 16) & 255u), float((h >> 8) & 255u), float(h & 255u)) / 255.0;
    return vec4(pow(c, vec3(2.2)), 1.0);
}
// couleur d'un matériau non peint : alpha remis à 1 quand pc.color.w porte une couleur 2 (pièce opaque, voir peinture2Piece)
vec4 couleurMateriau() { return pc.color.w < -0.5 ? vec4(pc.color.rgb, 1.0) : pc.color; }
// WFS-488 : pièce d'origine NON peinte (toit noir ou carbone pris dans les garnitures noires : Corsa, M4, Range Rover Sport, Brezza) :
// avec une couleur 2, ses pixels marqués deviennent de la peinture (couleur 2, vernis), sans carte de normales ; finition de la
// carrosserie dans pc.params.z = 4 + métal × 100 (entier) + rugosité (< 1) ; pixels non marqués : aspect d'origine
bool peinture2Piece(uint flags) { return !aF(flags, F_PAINT) && pc.color.w < -0.5 && marquePeinture2(); }
void finitionPeinture2(inout float metal, inout float rough) { float v = pc.params.z - 4.0; metal = floor(v) / 100.0; rough = fract(v); }
// peinture : couche de vernis par-dessus (reflets du ciel et du soleil). WFS-490 : rugosité du vernis rV (0,03 = brillant, aspect
// d'avant), force du vernis kV (0 = pas de vernis : mat, chromé ; la lumière de nuit de la chaussée reste reçue) et couleur qui
// reçoit cette lumière de nuit (cNuit : couleur de la peinture, ou celle de la finition)
void vernisCouche(inout vec3 col, vec3 R, vec3 sun, float NoV, float NoH, float NoL, float aaKernel, float specK, float rV, float kV, vec3 cNuit) {
    float Fc = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
    vec3 solNuit = vec3(0.0);   // WFS-270 : luminance de la chaussée éclairée autour de la voiture (0 de jour)
    if (F.misc.y > 0.5) {
        // WFS-270 (RG-02) : la nuit, la peinture reçoit aussi la lumière de la chaussée éclairée qui l'entoure : rebond du sol
        // (asphalte usé ρ = 0,14, DA-realisme § 3 ; facteur de vue du sol (1 − N.y) / 2) et lumière diffusée par l'air humide
        // et le décor proche (part isotrope K_DIFFUS, calée sur RG-02 : carrosserie / route entre 0,4 et 1,5, journal).
        // Hors des lumières (aucun projecteur proche) : 0, la peinture garde le seul ciel de lune (iblDiffus), comme la route.
        // Luminance de la chaussée compressée au-delà de L_SAT (pré-exposée) : sous plusieurs faisceaux proches (grille de
        // départ en ville), la peinture ne sature pas en blanc ; elle garde sa teinte.
        const float RHO_ROUTE = 0.14, K_DIFFUS = 2.0, L_SAT = 0.5;
        vec3 Nc = normalize(R + normalize(F.camPos.xyz - vWorld));   // normale de la pièce (R = reflect(−V, N))
        // WFS-423 (RG-02) : en Basse, valeur calculée une fois par voiture sur le CPU (src/render/eclairement_voiture.h, même formule),
        // posée dans pc.nuit (w = 1) ; sinon (Moyenne, Haute, pièces hors voiture) : calcul d'avant, ici
        solNuit = RHO_ROUTE * (pc.nuit.w > 0.5 ? pc.nuit.rgb : eclairementRouteAutour()) / PI;
        solNuit /= 1.0 + dot(solNuit, vec3(0.2126, 0.7152, 0.0722)) / L_SAT;
        col += cNuit * solNuit * (0.5 * (1.0 - Nc.y) + K_DIFFUS) * specK;   // WFS-488 : couleur 2 sur le toit (cNuit)
    }
    if (kV <= 0.0) return;   // WFS-490 : finition sans vernis (mat, chromé)
    float acA = sqrt(rV * rV * rV * rV + aaKernel);                   // vernis : alpha 0,0009 (brillant), élargi sur les arêtes
    float sunKc = clamp(1.0 - sqrt(aaKernel) * 4.0, 0.0, 1.0);        // disque du soleil reflété : seulement si net
    if (rV > 0.05) sunKc *= pow(1.0 - rV, 6.0);                       // WFS-490 : vernis satiné : pas de disque net
    // WFS-134 (RG-06, ANO-67) : sous l'horizon, le vernis reflète la chaussée sombre, pas le sol clair du ciel (taches
    // beiges des tranches de portes et des bas de caisse vus en rasant)
    // WFS-270 (RG-03) : la nuit, sous l'horizon, le vernis reflète la chaussée éclairée autour (bas de caisse, flancs)
    vec3 cielR = skyColor(R, sunKc);
    if (rV > 0.05) cielR = mix(cielR, mix(F.skyHorizon.rgb, F.skyTop.rgb, 0.5), clamp(rV * 1.6, 0.0, 1.0));   // WFS-490 : ciel flou (satiné)
    vec3 ciel = mix(cielR, max(F.groundCol.rgb * 0.3, solNuit), smoothstep(0.0, -0.3, R.y));
    vec3 vernis = (ciel * F.misc.z * F.misc.w + D_GGX(NoH, acA) * V_Smith(NoV, NoL, acA) * sun * NoL) * Fc;
    col = col * (1.0 - Fc * kV) + min(vernis, vec3(SPEC_MAX)) * specK * kV;   // WFS-100 RG-01 / RG-02 ; WFS-490 : × kV (1 = brillant)
}
void vernisPeinture(inout vec3 col, vec3 R, vec3 sun, float NoV, float NoH, float NoL, float aaKernel, float specK) {
    vernisCouche(col, R, sun, NoV, NoH, NoL, aaKernel, specK, 0.03, 1.0, couleurPeinture().rgb);   // brillant : aspect d'avant
}
// ---------------------------------------------------------------------------------------------------------------------------
// WFS-490 (épic E18) : finitions de la peinture du joueur. Un seul shader : la finition voyage dans le métal des pièces peintes
// (pc.params.x = métal + 2 × finition, src/render/vehicule_finitions.h ; 0 = brillant, valeur d'avant, aucun changement).
// Valeurs sourcées : references/reel/voitures/peintures.md (rugosités, réflectances, tailles de paillettes, flop).
const int FIN_BRILLANT = 0, FIN_METALLISE = 1, FIN_NACRE = 2, FIN_MAT = 3, FIN_SATINE = 4, FIN_CHROME = 5, FIN_CAMELEON = 6, FIN_CANDY = 7;
const float FIN_VERNIS_BRILLANT = 0.03;   // rugosité du vernis 2K brillant (≥ 90 GU à 20°) : valeur d'avant (alpha 0,0009)
const float FIN_VERNIS_SATINE = 0.18;     // vernis satiné (30 à 60 GU à 60°)
const float FIN_MAT_RUGOSITE = 0.62;      // vernis mat (< 10 GU à 60°) : reflet du soleil large et faible, aucun reflet net
const float FIN_SATINE_RUGOSITE = 0.45;   // base sous le vernis satiné
const float FIN_METAL_RUGOSITE = 0.35;    // base métallisée (paillettes d'aluminium orientées ± 15°)
const float FIN_METAL_METAL = 0.65;       // part « métal » de la base métallisée (aluminium à 15-20 % du film, réflectance 0,91)
const float FIN_NACRE_RUGOSITE = 0.30, FIN_NACRE_METAL = 0.25;   // mica enrobé d'oxyde de titane : reflet doux et teinté
const float FIN_CHROME_F0 = 0.60;         // chrome (chrome métal, n et k de Rakić 1998) : réflectance 0,55 à 0,65 dans le visible
const float FIN_CHROME_RUGOSITE = 0.06;   // chrome poli (DA-realisme § 3 : 0,05 à 0,15, métal 1)
const float FIN_CHROME_TEINTE = 0.15;     // part de la couleur choisie dans la teinte du chrome (au plus 15 % : il reste un miroir)
// WFS-552 (R19, maquette 01) : caméléon à deux teintes : la couleur choisie de face, sa teinte opposée (+ 3,3 rad : orange 30° →
// bleu ≈ 219°) sur les flancs vus de biais, passage entre 25 et 40 % d'incidence rasante (pigments à interférence « flip-flop » à
// deux couleurs) ; mélange direct des deux teintes, sans passer par les couleurs intermédiaires (pas d'arc-en-ciel sur les galbes)
const float FIN_CAMELEON_TOUR = 3.3;      // teinte du flop (rad depuis la couleur choisie)
const float FIN_CAMELEON_DEBUT = 0.25, FIN_CAMELEON_FIN = 0.40;   // incidence rasante (1 − N·V) du début et de la fin du passage
const float FIN_CANDY_RUGOSITE = 0.20, FIN_CANDY_METAL = 0.85;   // base argent sous le vernis teinté
const float FIN_PAILLETTE = 0.0004;       // taille d'une cellule de paillette au plus près (m) : 0,4 mm (amas de paillettes de 20-40 µm)

// chaussée vue dans un miroir (chrome), avant le facteur des réflexions : asphalte ρ = 0,14 (DA-realisme § 3, comme WFS-270) éclairé
// comme le sol de scene.frag (soleil × cos / π + ambiance du ciel vers le haut), sans ombre (la chaussée reflétée est loin de la voiture)
vec3 chausseeReflechie(vec3 sun) {
    const float RHO = 0.14;
    return RHO * (sun * max(normalize(F.sunDir.xyz).y, 0.0) / PI + F.skyTop.rgb * F.misc.z);
}
// WFS-492 : numéro de la skin de la pièce peinte (0 : aucune), lu par lireFinition dans le métal codé (+ 16 × skin)
int skinPixel = 0;
int lireFinition(inout float metal) {
    float k = floor(metal / 16.0);   // WFS-492 : skin (vehicule_skin.h) ; métal + 2 × finition < 16
    skinPixel = int(clamp(k, 0.0, 6.0));   // WFS-495 : 6 (WFS-552 ; 5 avant) = habillage cuit (skin + autocollants, SKIN_CUIT)
    metal -= 16.0 * k;
    float f = floor(metal * 0.5);
    metal -= 2.0 * f;
    return int(clamp(f, 0.0, 7.0));
}
// position du pixel dans le repère de la voiture (les paillettes suivent la carrosserie, sans glisser ni fourmiller)
vec3 positionCarrosserie() {
    mat3 M = mat3(pc.model);
    return (transpose(M) * (vWorld - pc.model[3].xyz)) / max(dot(M[0], M[0]), 1e-8);
}
vec3 hachage33(vec3 p) {
    p = fract(p * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.xxy + p.yxx) * p.zyx);
}
// éclat d'une paillette pour une taille de cellule t (m) : une cellule sur 6 porte une paillette plane, inclinée au hasard de ±8°
// (paillettes de série orientées dans le film, Kirchner et al. 2007) : elles ne brillent qu'autour du reflet du soleil
float eclatCellule(vec3 q, float t, vec3 N, vec3 H, float NoL) {
    vec3 h = hachage33(floor(q / t) + vec3(17.0, 59.0, 113.0));
    if (h.z > 0.16) return 0.0;
    vec3 T = normalize(cross(N, abs(N.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0))), B = cross(N, T);
    vec3 Nf = normalize(N + (T * (h.x * 2.0 - 1.0) + B * (h.y * 2.0 - 1.0)) * 0.14);   // tan 8° = 0,14
    float NfH = max(dot(Nf, H), 0.0);
    return D_GGX(NfH, 0.05) * 0.91 * NoL * 0.04;   // aluminium 0,91 ; part de la cellule couverte ≈ 0,04 (point plus fin qu'un pixel)
}
// paillettes : taille de cellule choisie d'après la taille du pixel (jamais plus petite que lui : pas de fourmillement), deux
// tailles voisines mêlées en fondu (aucun saut quand la caméra avance) ; au loin, les paillettes se fondent dans la couleur
// moyenne (base métallisée). Basse : aucune paillette (RG-10), même couleur moyenne.
float paillettes(vec3 N, vec3 H, float NoL) {
    float px = length(fwidth(vWorld));   // dérivée calculée avant tout retour anticipé (contrôle uniforme, résultat défini)
    if (F.spotN.z > 0.5 && F.spotN.z < 8.0) return 0.0;   // Basse (WFS-263 : 4 lectures en Basse, 12 sinon)
    if (NoL <= 0.0) return 0.0;
    float niv = log2(max(px / FIN_PAILLETTE, 1.0));
    float n0 = floor(niv), fr = niv - n0;
    float t0 = FIN_PAILLETTE * exp2(n0);
    if (t0 > 0.003) return 0.0;   // cellules de plus de 3 mm : paillettes invisibles à cette distance
    vec3 q = positionCarrosserie();
    float e = eclatCellule(q, t0, N, H, NoL) * (1.0 - fr) + eclatCellule(q, t0 * 2.0, N, H, NoL) * fr;
    // seulement dans la tache du reflet du soleil (± 10°) et de près : cellules jamais plus petites qu'un pixel, effacées dès
    // que le pixel dépasse 1,5 à 3 mm (au-delà, une paillette réelle de 20-40 µm ne se voit plus seule)
    return e * smoothstep(0.96, 0.99, dot(N, H)) * (1.0 - smoothstep(0.0015, 0.003, t0));
}
// teinte tournée de a radians en TSV (teinte, saturation, valeur), sur la couleur affichée (sRGB approché, puissance 1/2,2) :
// saturation (au moins 0,85) et clarté gardées, couleurs vives (une rotation à luminance constante donnait des olives boueuses)
vec3 tournerTeinte(vec3 c, float a) {
    vec3 s = pow(max(c, vec3(0.0)), vec3(1.0 / 2.2));
    float mx = max(s.r, max(s.g, s.b)), mn = min(s.r, min(s.g, s.b)), d = mx - mn;
    float h = 0.0;
    if (d > 1e-5) h = mx == s.r ? mod((s.g - s.b) / d, 6.0) : mx == s.g ? (s.b - s.r) / d + 2.0 : (s.r - s.g) / d + 4.0;
    h = fract(h / 6.0 + a / 6.2831853);
    float sat = max(mx > 1e-5 ? d / mx : 0.0, 0.85);
    vec3 k = clamp(abs(fract(h + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return pow(mx * mix(vec3(1.0), k, sat), vec3(2.2));
}
// teinte normalisée (canal le plus fort = 1) : couleur d'un vernis teinté ou d'un chrome teinté
vec3 teinteNormee(vec3 c) { return c / max(max(c.r, max(c.g, c.b)), 1e-3); }

float skinCouverture = 0.0;   // WFS-552 : part du pixel couverte par la skin (0 à 1), posée par habillage ; lue par le caméléon
// surface sous le vernis : couleur (albedo), métal et rugosité selon la finition ; NoV = cosinus de la vue (flop, angle)
void finitionSurface(int fin, inout vec3 albedo, inout float metal, inout float rough) {
    // angle pris sur la normale lissée du maillage (sans la carte de normales) : variation continue sur la carrosserie, sans
    // taches dues au relief fin (RG-07 : pas de bandes)
    float NoVg = clamp(abs(dot(normalize(vNrm), normalize(F.camPos.xyz - vWorld))), 0.0, 1.0);
    float rasant = 1.0 - NoVg;
    if (fin == FIN_METALLISE) {
        albedo *= mix(0.15, 1.6, pow(NoVg, 0.9));   // flop : plus clair de face, plus sombre de biais (moyenne ≈ 1)
        metal = FIN_METAL_METAL; rough = FIN_METAL_RUGOSITE;
    } else if (fin == FIN_NACRE) {
        // mica : reflet légèrement froid de face, doré / rosé en rasant (interférence du TiO2)
        // lustre laiteux : ≤ 0,03 sur une couleur saturée (pas de rouge délavé), jusqu'à 0,075 sur les blancs et les gris
        float k = smoothstep(0.15, 0.85, rasant), mx = max(albedo.r, max(albedo.g, albedo.b));
        float chroma = mx > 1e-4 ? (mx - min(albedo.r, min(albedo.g, albedo.b))) / mx : 0.0;
        albedo = albedo * mix(vec3(0.97, 0.99, 1.03), vec3(1.10, 0.88, 0.70), k) + vec3(1.0, 0.83, 0.67) * mix(0.075, 0.03, chroma) * (1.0 - 0.6 * k)
               + vec3(0.09, 0.055, 0.01) * k;   // reflet doré d'interférence du TiO₂ en rasant
        metal = FIN_NACRE_METAL; rough = FIN_NACRE_RUGOSITE;
    } else if (fin == FIN_MAT) {
        metal = 0.0; rough = FIN_MAT_RUGOSITE;
    } else if (fin == FIN_SATINE) {
        metal = 0.0; rough = FIN_SATINE_RUGOSITE;
    } else if (fin == FIN_CHROME) {
        // chrome teinté : réflectance 0,60 × teinte (15 % de la couleur choisie : au-delà, il se lit comme une peinture et non
        // comme un miroir) ; noir → chrome fumé (≈ 0,30). Métal pur (aucune part diffuse) : le reflet du ciel et du décor est
        // celui de la sonde d'environnement existante (scene.frag, RG-06), sans sonde le ciel analytique avec la chaussée sombre
        // (ANO-67) ; pas de vernis
        float force = max(albedo.r, max(albedo.g, albedo.b));
        albedo = FIN_CHROME_F0 * mix(vec3(1.0), teinteNormee(albedo), FIN_CHROME_TEINTE) * mix(0.5, 1.0, smoothstep(0.0, 0.2, force));
        metal = 1.0; rough = FIN_CHROME_RUGOSITE;
    } else if (fin == FIN_CAMELEON) {
        // pigment à interférence sur base sombre : la teinte tourne avec l'angle de vue ; couleur sans teinte (gris, blanc,
        // noir) : base violette (violet de face, vert-jaune en rasant)
        float chroma = max(albedo.r, max(albedo.g, albedo.b)) - min(albedo.r, min(albedo.g, albedo.b));
        vec3 c = mix(vec3(0.20, 0.03, 0.42), albedo, smoothstep(0.05, 0.2, chroma));
        // WFS-552 : couleur choisie de face, teinte opposée en rasant (interférence en couche mince)
        // WFS-552 : flop selon l'angle de vue autour de la voiture : les panneaux verticaux (flancs, boucliers) vus de biais virent
        // au bleu ; le dessus (capot, pavillon), vu en rasant depuis une caméra basse, garde la couleur de face (maquette 01)
        vec3 n = normalize(vNrm);
        float vertical = smoothstep(0.55, 0.85, length(n.xz));
        // avis de l'agent 3D (PR #421) : la skin (adhésif posé sur la peinture) ne change pas de teinte ; passage d'une teinte à
        // l'autre à luminosité gardée (le mélange direct de deux teintes opposées passait par un gris terne)
        float k = vertical * smoothstep(FIN_CAMELEON_DEBUT, FIN_CAMELEON_FIN, rasant) * (1.0 - skinCouverture);
        vec3 f = tournerTeinte(c, FIN_CAMELEON_TOUR), m = mix(c, f, k);
        float vm = mix(max(c.r, max(c.g, c.b)), max(f.r, max(f.g, f.b)), k);
        albedo = m * (vm / max(max(m.r, max(m.g, m.b)), 1e-4));
        // pigment à interférence sur base sombre, reflet coloré moins fort que le métallisé pur : 0,45 (skin : 0,10, film vinyle)
        metal = mix(0.45, 0.10, skinCouverture); rough = 0.20;
    } else if (fin == FIN_CANDY) {
        // vernis teinté transparent sur base argent : le chemin dans le vernis s'allonge en biais (Beer-Lambert) → plus saturé
        // et plus sombre de biais, lumineux de face
        vec3 t = teinteNormee(albedo);
        albedo = 0.9 * pow(max(t, vec3(1e-4)), vec3(mix(1.0, 2.8, smoothstep(0.0, 1.0, rasant)))) * mix(1.0, 0.10, rasant);
        metal = FIN_CANDY_METAL; rough = FIN_CANDY_RUGOSITE;
    }
}
// vernis et paillettes de la finition, à la place de vernisPeinture (brillant : vernisPeinture, aspect d'avant)
void vernisFinition(int fin, inout vec3 col, vec3 R, vec3 sun, float NoV, float NoH, float NoL, float aaKernel, float specK,
                    vec3 N, vec3 H, float ombre, vec3 albedo, vec3 f0) {
    if (fin == FIN_BRILLANT) { vernisPeinture(col, R, sun, NoV, NoH, NoL, aaKernel, specK); return; }
    // paillettes sous le vernis (métallisé, nacré doux, caméléon, base argent du candy), au soleil seulement
    float kP = fin == FIN_METALLISE ? 1.0 : fin == FIN_CANDY ? 0.8 : fin == FIN_CAMELEON ? 0.5 : fin == FIN_NACRE ? 0.3 : 0.0;
    if (kP > 0.0) {
        vec3 teinte = fin == FIN_METALLISE ? mix(vec3(1.0), teinteNormee(albedo), 0.3) : teinteNormee(albedo);
        col += min(teinte * paillettes(N, H, NoL) * kP * sun * ombre, vec3(SPEC_MAX * 0.5)) * specK;
    }
    float rV = fin == FIN_SATINE ? FIN_VERNIS_SATINE : FIN_VERNIS_BRILLANT;
    float kV = (fin == FIN_MAT || fin == FIN_CHROME) ? 0.0 : fin == FIN_SATINE ? 0.85 : 1.0;   // satiné : vernis moins réfléchissant
    vec3 cNuit = fin == FIN_CHROME ? vec3(0.0) : albedo;   // chrome : aucune lumière diffuse de la chaussée
    vernisCouche(col, R, sun, NoV, NoH, NoL, aaKernel, specK, rV, kV, cNuit);
}
// ---------------------------------------------------------------------------------------------------------------------------
// WFS-492 (épic E18) : skins de la voiture du joueur (src/render/vehicule_skin.h). texColor de la pièce peinte habillée = la
// texture d'habillage (EAC RG11) : R = couverture de la couleur A, G = couverture de la couleur B (par-dessus A). Dépliage par
// projection, en mètres du repère de la voiture (même cadre que vehicule_skin::atlas et tools/skins/generer.py) : flancs, dessus,
// avant, arrière, mêlés selon la normale lissée (poids |n|⁸ : passage court, sur des zones que le dessin laisse en peinture ou
// qu'il dessine de la même façon des deux côtés). Les motifs gardent leur taille réelle : rien n'est étiré par la forme.
const float SKIN_DX = 1.10, SKIN_DZ = 2.50, SKIN_H = 1.60;   // demi-largeur, demi-longueur, hauteur du cadre (m)
const float SKIN_T = 1024.0;
const vec4 SKIN_GAUCHE = vec4(0.0, 272.0, 0.0, 1.0) / vec4(SKIN_T, SKIN_T, 1.0, 1.0);   // lignes [v0, v1) de chaque zone
const vec4 SKIN_DROITE = vec4(280.0, 552.0, 0.0, 1.0) / vec4(SKIN_T, SKIN_T, 1.0, 1.0);
const vec4 SKIN_DESSUS = vec4(560.0, 864.0, 0.0, 1.0) / vec4(SKIN_T, SKIN_T, 1.0, 1.0);
const vec4 SKIN_FACES = vec4(872.0, 1024.0, 0.0, 1.0) / vec4(SKIN_T, SKIN_T, 1.0, 1.0);
// couleurs A et B de chaque skin (codes sRGB 0..1 ; 0 = aucune) : Rallye = blanc de compétition, anthracite (dessin original, RG-05) ;
// WFS-493 : Drift Tokyo = vermillon, noir ; Néon nuit = cyan, magenta ; Camouflage = blanc cassé, noir (posé à 72 % : le gris du fond)
// (mêmes valeurs que COULEURS de tools/skins/generer.py)
const vec3 SKIN_COULEURS[12] = vec3[12](vec3(0.0), vec3(0.0),
    vec3(0.91, 0.91, 0.89), vec3(0.10, 0.11, 0.125),   // 1 Rallye
    vec3(0.93, 0.30, 0.10), vec3(0.06, 0.06, 0.07),     // 2 Drift Tokyo
    vec3(0.0, 0.90, 1.0), vec3(1.0, 0.12, 0.85),        // 3 Néon nuit
    vec3(0.85, 0.86, 0.84), vec3(0.09, 0.09, 0.10),     // 4 Camouflage
    vec3(0.53, 0.81, 0.93), vec3(0.93, 0.93, 0.92));    // 5 Bleu ciel (WFS-552)
// WFS-493 (RG-03) : Néon nuit : les filets émettent un peu de lumière la nuit seulement (F.misc.y), comme un adhésif lumineux :
// luminance ≤ celle d'un feu arrière de position (E_POSITION = 1,6 × verre rouge, renderer.cpp : ≈ 0,36) : cyan 0,5 × 0,64 = 0,32,
// magenta 0,5 × 0,27 = 0,14 ; aucune lumière projetée, aucun halo (seul le pixel du filet brille). Lu par scene.frag (accroche).
const int SKIN_NEON = 3;
const float SKIN_NEON_E = 0.5;
vec3 skinEmission = vec3(0.0);
// WFS-495 : habillage cuit (skin éventuelle + autocollants, src/render/vehicule_autocollants.h) : texture RGBA, RGB = couleur en
// codes sRGB, A = couverture (vrais adhésifs : ils suivent la carrosserie par la même projection, sous la finition et le vernis)
const int SKIN_CUIT = 6;   // WFS-552 : 5 → 6 (Bleu ciel = 5)
// lecture d'une zone : (s, t) ∈ [0, 1]² dans la zone, bornés d'un demi-texel (pas de fuite vers la zone voisine) ; gradients donnés
vec4 skinLire4(vec4 zone, vec2 st, vec2 gx, vec2 gy) {
    float hv = zone.y - zone.x, demi = 0.5 / SKIN_T;
    vec2 uv = vec2(clamp(st.x, demi, 1.0 - demi), zone.x + clamp(st.y * hv, demi, hv - demi));
    return textureGrad(texColor, uv, gx * vec2(1.0, hv), gy * vec2(1.0, hv));
}
vec2 skinLire(vec4 zone, vec2 st, vec2 gx, vec2 gy) { return skinLire4(zone, st, gx, gy).rg; }
// habillage cuit : couverture et couleur (linéaire, prémultipliée) d'une projection
vec4 cuitLire(vec4 zone, vec2 st, vec2 gx, vec2 gy) {
    vec4 c = skinLire4(zone, st, gx, gy);
    return vec4(pow(c.rgb, vec3(2.2)) * c.a, c.a);   // sRGB → linéaire (comme hexColor), puis prémultiplié
}
vec3 habillageCuit(vec3 peinture) {   // mêmes projections et mêmes poids que habillage() ci-dessous
    vec3 q = positionCarrosserie();
    vec3 dqx = dFdx(q), dqy = dFdy(q);
    vec3 n = normalize(transpose(mat3(pc.model)) * vNrm);
    vec3 w = pow(abs(n), vec3(8.0)); w /= max(w.x + w.y + w.z, 1e-6);
    float sz = 0.5 / SKIN_DZ, sx = 0.5 / SKIN_DX, sy = 1.0 / SKIN_H;
    vec4 flanc = n.x < 0.0
        ? cuitLire(SKIN_GAUCHE, vec2((q.z + SKIN_DZ) * sz, (SKIN_H - q.y) * sy), vec2(dqx.z * sz, -dqx.y * sy), vec2(dqy.z * sz, -dqy.y * sy))
        : cuitLire(SKIN_DROITE, vec2((SKIN_DZ - q.z) * sz, (SKIN_H - q.y) * sy), vec2(-dqx.z * sz, -dqx.y * sy), vec2(-dqy.z * sz, -dqy.y * sy));
    vec4 dessus = cuitLire(SKIN_DESSUS, vec2((q.z + SKIN_DZ) * sz, (q.x + SKIN_DX) * sx), vec2(dqx.z * sz, dqx.x * sx), vec2(dqy.z * sz, dqy.x * sx));
    float sf = 0.25 / SKIN_DX;
    vec4 face = n.z < 0.0
        ? cuitLire(SKIN_FACES, vec2((SKIN_DX - q.x) * sf, (SKIN_H - q.y) * sy), vec2(-dqx.x * sf, -dqx.y * sy), vec2(-dqy.x * sf, -dqy.y * sy))
        : cuitLire(SKIN_FACES, vec2(0.5 + (q.x + SKIN_DX) * sf, (SKIN_H - q.y) * sy), vec2(dqx.x * sf, -dqx.y * sy), vec2(dqy.x * sf, -dqy.y * sy));
    vec4 c = flanc * w.x + dessus * w.y + face * w.z;
    skinCouverture = clamp(c.a, 0.0, 1.0);   // WFS-552
    return peinture * (1.0 - c.a) + c.rgb;
}
vec3 habillage(vec3 peinture, int skin) {
    if (skin == SKIN_CUIT) return habillageCuit(peinture);   // WFS-495
    vec3 q = positionCarrosserie();                       // m, repère de la voiture
    vec3 dqx = dFdx(q), dqy = dFdy(q);
    vec3 n = normalize(transpose(mat3(pc.model)) * vNrm);  // normale lissée du maillage, repère de la voiture
    vec3 w = pow(abs(n), vec3(8.0)); w /= max(w.x + w.y + w.z, 1e-6);
    // flancs : s le long de la voiture (vu de dehors), t de haut en bas
    float sz = 0.5 / SKIN_DZ, sx = 0.5 / SKIN_DX, sy = 1.0 / SKIN_H;
    vec2 flanc = n.x < 0.0
        ? skinLire(SKIN_GAUCHE, vec2((q.z + SKIN_DZ) * sz, (SKIN_H - q.y) * sy), vec2(dqx.z * sz, -dqx.y * sy), vec2(dqy.z * sz, -dqy.y * sy))
        : skinLire(SKIN_DROITE, vec2((SKIN_DZ - q.z) * sz, (SKIN_H - q.y) * sy), vec2(-dqx.z * sz, -dqx.y * sy), vec2(-dqy.z * sz, -dqy.y * sy));
    // dessus : s de l'avant à l'arrière, t de gauche à droite (dessous de la caisse : même projection, jamais vu)
    vec2 dessus = skinLire(SKIN_DESSUS, vec2((q.z + SKIN_DZ) * sz, (q.x + SKIN_DX) * sx), vec2(dqx.z * sz, dqx.x * sx), vec2(dqy.z * sz, dqy.x * sx));
    // avant (z < 0, vu de face : droite de la voiture à gauche de l'image) et arrière (vu de dos), chacun sur une demi-largeur
    float sf = 0.25 / SKIN_DX;
    vec2 face = n.z < 0.0
        ? skinLire(SKIN_FACES, vec2((SKIN_DX - q.x) * sf, (SKIN_H - q.y) * sy), vec2(-dqx.x * sf, -dqx.y * sy), vec2(-dqy.x * sf, -dqy.y * sy))
        : skinLire(SKIN_FACES, vec2(0.5 + (q.x + SKIN_DX) * sf, (SKIN_H - q.y) * sy), vec2(dqx.x * sf, -dqx.y * sy), vec2(dqy.x * sf, -dqy.y * sy));
    vec2 c = flanc * w.x + dessus * w.y + face * w.z;
    vec3 a = pow(SKIN_COULEURS[skin * 2], vec3(2.2)), b = pow(SKIN_COULEURS[skin * 2 + 1], vec3(2.2));   // sRGB → linéaire (comme hexColor)
    if (skin == SKIN_NEON) skinEmission = (a * c.r * (1.0 - c.g) + b * c.g) * (SKIN_NEON_E * F.misc.y);   // WFS-493 (RG-03)
    skinCouverture = clamp(c.r + c.g, 0.0, 1.0);   // WFS-552
    return mix(mix(peinture, a, c.r), b, c.g);
}
// vitres (F_GLASS)
// WFS-601 (agent evol) : le reflet vient de l'environnement de la pièce (env : sonde IBL de la course, sinon ciel, comme la
// peinture) au lieu du seul ciel analytique, et il s'AJOUTE à ce qu'on voit au travers : avant, il était multiplié par l'opacité
// (mélange alpha), si bien qu'une lunette vue de dessus (Fresnel ≈ 5 %) ne renvoyait presque rien et passait pour un trou ouvert
// (ANO-319). Division par alpha : après le mélange (alpha × col), le reflet garde sa pleine valeur (verre réel : reflet + transmis).
void vitre(inout vec3 col, inout float alpha, vec3 albedo, vec3 skyAmb, vec3 env, vec3 sun, float NoV, float NoH, float NoL) {
    float Fg = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
    alpha = clamp(0.55 + Fg, 0.0, 1.0);
    col = albedo * 0.08 * skyAmb + min(env * Fg + D_GGX(NoH, 0.0004) * 0.25 * sun * NoL, vec3(SPEC_MAX)) / alpha;   // WFS-100 RG-02
}
// WFS-134 (RG-07, ANO-60) : fantôme du record ; bloc F_FANTOME de main
vec4 fantome(vec3 col, float alpha) {
    const vec3 CYAN = vec3(0.0, 0.7835, 1.0);   // #00E5FF en linéaire
    col = mix(col, CYAN * max(dot(col, vec3(0.2126, 0.7152, 0.0722)), 0.05) * 2.0, 0.3) + CYAN * 0.06;
    return vec4(col, clamp(alpha, 0.0, 1.0) * 0.45);
}
