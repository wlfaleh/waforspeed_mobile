// WaForSpeed — Évol, WFS-601 (ANO-319) : coffre moquetté sous la lunette arrière de la GT5 (id « mustang », Corvette C7, CC BY).
// Constat (captures du banc evol-voiture, vidéo de l'utilisateur du 2026-11-23) : le modèle d'origine n'a rien sous le hayon vitré :
// à travers la lunette on voyait jusqu'au soubassement (85 cm de vide sous le verre), les faces internes grises des panneaux de
// carrosserie formant un « trou noir » à bords gris, comme si la lunette manquait. Une vraie C7 coupé a sous ce hayon un coffre
// en bac moquetté noir (fond plat, parois remontées, angles arrondis).
// Ce script ajoute ce bac au .wfm (un matériau « moquette » et un maillage, à la fin : les rangs des matériaux et des maillages
// existants ne changent pas, ni les correctifs qui les désignent, ni le .pt2) et ses indices à chaque niveau du .lod (même bac
// à tous les niveaux : 202 triangles). Mesures relevées sur le maillage :
//   - hayon vitré (matériau 8) : de z 0,80 à 1,90 m, y 0,93 à 1,20 m ; pont arrière peint (matériau 27) à y ≥ 0,95 m pour |x| ≤ 0,75 ;
//   - fond du bac à y 0,50 m (environ 30 cm sous le pont, ordre de grandeur d'un coffre de C7 : 425 l annoncés avec le toit rangé) ;
//   - largeur : 2 × 0,58 m à l'avant (derrière les sièges) → 2 × 0,40 m à l'arrière ; parois jusqu'à y 0,88 m (sous le pont et les
//     passages de roue : pneus à |x| ≥ 0,62 m) ; cloison avant basse (y 0,72 m) pour ne pas cacher l'habitacle ; angles arrondis
//     (rayon 6 cm) entre fond et parois.
// Moquette : albédo linéaire 0,035 (moquette noire, environ 20 % en sRGB), rugosité 0,95, sans métal, double face. Rejouable : un modèle déjà équipé n'est
// plus modifié. usage (depuis tools/) : node coffre_voitures.mjs ; WFS_RACINE=<dossier> : essai sur une copie.
import fs from 'fs';

const RACINE = process.env.WFS_RACINE ? new URL(`file://${process.env.WFS_RACINE.replace(/\/?$/, '/')}`) : new URL('../', import.meta.url);
const VOITURES = {
  mustang: { z0: 0.85, z1: 1.85, demiLargeur0: 0.58, demiLargeur1: 0.40, fond: 0.50, haut: 0.88, hautAvant: 0.72, rayon: 0.06 },
};
const MOQUETTE = { couleur: [0.035, 0.035, 0.038, 1], metal: 0, rugosite: 0.95, drapeaux: 16 };

// ---- lecture / écriture du .wfm (mêmes fonctions que tools/vitres_voitures.mjs)
function lire(chemin) {
  const b = fs.readFileSync(chemin);
  let o = 4;
  const u32 = () => { const x = b.readUInt32LE(o); o += 4; return x; };
  const f = { version: u32() };
  const nT = u32(), nM = u32(), nMe = u32();
  f.boite = Array.from({ length: 6 }, (_, i) => b.readFloatLE(o + 4 * i)); o += 24;
  f.textures = []; for (let t = 0; t < nT; t++) { const n = u32(); f.textures.push(b.subarray(o, o + n)); o += n; }
  f.mats = []; for (let i = 0; i < nM; i++) { f.mats.push(Buffer.from(b.subarray(o, o + 56))); o += 56; }
  f.maillages = [];
  for (let k = 0; k < nMe; k++) {
    const mat = u32(), nv = u32(), ni = u32();
    const v = new Float32Array(b.buffer.slice(b.byteOffset + o, b.byteOffset + o + nv * 32)); o += nv * 32;
    const ix = new Uint32Array(b.buffer.slice(b.byteOffset + o, b.byteOffset + o + ni * 4)); o += ni * 4;
    f.maillages.push({ mat, v, ix });
  }
  f.tan = null;
  if (f.version >= 2 && b.toString('latin1', o, o + 4) === 'TAN1') {
    o += 4; f.tan = [];
    for (const m of f.maillages) { const n = m.v.length / 8; f.tan.push(b.subarray(o, o + n * 4)); o += n * 4; }
  }
  if (o !== b.length) throw new Error(`${chemin} : ${b.length - o} octets inattendus en fin de fichier`);
  return f;
}
function ecrire(chemin, f) {
  const parts = [], u32 = (...a) => parts.push(Buffer.from(new Uint32Array(a).buffer));
  parts.push(Buffer.from('WFM1')); u32(f.version, f.textures.length, f.mats.length, f.maillages.length);
  parts.push(Buffer.from(new Float32Array(f.boite).buffer));
  for (const t of f.textures) { u32(t.length); parts.push(t); }
  for (const m of f.mats) parts.push(m);
  for (const m of f.maillages) { u32(m.mat, m.v.length / 8, m.ix.length); parts.push(Buffer.from(m.v.buffer)); parts.push(Buffer.from(m.ix.buffer)); }
  if (f.tan) { parts.push(Buffer.from('TAN1')); for (const t of f.tan) parts.push(t); }
  fs.writeFileSync(chemin, Buffer.concat(parts));
}
// matériau (56 octets) : couleur 0-3, métal 4, rugosité 5, émissif 6-8, coupure 9 (flottants), textures 10-12 (entiers), drapeaux 13
function materiau({ couleur, metal, rugosite, drapeaux }) {
  const M = Buffer.alloc(56);
  couleur.forEach((x, i) => M.writeFloatLE(x, 4 * i));
  M.writeFloatLE(metal, 16); M.writeFloatLE(rugosite, 20); M.writeFloatLE(0.5, 36);
  M.writeInt32LE(-1, 40); M.writeInt32LE(-1, 44); M.writeInt32LE(-1, 48); M.writeUInt32LE(drapeaux, 52);
  return M;
}

// ---- le bac : profil en travers (paroi gauche, arrondi, fond, arrondi, paroi droite) tiré le long de z, puis cloisons avant / arrière
function bac(c) {
  const v = [], t = [], ix = [];
  const sommet = (p, n, tg) => { v.push(p[0], p[1], p[2], n[0], n[1], n[2], p[0], p[2]); t.push(...tg); return v.length / 8 - 1; };
  const RANGS = 11, ARC = 3;   // rangs le long de z ; segments de chaque arrondi
  // profil à la demi-largeur W : points (x, y) et normales intérieures (nx, ny), de gauche à droite
  const profil = (W, haut) => {
    const P = [];
    P.push([[-W, haut], [1, 0]]);
    for (let a = 0; a <= ARC; a++) {   // arrondi gauche : de la paroi (normale +x) au fond (normale +y)
      const th = (Math.PI / 2) * a / ARC;
      P.push([[-W + c.rayon - c.rayon * Math.cos(th), c.fond + c.rayon - c.rayon * Math.sin(th)], [Math.cos(th), Math.sin(th)]]);
    }
    for (let a = ARC; a >= 0; a--) {   // arrondi droit
      const th = (Math.PI / 2) * a / ARC;
      P.push([[W - c.rayon + c.rayon * Math.cos(th), c.fond + c.rayon - c.rayon * Math.sin(th)], [-Math.cos(th), Math.sin(th)]]);
    }
    P.push([[W, haut], [-1, 0]]);
    return P;
  };
  const W = (z) => c.demiLargeur0 + (c.demiLargeur1 - c.demiLargeur0) * (z - c.z0) / (c.z1 - c.z0);
  const nP = profil(1, 1).length;
  const tangX = [127, 0, 0, 127];
  for (let r = 0; r < RANGS; r++) {
    const z = c.z0 + (c.z1 - c.z0) * r / (RANGS - 1);
    for (const [p, n] of profil(W(z), c.haut)) sommet([p[0], p[1], z], [n[0], n[1], 0], tangX);
  }
  for (let r = 0; r + 1 < RANGS; r++)
    for (let k = 0; k + 1 < nP; k++) {
      const a = r * nP + k, b = a + 1, d = a + nP, e = d + 1;
      ix.push(a, d, b, b, d, e);   // face vers l'intérieur du bac (fond : normale +y)
    }
  // cloisons : avant (normale +z, vers l'arrière de la voiture), basse ; arrière (normale −z)
  const cloison = (z, haut, nz) => {
    const P = profil(W(z), haut).map(([p]) => [p[0], Math.min(p[1], haut)]);
    const centre = sommet([0, (c.fond + haut) / 2, z], [0, 0, nz], tangX);
    const bord = P.map((p) => sommet([p[0], p[1], z], [0, 0, nz], tangX));
    bord.push(sommet([0, haut, z], [0, 0, nz], tangX));   // haut de la cloison (fermeture du contour)
    for (let k = 0; k < bord.length; k++) {
      const a = bord[k], b = bord[(k + 1) % bord.length];
      if (nz > 0) ix.push(centre, a, b); else ix.push(centre, b, a);
    }
  };
  cloison(c.z0, c.hautAvant, 1);
  cloison(c.z1, c.haut, -1);
  return { v: new Float32Array(v), ix: new Uint32Array(ix), tan: Buffer.from(Int8Array.from(t).buffer) };
}

// ---- .lod (format WFL2 de tools/alleger_voiture.mjs) : indices du nouveau maillage ajoutés à la fin de chaque niveau
function lodAvecBac(chemin, nAvant, ix) {
  const b = fs.readFileSync(chemin);
  if (b.toString('latin1', 0, 4) !== 'WFL2') throw new Error(`${chemin} : WFL2 attendu`);
  const nM = b.readUInt32LE(4), nN = b.readUInt32LE(8);
  if (nM !== nAvant) throw new Error(`${chemin} : ${nM} maillages, ${nAvant} attendus`);
  let o = 12; const parts = [b.subarray(0, 4), Buffer.from(new Uint32Array([nM + 1, nN]).buffer)];
  const bloc = Buffer.alloc(8 + ix.length * 2 + ((ix.length * 2) % 4));
  bloc.writeUInt32LE(ix.length, 0); bloc.writeUInt32LE(2, 4); ix.forEach((i, k) => bloc.writeUInt16LE(i, 8 + 2 * k));
  for (let n = 0; n < nN; n++) {
    const debut = o;
    for (let m = 0; m < nM; m++) { const ni = b.readUInt32LE(o), oct = b.readUInt32LE(o + 4); o += 8 + ni * oct; o += (4 - (ni * oct) % 4) % 4; }
    parts.push(b.subarray(debut, o), bloc);
  }
  if (o !== b.length) throw new Error(`${chemin} : ${b.length - o} octets inattendus`);
  return Buffer.concat(parts);
}

for (const [id, c] of Object.entries(VOITURES)) {
  const wfm = new URL(`assets/cars/${id}.wfm`, RACINE), lod = new URL(`assets/cars/${id}.lod`, RACINE);
  const f = lire(wfm);
  const M = materiau(MOQUETTE);
  if (f.mats.length && f.mats[f.mats.length - 1].equals(M) && f.maillages.some((m) => m.mat === f.mats.length - 1)) { console.log(`${id} : coffre déjà en place (rien à écrire)`); continue; }
  const nAvant = f.maillages.length;
  const B = bac(c);
  f.mats.push(M);
  f.maillages.push({ mat: f.mats.length - 1, v: B.v, ix: B.ix });
  if (f.tan) f.tan.push(B.tan);
  const nouveauLod = fs.existsSync(lod) ? lodAvecBac(lod, nAvant, B.ix) : null;
  ecrire(wfm, f);
  if (nouveauLod) fs.writeFileSync(lod, nouveauLod);
  console.log(`${id} : coffre moquetté ajouté (matériau ${f.mats.length - 1}, maillage ${f.maillages.length - 1}, ${B.v.length / 8} sommets, ${B.ix.length / 3} triangles)${nouveauLod ? ', .lod complété' : ''}`);
}
