#include "labreference.h"

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/Config.h"
#include "jahshaka/engine/GiStatus.h"
#include "jahshaka/engine/Overlay.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Published.h"
#include "jahshaka/engine/Reference.h"
#include "src/referee/displaycode.h"
#include "src/referee/referencelaw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

using namespace jahshaka::engine;

namespace lab {

namespace {

constexpr size_t kTerms = size_t(ReferenceTerm::Count);

/// A stored take as the file holds it (labreference.h THE FILE).
struct Take {
    std::string key;
    unsigned width = 0, height = 0, cameras = 1, batches = 0, samples = 0;
    uint32_t seed = 1;
    double target = 0.0, converged = 0.0;
    unsigned long long counts[4] = { 0, 0, 0, 0 };
    std::vector<uint8_t> pure;
    std::vector<double> mean[kTerms], se[kTerms], even[kTerms];
    std::vector<double> hits;   ///< the expected BRDF lamp hits a pixel (ReferenceAnswer::lampHits)
    ReferenceEnvironment env;   ///< the driver and the card it was traced on
};

constexpr int kJrefVersion = 3;

std::string takePath(const ReferenceContext &ctx, const std::string &file)
{
    return !file.empty() && file[0] == '/' ? file : ctx.dir + "/" + file + ".jref";
}

ReferenceOutcome refused(const std::string &why)
{
    ReferenceOutcome o;
    o.refused = true;
    o.why = why;
    o.laws = false;
    std::printf("LAB REFUSED reference: %s\n", why.c_str());
    std::fflush(stdout);
    return o;
}

std::string refusalNames(const ReferenceAnswer &a)
{
    std::string s;
    for (const ReferenceRefused &r : a.refusals) s += std::string(s.empty() ? "" : ", ") + referenceRefusalName(r.what);
    return s;
}

/// The question of the view's whole picture (its camera, its clear colour), at the context's size; false (why) when the
/// view gives no camera.
bool viewQuestion(const ReferenceContext &ctx, unsigned width, unsigned height, ReferenceQuestion &q, std::string &why)
{
    q = ReferenceQuestion();
    q.width = width;
    q.height = height;
    if (!ctx.view->referenceCamera(q.camera[0])) {
        why = "the view's camera: " + ctx.engine->lastError();
        return false;
    }
    const Colour bg = ctx.view->pushedBackground();
    q.background[0] = bg.r;
    q.background[1] = bg.g;
    q.background[2] = bg.b;
    return true;
}

/// THE KEY of an answer's parts, by the one law's framing (referencelaw.h referenceKey); "" (why) when it has none.
std::string keyOf(const ReferenceAnswer &a, std::string &why)
{
    if (!a.refusals.empty()) { why = "the scene is refused: " + refusalNames(a); return std::string(); }
    if (!a.keyWhy.empty()) { why = a.keyWhy; return std::string(); }
    std::vector<enginetest::RefKeyPart> parts;
    for (const ReferenceKeyPart &p : a.keyParts) parts.push_back({ p.name, p.bytes });
    const std::string key = enginetest::referenceKey(parts);
    if (key.empty()) why = "the engine's key parts are not the law's (a part missing, extra or out of order)";
    return key;
}

bool writeTake(const std::string &path, const Take &t)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << "jref " << kJrefVersion << "\nkey " << t.key << "\nsize " << t.width << ' ' << t.height << "\ncameras " << t.cameras << "\nbatches "
      << t.batches << "\nsamples " << t.samples << "\nseed " << t.seed << "\ntarget " << t.target << "\nconverged "
      << t.converged << "\ncounts " << t.counts[0] << ' ' << t.counts[1] << ' ' << t.counts[2] << ' ' << t.counts[3]
      << "\ndriver " << t.env.driver << "\ngpu " << t.env.gpu << "\nend\n";
    f.write(reinterpret_cast<const char *>(t.pure.data()), std::streamsize(t.pure.size()));
    for (size_t k = 0; k < kTerms; ++k)
        for (const std::vector<double> *v : { &t.mean[k], &t.se[k], &t.even[k] })
            f.write(reinterpret_cast<const char *>(v->data()), std::streamsize(v->size() * sizeof(double)));
    f.write(reinterpret_cast<const char *>(t.hits.data()), std::streamsize(t.hits.size() * sizeof(double)));
    return bool(f);
}

bool readTake(const std::string &path, Take &t, std::string &why)
{
    std::ifstream f(path, std::ios::binary);
    if (!f) { why = "no take " + path; return false; }
    std::string line;
    bool magic = false, ended = false;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string w;
        in >> w;
        if (w == "jref") { int v = 0; in >> v; magic = v == kJrefVersion; }
        else if (w == "key") in >> t.key;
        else if (w == "size") in >> t.width >> t.height;
        else if (w == "cameras") in >> t.cameras;
        else if (w == "batches") in >> t.batches;
        else if (w == "samples") in >> t.samples;
        else if (w == "seed") in >> t.seed;
        else if (w == "target") in >> t.target;
        else if (w == "converged") in >> t.converged;
        else if (w == "counts") in >> t.counts[0] >> t.counts[1] >> t.counts[2] >> t.counts[3];
        else if (w == "driver" || w == "gpu") {   // the rest of the line (a card's ids hold spaces)
            std::string v;
            std::getline(in >> std::ws, v);
            (w == "driver" ? t.env.driver : t.env.gpu) = v;
        } else if (w == "end") { ended = true; break; }
    }
    const size_t pixels = size_t(t.width) * t.height * t.cameras;
    if (!magic || !ended || !pixels || t.env.driver.empty() || t.env.gpu.empty()) {
        why = path + " is not a jref " + std::to_string(kJrefVersion) + " take (another version is taken again, never read)";
        return false;
    }
    t.pure.resize(pixels);
    f.read(reinterpret_cast<char *>(t.pure.data()), std::streamsize(pixels));
    for (size_t k = 0; k < kTerms; ++k)
        for (std::vector<double> *v : { &t.mean[k], &t.se[k], &t.even[k] }) {
            v->resize(pixels * 3u);
            f.read(reinterpret_cast<char *>(v->data()), std::streamsize(v->size() * sizeof(double)));
        }
    t.hits.resize(pixels);
    f.read(reinterpret_cast<char *>(t.hits.data()), std::streamsize(pixels * sizeof(double)));
    if (!f) { why = path + " is short of its doubles"; return false; }
    return true;
}

/// The view's radiance, three takes apart by THE GAP (labreference.h: 5 x the gather's published history, read live;
/// its floor when none is published) - referencelaw.h's E1, E2, E3.
bool engineTakes(const ReferenceContext &ctx, ImageF (&takes)[3], std::string &why)
{
    const unsigned h = ctx.scene->published().gi.gather.historyFrames;
    const int gap = h ? kReferenceTakeHistories * int(h) : kReferenceTakeGapFloorFrames;
    std::printf("LAB REFERENCE the takes %d frames apart (the gather's history %u)\n", gap, h);
    std::fflush(stdout);
    for (int k = 0; k < 3; ++k) {
        if (k) ctx.frames(gap);
        if (!ctx.view->readPixelsHdr(takes[k])) { why = "the view's radiance: " + ctx.engine->lastError(); return false; }
    }
    return true;
}

/// The planes of one channel over a region [x0, x1) x [y0, y1) of a w-wide picture.
enginetest::RefPlane crop(const std::vector<double> &rgb, unsigned w, const unsigned (&r)[4], int ch)
{
    enginetest::RefPlane p;
    p.w = int(r[2] - r[0]);
    p.h = int(r[3] - r[1]);
    for (unsigned y = r[1]; y < r[3]; ++y)
        for (unsigned x = r[0]; x < r[2]; ++x) p.v.push_back(rgb[(size_t(y) * w + x) * 3u + size_t(ch)]);
    return p;
}

std::vector<double> rgbOf(const ImageF &img)
{
    std::vector<double> v(size_t(img.width) * img.height * 3u);
    for (size_t i = 0; i < size_t(img.width) * img.height; ++i)
        for (int c = 0; c < 3; ++c) v[i * 3u + size_t(c)] = double(img.rgba[i * 4u + size_t(c)]);
    return v;
}

/// The one law over each channel of `term` (the reference: mean, SE, its even half; the odd half 2 x mean - even) against
/// three engine takes, the LAW lines `ref.<name>.<r|g|b>.*` printed.
ReferenceOutcome judge(const std::string &name, unsigned w, unsigned h, const unsigned (&r)[4], unsigned batches,
                       const std::vector<double> &mean, const std::vector<double> &se, const std::vector<double> &even,
                       const std::vector<uint8_t> &pure, const std::vector<double> &hits,
                       const std::vector<double> (&takes)[3], const std::string &storedKey, const std::string &liveKey)
{
    ReferenceOutcome o;
    std::vector<double> odd(mean.size());
    for (size_t i = 0; i < mean.size(); ++i) odd[i] = 2.0 * mean[i] - even[i];
    std::vector<double> pureRgb(size_t(w) * h * 3u), hitsRgb(size_t(w) * h * 3u, 0.0);
    for (size_t i = 0; i < size_t(w) * h; ++i) pureRgb[i * 3u] = pure[i];
    for (size_t i = 0; i < hits.size() && i < size_t(w) * h; ++i) hitsRgb[i * 3u] = hits[i];
    static const char *const kChannel[] = { "r", "g", "b" };
    for (int c = 0; c < 3; ++c) {
        enginetest::RefLawInput in;
        in.ref = crop(mean, w, r, c);
        in.refSe = crop(se, w, r, c);
        in.refHalfA = crop(even, w, r, c);
        in.refHalfB = crop(odd, w, r, c);
        in.refBatches = int(batches);
        in.take1 = crop(takes[0], w, r, c);
        in.take2 = crop(takes[1], w, r, c);
        in.take3 = crop(takes[2], w, r, c);
        in.halfCode = in.ref;
        for (double &v : in.halfCode.v) v = 0.5 * enginetest::oneCodeAt(v);
        for (double v : crop(pureRgb, w, r, 0).v) in.pure.push_back(uint8_t(v != 0.0));
        if (!hits.empty()) in.hits = crop(hitsRgb, w, r, 0);
        in.storedKey = storedKey;
        in.liveKey = liveKey;
        const enginetest::RefLawResult res = enginetest::judgeAgainstReference(in);
        enginetest::printReferenceLaws(name + "." + kChannel[c], res);
        if (res.refused) {   // a refusal is the comparison's, never a channel's: said once
            o.refused = true;
            o.why = res.why;
            o.laws = false;
            return o;
        }
        o.laws = o.laws && res.biasOk() && res.structureOk() && (res.outsideRefused || res.outsideOk());
        if (res.outsideRefused) o.outsideWhy = res.outsideWhy;
        o.bias = res.bias;
        o.outside = res.outside;
    }
    return o;
}

/// THE ENGINE's PICTURE OF A TERM (the lead's ruling, PHOTON-S0S: a term is judged against that term, never against the
/// whole picture): `whole` the picture itself (PhotonView::Off), `indirect_d` THE OPAQUE SURFACES' indirect diffuse alone
/// (PhotonView::Diffuse), `indirect_s` their specular environment alone (PhotonView::Reflections) - each the one lighting
/// text's own term, written before the tonemap the HDR readback reads (Overlay.h). emit, direct_d and direct_s have no
/// picture of their own in the engine: REFUSED by name (the raster's direct light is judged by reference.material_parity).
bool showTerm(const ReferenceContext &ctx, const std::string &term, std::string &why)
{
    PhotonView v;
    if (term == "whole") v = PhotonView::Off;
    else if (term == "indirect_d") v = PhotonView::Diffuse;
    else if (term == "indirect_s") v = PhotonView::Reflections;
    else { why = "the engine has no picture of " + term + " alone (its direct light: reference.material_parity)"; return false; }
    // (PublishedFrame::photonViewRefusals is not read: it speaks of the PRESENTED overlay - an offscreen view is erased from
    // its list, OgrePhotonView.cpp:230 - while the term is written on the view's own chain, ChainDesc::photonTerm)
    if (!ctx.showTerm) {
        why = "no term view here (the context shows none): only `self` compares";
        return false;
    }
    if (!ctx.showTerm(v)) { why = "the engine's picture of " + term + " was not shown and rested"; return false; }
    return true;
}

/// THE HIT-COUNT FLOOR AT THE TAKE (referencelaw.h OUTSIDE: "below it more paths"), SAID, never a refusal here (a take
/// under it still judges BIAS and STRUCTURE; every comparison of it refuses OUTSIDE by name): the law's test on the take's
/// own pure pixels, at k = 3 with P the Gaussian tail 2 Phi(-3) = 0.27 % (the comparison's pooled tail is P at its noise;
/// at B >= 32 batches within 0.01 % of it): the mean over the pure pixels of the hits' Poisson tail over P, against the
/// allowance k sqrt(P (1 - P) / n). Under it (`LAB REFERENCE hits UNDER THE FLOOR`), the least multiple s of the paths
/// (lambda scales with them) that brings it inside is NAMED - the stored takes' script (tests/reference/
/// reference_takes.sh) refuses such a take by that line.
void hitsForecast(const ReferenceAnswer &a, const ReferenceCommand &cmd)
{
    constexpr double k = 3.0;
    const double P = std::erfc(k / std::sqrt(2.0));
    std::vector<double> lambda;
    for (size_t i = 0; i < a.pure.size() && i < a.lampHits.size(); ++i)
        if (a.pure[i]) lambda.push_back(a.lampHits[i]);
    if (lambda.empty()) return;   // no pure pixel: the comparison refuses on its own
    const double allowance = k * std::sqrt(P * (1.0 - P) / double(lambda.size()));
    const auto excess = [&](double s) {
        double e = 0.0;
        for (double l : lambda) e += std::max(enginetest::poissonTwoSidedTail(s * l, k) - P, 0.0);
        return e / double(lambda.size());
    };
    double least = -1.0;
    for (double l : lambda)
        if (l > 0.0 && (least < 0.0 || l < least)) least = l;
    const double e1 = excess(1.0);
    std::printf("LAB REFERENCE hits: the least %.3g a pure pixel a lamp reaches, the tail over P %.4f %% (allowance %.4f %%)\n",
                least, 100.0 * e1, 100.0 * allowance);
    if (e1 > allowance) {
        double s = 0.0;
        for (int j = 1; j <= 64 && s == 0.0; ++j)
            if (excess(std::pow(2.0, j / 4.0)) <= allowance) s = std::pow(2.0, j / 4.0);
        const double paths = double(a.batches) * a.samplesPerBatch;
        if (s > 0.0)
            std::printf("LAB REFERENCE hits UNDER THE FLOOR: %.0f paths a pixel need %.3gx - about %.0f (`paths %u`)\n", paths,
                        s, std::ceil(s * paths), unsigned(std::ceil(s * cmd.paths)));
        else
            std::printf("LAB REFERENCE hits UNDER THE FLOOR past 65536x the paths: OUTSIDE cannot be judged on this view\n");
    }
    std::fflush(stdout);
}

ReferenceOutcome take(const ReferenceContext &ctx, const ReferenceCommand &cmd)
{
    if (cmd.eye != "left") return refused("eye " + cmd.eye + ": a stereo view's eyes are S0 (e)'s read; this view is mono");
    ReferenceQuestion q;
    std::string why;
    if (!viewQuestion(ctx, ctx.width, ctx.height, q, why)) return refused(why);
    q.batches = cmd.cap;
    q.samplesPerBatch = cmd.paths;
    q.seTargetCodes = cmd.se;
    q.key = true;
    ReferenceAnswer a;
    if (!ctx.scene->reference(q, a)) return refused("Scene::reference: " + ctx.engine->lastError());
    Take t;
    t.key = keyOf(a, why);
    if (t.key.empty()) return refused("take " + cmd.file + ": " + why);
    if (!a.converged) {
        char s[256];
        std::snprintf(s, sizeof s, "take %s: unconverged - %.3f %% of the pure pixels at an SE of %g codes after %u batches "
                      "(the cap), %.0f %% asked", cmd.file.c_str(), 100.0 * a.convergedShare, cmd.se, a.batches,
                      100.0 * kReferenceConvergedShare);
        return refused(s);
    }
    hitsForecast(a, cmd);
    t.width = a.width;
    t.height = a.height;
    t.cameras = a.cameras;
    t.batches = a.batches;
    t.samples = a.samplesPerBatch;
    t.seed = q.seed;
    t.target = cmd.se;
    t.converged = a.convergedShare;
    t.counts[0] = a.cutPaths;
    t.counts[1] = a.nonFinite;
    t.counts[2] = a.strays;
    t.counts[3] = a.skyEscapes;
    t.pure = a.pure;
    for (size_t k = 0; k < kTerms; ++k) {
        t.mean[k] = a.mean[k];
        t.se[k] = a.se[k];
        t.even[k] = a.evenMean[k];
    }
    t.hits = a.lampHits;
    t.env = referenceEnvironment(*ctx.engine);
    const std::string path = takePath(ctx, cmd.file);
    if (!writeTake(path, t)) return refused("take " + cmd.file + ": " + path + " could not be written");
    std::printf("LAB REFERENCE TAKE %s key %s size %ux%u batches %u of %u paths (%u paths a pixel), %.3f %% of the pure "
                "pixels at %g codes; driver %s gpu %s\n", path.c_str(), t.key.c_str(), t.width, t.height, t.batches,
                t.samples, t.batches * t.samples, 100.0 * t.converged, cmd.se, t.env.driver.c_str(), t.env.gpu.c_str());
    std::fflush(stdout);
    return ReferenceOutcome();
}

size_t termIndex(const std::string &term)
{
    const std::vector<std::string> &n = referenceTermNames();
    for (size_t k = 0; k < n.size(); ++k)
        if (n[k] == term) return k;
    return kTerms - 1u;
}

ReferenceOutcome compare(const ReferenceContext &ctx, const ReferenceCommand &cmd)
{
    Take t;
    std::string why;
    if (!readTake(takePath(ctx, cmd.file), t, why)) return refused("compare " + cmd.file + ": " + why);
    // THE ENVIRONMENT: a take is the truth of the driver and the card it was traced on, as every card record is
    const ReferenceEnvironment here = referenceEnvironment(*ctx.engine);
    if (!(t.env == here))
        return refused("compare " + cmd.file + ": another environment - the take's driver " + t.env.driver + " gpu " +
                       t.env.gpu + ", this run's driver " + here.driver + " gpu " + here.gpu + " (take it again here)");
    // THE LIVE KEY: the same question asked of the scene now (its size and seed the take's, the view's camera now)
    std::string liveKey;
    ReferenceQuestion q;
    if (viewQuestion(ctx, t.width, t.height, q, why)) {
        q.seed = t.seed;
        q.keyOnly = true;
        ReferenceAnswer a;
        if (!ctx.scene->reference(q, a)) why = "Scene::reference: " + ctx.engine->lastError();
        else liveKey = keyOf(a, why);
    }
    if (liveKey.empty()) std::printf("LAB REFERENCE no live key: %s\n", why.c_str());
    const size_t k = termIndex(cmd.term);
    std::vector<double> takes[3];
    if (cmd.self) {
        for (std::vector<double> &e : takes) e = t.mean[k];
    } else if (liveKey == t.key) {   // the view's takes only for a comparison that can stand
        ImageF img[3];
        if (!showTerm(ctx, cmd.term, why) || !engineTakes(ctx, img, why)) return refused("compare " + cmd.file + ": " + why);
        for (int j = 0; j < 3; ++j) {
            if (img[j].width != t.width || img[j].height != t.height)
                return refused("compare " + cmd.file + ": the view's picture is " + std::to_string(img[j].width) + "x" +
                               std::to_string(img[j].height) + ", the take " + std::to_string(t.width) + "x" +
                               std::to_string(t.height));
            takes[j] = rgbOf(img[j]);
        }
    } else {
        for (std::vector<double> &e : takes) e.assign(t.mean[k].size(), 0.0);   // the law refuses on the key first
    }
    unsigned r[4] = { 0, 0, t.width, t.height };
    if (cmd.hasRegion) {
        if (cmd.region[2] > t.width || cmd.region[3] > t.height) return refused("compare: the region lies outside the take");
        std::memcpy(r, cmd.region, sizeof r);
    }
    // the LAW lines' name: the take's own (a stored take named by its path: its stem, ref.<scene>.<term>.<c>.*)
    return judge(std::filesystem::path(cmd.file).stem().string() + "." + cmd.term, t.width, t.height, r, t.batches, t.mean[k], t.se[k], t.even[k], t.pure, t.hits,
                 takes, t.key, liveKey);
}

ReferenceOutcome region(const ReferenceContext &ctx, const ReferenceCommand &cmd)
{
    if (cmd.region[2] > ctx.width || cmd.region[3] > ctx.height) return refused("region: it lies outside the picture");
    ReferenceQuestion q;
    std::string why;
    if (!showTerm(ctx, cmd.term, why)) return refused("region: " + why);
    if (!viewQuestion(ctx, ctx.width, ctx.height, q, why)) return refused(why);
    const unsigned *g = cmd.region;
    q.camera[0] = referenceRegionCamera(q.camera[0], ctx.width, ctx.height, g[0], g[1], g[2], g[3]);
    q.width = g[2] - g[0];
    q.height = g[3] - g[1];
    q.batches = cmd.batches;      // the CAP: a live region converges or is refused, as a take is (design § 1:
    q.seTargetCodes = cmd.se;     // an unconverged answer is never judged against)
    ReferenceAnswer a;
    if (!ctx.scene->reference(q, a)) return refused("Scene::reference: " + ctx.engine->lastError());
    if (!a.refusals.empty()) return refused("region: the scene is refused: " + refusalNames(a));
    if (!a.converged) {
        char s[256];
        std::snprintf(s, sizeof s, "region: unconverged - %.3f %% of the pure pixels at an SE of %g codes after %u batches "
                      "(the cap), %.0f %% asked", 100.0 * a.convergedShare, cmd.se, a.batches,
                      100.0 * kReferenceConvergedShare);
        return refused(s);
    }
    ImageF img[3];
    if (!engineTakes(ctx, img, why)) return refused("region: " + why);
    std::vector<double> takes[3];
    const unsigned whole[4] = { g[0], g[1], g[2], g[3] };
    for (int j = 0; j < 3; ++j) {
        if (img[j].width != ctx.width || img[j].height != ctx.height) return refused("region: the view's picture is not its size");
        const std::vector<double> rgb = rgbOf(img[j]);
        std::vector<double> &e = takes[j];
        for (unsigned y = whole[1]; y < whole[3]; ++y)
            for (unsigned x = whole[0]; x < whole[2]; ++x)
                for (int c = 0; c < 3; ++c) e.push_back(rgb[(size_t(y) * ctx.width + x) * 3u + size_t(c)]);
    }
    const size_t k = termIndex(cmd.term);
    const unsigned all[4] = { 0, 0, q.width, q.height };
    return judge("region." + cmd.term, q.width, q.height, all, a.batches, a.mean[k], a.se[k], a.evenMean[k], a.pure,
                 a.lampHits, takes, "live", "live");
}

}   // namespace

ReferenceEnvironment referenceEnvironment(const Engine &engine)
{
    ReferenceEnvironment e;
    e.driver = engine.deviceInfo().driverVersion;
    if (e.driver.empty()) e.driver = "?";
    // every display-class PCI device (class 0x03xxxx) in bus order, as the records' card field names it
    std::vector<std::string> devices;
    std::error_code ec;
    for (const auto &d : std::filesystem::directory_iterator("/sys/bus/pci/devices", ec)) devices.push_back(d.path().string());
    std::sort(devices.begin(), devices.end());
    const auto word = [](const std::string &path) {
        std::ifstream f(path);
        std::string w;
        f >> w;
        return w.size() > 2 ? w.substr(2) : std::string();   // "0x10de" -> "10de"
    };
    for (const std::string &d : devices) {
        std::ifstream c(d + "/class");
        std::string cls;
        c >> cls;
        if (cls.compare(0, 4, "0x03") != 0) continue;
        const std::string ids = word(d + "/vendor") + ":" + word(d + "/device") + " " + word(d + "/subsystem_vendor") + ":" +
                                word(d + "/subsystem_device");
        e.gpu += (e.gpu.empty() ? "[" : ";[") + ids + "]";
    }
    if (e.gpu.empty()) e.gpu = "?";
    return e;
}

ReferenceOutcome runReference(const ReferenceContext &ctx, const ReferenceCommand &cmd)
{
    if (!ctx.engine || !ctx.scene || !ctx.view) return refused("no engine, scene or view");
    switch (cmd.mode) {
    case ReferenceMode::Take: return take(ctx, cmd);
    case ReferenceMode::Compare: return compare(ctx, cmd);
    case ReferenceMode::Region: return region(ctx, cmd);
    }
    return refused("no such mode");
}

}   // namespace lab
