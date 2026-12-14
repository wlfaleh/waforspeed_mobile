// WaForSpeed — évol : petit tableau des « Mesures en course » (réglage d'Affichage, qualite::mesuresAffichees).
// Demande de l'utilisateur (2026-12-14) : que la prochaine capture prise EN PLEINE COURSE dise exactement ce qui coûte sur le
// téléphone (la ligne des Réglages ne se lit qu'en pause, où tout tombe à 0). Lignes, de haut en bas :
//   1. images/s mesurées sur 0,5 s, durée moyenne d'une image, temps processeur (mise à jour + enregistrement, sans l'attente du GPU),
//      attente du GPU, cadence visée (60 ou 30) ;
//   2. temps GPU par passe (horodatages Vulkan, lissés) : ombre du soleil, reflet de la route mouillée, scène (opaques + transparents,
//      une seule passe : un GPU à tuiles ne sait pas les séparer), bloom + halo, passe finale + interface, total ;
//   3. définition réelle : swapchain (et fenêtre), scène dessinée, MSAA, format de la scène, qualité, chauffe ;
//   4. appels de dessin, triangles, mémoire graphique (textures, maillages, cibles) ;
//   5. 20 dernières secondes : médiane, 95 %, 99 %, images > 33 ms et > 50 ms ;
//   6. dernier à-coup (> 50 ms) : durée, il y a combien de secondes, temps processeur et GPU de cette image, et ce qui a été créé
//      pendant cette image (maillages, matériaux, pipelines, Mo envoyés à la carte graphique) : la cause se lit sur la capture ;
//   7. appareil et pilote (une fois connus).
// Coût : une dizaine de lignes de texte par image (aucune allocation dans le chemin des mesures, chaînes refaites 2 fois par seconde).
// Affiché seulement sur l'appareil (jamais dans les captures du banc, sauf WFS_MESURES=1).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../core/memoire.h"
#include "../core/platform.h"
#include "../core/system.h"
#include "../game/course_system.h"
#include "../platform/chauffe.h"
#include "../render/diagnostic_perf.h"
#include "../render/memoire_gpu.h"
#include "../render/qualite_auto.h"
#include "../render/renderer.h"
#include "../render/vk.h"
#include "ecrans/reglages.h"
#include "text.h"

namespace wfs {
namespace {

std::string virgule1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); for (char* p = b; *p; p++) if (*p == '.') *p = ','; return b; }

class MesuresCourse : public System {
public:
    const char* name() const override { return "mesures en course"; }

    void init(Renderer& r, const GameView&) override {
        r_ = &r;
        const char* e = std::getenv("WFS_MESURES");
        actif_ = !r.vk().offscreen || (e && e[0] == '1');
    }

    void render(Renderer& r, const GameView& g) override {
        if (!actif_) return;
        const double t = nowSeconds();
        const double dt = dernier_ < 0 ? 0 : t - dernier_;
        dernier_ = t;
        const bool course = g.ecran == Ecran::Course && !g.sceneDediee;
        // créations depuis l'image précédente (ce qui peut faire un à-coup : maillage construit, pipeline, envoi de texture)
        const uint64_t mai = r.creationsMaillages(), mat = r.creationsMateriaux();
        const uint32_t pip = r.pipelinesCrees();
        const int64_t oct = memoire::compteurs().octetsGpu.load();
        if (course && dt > 0.05 && dt < 2.0) {
            pic_.ms = dt * 1000; pic_.t = t; pic_.n++;
            pic_.cpu = qualite::cpuImageMs; pic_.gpu = r.gpuPasses().dernierTotal;
            pic_.maillages = (int)(mai - maiPrec_); pic_.materiaux = (int)(mat - matPrec_); pic_.pipelines = (int)(pip - pipPrec_);
            pic_.mo = (oct - octPrec_) / (1024.0 * 1024.0);
        }
        maiPrec_ = mai; matPrec_ = mat; pipPrec_ = pip; octPrec_ = oct;
        if (dt > 0 && dt < 1) { cumul_ += dt; images_++; cpuCumul_ += std::max(0.f, qualite::cpuImageMs); attCumul_ += r.attenteSeuleMs(); }
        if (cumul_ >= 0.5) { ips_ = images_ / cumul_; msImage_ = cumul_ * 1000 / images_; cpu_ = cpuCumul_ / images_; attente_ = attCumul_ / images_; cumul_ = 0; images_ = 0; cpuCumul_ = attCumul_ = 0; refaire_ = true; }
    }

    void drawUi(Renderer& r, const GameView& g) override {
        if (!actif_ || !qualite::mesuresAffichees || !ui::fontReady()) return;
        if (g.ecran != Ecran::Course || g.sceneDediee) return;
        if (refaire_ || lignes_.empty()) { refaire_ = false; composer(r); }
        const float u = g.uiHeight / 100.f, px = 2.05f * u, pas = 2.6f * u;
        const float x = g.marges.gauche + 1.2f * u, y = g.marges.haut + 15.5f * u;
        float w = 0;
        for (const std::string& l : lignes_) w = std::max(w, ui::width(px, l));
        r.uiRect(x - 0.6f * u, y - 0.5f * u, w + 1.2f * u, pas * (float)lignes_.size() + 0.6f * u, {0.f, 0.f, 0.f, 0.55f});
        for (size_t i = 0; i < lignes_.size(); i++)
            ui::text(r, x, y + pas * (float)i, px, lignes_[i], i == 5 && pic_.n ? vec4{1.f, 0.72f, 0.35f, 1.f} : vec4{0.92f, 0.95f, 0.98f, 1.f}, ui::GAUCHE, 0.f, false);
    }

private:
    void composer(Renderer& r) {
        lignes_.clear();
        const VkCtx& vk = r.vk();
        char b[320];
        std::snprintf(b, sizeof b, "%s img/s · image %s ms · CPU %s ms · attente GPU %s ms · cadence %d", virgule1(ips_).c_str(), virgule1(msImage_).c_str(),
                      qualite::cpuImageMs < 0 ? "?" : virgule1(cpu_).c_str(), virgule1(attente_).c_str(), qualite::cadenceCourse);
        lignes_.push_back(b);
        const Renderer::GpuPasses& p = r.gpuPasses();
        if (p.mesuree)
            std::snprintf(b, sizeof b, "GPU ms : ombre %s · reflet %s · scène %s · bloom %s · finale+UI %s · total %s", virgule1(p.ombre).c_str(), virgule1(p.reflet).c_str(),
                          virgule1(p.sceneSeule).c_str(), virgule1(p.bloom).c_str(), virgule1(p.post).c_str(), virgule1(p.total).c_str());
        else std::snprintf(b, sizeof b, "GPU : horodatages non disponibles sur ce pilote");
        lignes_.push_back(b);
        const float ech = vk.renderScale * r.echelleDynamiqueActuelle();
        const uint32_t sw = vk.swapExtent.width, sh = vk.swapExtent.height, fw = vk.fenetre.width ? vk.fenetre.width : sw, fh = vk.fenetre.height ? vk.fenetre.height : sh;
        const bool rot = fw < fh;   // orientation native (portrait) : affichée en paysage
        const int q = ecrans::reglages().qualite;
        std::snprintf(b, sizeof b, "écran %ux%u (fenêtre %ux%u) · scène %.0f %% de la fenêtre · MSAA ×%d · %s · %s · chauffe %d", rot ? sh : sw, rot ? sw : sh, rot ? fh : fw, rot ? fw : fh,
                      ech * 100, (int)vk.msaa, r.formatScene() == VK_FORMAT_B10G11R11_UFLOAT_PACK32 ? "R11G11B10" : "RGBA16F",
                      q == 0 ? "Basse" : q == 1 ? "Moyenne" : "Haute", chauffeNiveau());
        lignes_.push_back(b);
        const Renderer::ComptesImage& c = r.comptesImage();
        uint32_t ap = 0, tr = 0;
        for (int i = 0; i < Renderer::FAM_N; i++) { ap += c.appels[i]; tr += c.triangles[i]; }
        std::snprintf(b, sizeof b, "%u appels · %u k triangles · mémoire GPU %.0f Mo (textures %.0f, maillages %.0f, cibles %.0f)", ap, tr / 1000, memoire::gpuMo(),
                      memoire_gpu::mo(memoire_gpu::TEXTURES), memoire_gpu::mo(memoire_gpu::MAILLAGES), memoire_gpu::mo(memoire_gpu::CIBLES));
        lignes_.push_back(b);
        const std::string m = qualite::ligneMesure();
        lignes_.push_back(m.empty() ? "20 s : pas encore de mesure (en course seulement)" : m);
        if (pic_.n)
            std::snprintf(b, sizeof b, "à-coups > 50 ms : %d · dernier %.0f ms il y a %.0f s (CPU %s, GPU %s) · créés : %d maillages, %d matériaux, %d pipelines, %s Mo", pic_.n, pic_.ms,
                          nowSeconds() - pic_.t, virgule1(pic_.cpu).c_str(), virgule1(pic_.gpu).c_str(), pic_.maillages, pic_.materiaux, pic_.pipelines, virgule1(pic_.mo).c_str());
        else std::snprintf(b, sizeof b, "à-coups > 50 ms : aucun");
        lignes_.push_back(b);
        lignes_.push_back("mém. " + memoire_gpu::texte());   // détail par format (textures RGBA8 non compressées ?)
        lignes_.push_back(diag::texteAppareil(vk));
    }

    struct Pic { double ms = 0, t = 0, cpu = 0, gpu = 0, mo = 0; int maillages = 0, materiaux = 0, pipelines = 0, n = 0; };
    Renderer* r_ = nullptr;
    bool actif_ = false, refaire_ = true;
    double dernier_ = -1, cumul_ = 0, cpuCumul_ = 0, attCumul_ = 0;
    int images_ = 0;
    double ips_ = 0, msImage_ = 0, cpu_ = 0, attente_ = 0;
    uint64_t maiPrec_ = 0, matPrec_ = 0; uint32_t pipPrec_ = 0; int64_t octPrec_ = 0;
    Pic pic_;
    std::vector<std::string> lignes_;
};
WFS_SYSTEM(MesuresCourse, 498)   // interface (400-499) : par-dessus le HUD, sous rien d'autre

} // namespace
} // namespace wfs
