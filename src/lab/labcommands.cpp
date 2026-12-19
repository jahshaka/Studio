#include "labcommands.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace lab {

const std::vector<VerbDoc> &verbs()
{
    static const std::vector<VerbDoc> v = {
        { "camera", "camera x,y,z,tx,ty,tz  (or six words)", 1, 6, "place the fly camera at x,y,z looking at tx,ty,tz (metres)" },
        { "view", "view off|triangles|levels|buckets|objects|density|next", 1, 1,
          "the Atom view over the frame (Scene::setAtomView); refused where the view carries no id pass (the Low tier)" },
        { "tier", "tier low|medium|high|epic|next", 1, 1,
          "the World Mode: every tier row of the document's table (irisgl worldmodes::setMode, the app's own table)" },
        { "gi", "gi on|off|toggle", 1, 1, "Photon on or off at the current tier (worldmodes::setPhoton)" },
        { "occlusion", "occlusion on|off|toggle", 1, 1, "the id pass's depth-pyramid occlusion (Scene::setAtomOcclusionEnabled)" },
        { "draw", "draw on|off|toggle", 1, 1, "the Atom split itself; off = every object through stock PBS (Scene::setAtomDrawEnabled)" },
        { "overlay", "overlay on|off|toggle", 1, 1, "the F3 rows: triangles, occluded, frame ms, tier, view, camera (View::setOverlay)" },
        { "play", "play on|off|toggle", 1, 1,
          "the document's animation clock (Scene::setPlaying; each frame Scene::advance one 1/60 s step): the scene's "
          "animated nodes play - Bistro's, under the stillness door (PHOTON-2 round 2, G6); REFUSED where nothing carries "
          "an animation (it would move nothing: `slide` moves an object)" },
        { "reflections", "reflections on|off", 1, 1,
          "the view's reflection: on = the world's (the hybrid where the scene traces rays - the screen first, then the "
          "rays; the march where it does not - the reflection has no mode, PHOTON-7-9A); off = no reflection at all (PostFxDesc::ssr 0 - the chain without its "
          "prepass: an A/B's arm, PHOTON-7 8B's pop); a graph rebuild, the histories restart" },
        { "photon", "photon off|voxels|probes|cards|screenProbes|diffuse|reflections|hits|gatherHits", 1, 1,
          "the scene's Photon view (Scene::setPhotonView): 'reflections' shows THE OPAQUE SURFACES' specular environment "
          "term alone ('diffuse' their indirect diffuse; glass and blended surfaces are not in either; the picture under "
          "it keeps the scene's light, which the reflection's screen trace reads) - rtreflect.contact's crease arm reads "
          "the reflection there, free of the receiver's own diffuse" },
        { "frames", "frames N", 1, 1, "render N frames (the engine's fixed 1/60 s grid; frames, never time)" },
        { "settle", "settle [maxFrames]", 0, 1,
          "render until the Atom status is steady: nothing pending and the cut's triangles unchanged over 8 frames (cap 1200)" },
        { "rest", "rest [maxFrames] [held]", 0, 2,
          "render until THE GI IS AT REST (GiStatus::giAtRest - the engine's one settle predicate, the one --engine-selftest "
          "waits on: the scene HELD - the stores at rest, the gather and the reflection held, the screen's smoothed AA "
          "converged); `held` also reads the gather's and the reflection's own held flags (the state the stillness door's "
          "`freeze` requires, implied by giAtRest on a mono view); at least one "
          "frame; prints LAB REST after n frames; past the cap (default 1200) the run is REFUSED - a cap, never a wait" },
        { "until", "until <status key> >=|== <number> <bound frames>", 4, 4,
          "render until ONE field of the status (the `status` verb's own JSON line, a dotted key: reflect.restFrames, "
          "gi.gather.restFrames) satisfies the comparison - a wait on one published term where `rest`'s whole predicate "
          "is broader than the law (under gi.freeze 2 the gather's rest never comes); at least one frame; prints LAB UNTIL "
          "after n frames; past the bound, or at a key that names no number, the run is REFUSED (LAB REFUSED until "
          "<key>) - a bound, never a wait" },
        { "shot", "shot [name]", 0, 1, "a PNG of the frame to <data-root>/shots/<name>.png (headless: readPixels; window: the frame capture)" },
        { "hdr", "hdr", 0, 0,
          "THE LINEAR SHOT (REFLECT-ESTIMATOR-1 ruling 6: rtreflect.c2_pair reads its law in radiance): the view's float readback on from the next "
          "frame; every later `shot` also writes <name>.pfm, the scene's radiance before the grade" },
        { "status", "status [file]", 0, 1,
          "the engine's AtomDrawStatus + RenderStats + the lab's state as ONE JSON line, appended to <file> (stdout without one)" },
        { "save", "save [file.jlab]", 0, 1, "the session as a .jlab (file or env, camera, tier, view, gi, occlusion, sun)" },
        { "cards", "cards [file [object]]", 0, 2,
          "the surface cache's resident cards per object: its name, the cards resident and their faces (+x -x +y -y +z "
          "-z), the frame each face was last read (Scene::readCardRadiance; PHOTON-7 stage 5's residency by the "
          "readers' demand), appended to <file> (stdout without one); with <object>, that object's every texel too "
          "(LAB TEXEL face card x y r g b: its stored radiance)" },
        { "hemi", "hemi x,y,z nx,ny,nz N", 3, 3,
          "THE IRRADIANCE AT A CARD TEXEL THREE WAYS at one frame (REDS-1): (a) the card's Gather layer (its TLAS gather's "
          "envColourD), (b) the screen probes' irradiance at the pixel the texel projects to (the HDR pixel over albedo x "
          "(1 - Es(N.V)), the coupled diffuse's directional albedo: run it in `photon diffuse`), (c) a brute-force hemisphere of N x N stratified cosine rays through the "
          "TLAS from the texel, a hit on photon-contact's mirror floor continued once by reflection, a diffuse hit read from "
          "its card (stored radiance, no view restore)" },
        { "cardat", "cardat x,y,z nx,ny,nz", 2, 2,
          "THE CARD AT A WORLD POINT against the drawn pixel (REDS-1): Scene::readCardAt at the point and normal - the "
          "texel's stored radiance (its direct and indirect diffuse halves at the mean view, its flat), its point and "
          "roughness - the INDIRECT half toward the camera (x (1 - Es(N.V)) / (1 - Es-bar), the card read's view term, the "
          "coupled lobe by the suites' quadrature) and the HDR pixel the texel's point projects to (its own and its 3 x 3 mean; the view's "
          "float readback is turned on and two frames drawn first). Run it in `photon diffuse` to hold the card's "
          "indirect half against the drawn indirect diffuse; the line ends with the texel's open fraction f (the still "
          "mode's open word) and its albedo (kD x pi)" },
        { "sideshares", "sideshares file", 1, 1,
          "cascade 0's surface voxels as the ray tier's sides' gather last left them (PHOTON-7 11-2 (6), the openings' "
          "instrument): one line a written voxel - its cell, its world centre, the largest half's escape share and the "
          "halves' coverage-weighted mean (Scene::giVoxelSideShares) - to <file>" },
        { "gatherhits", "gatherhits x y frames file", 4, 4,
          "THE GATHER's RAYS AT A PIXEL (REFLECT-ESTIMATOR-1 T5, the probes' radiance against the reflection's): the "
          "screen-probe gather's per-ray records (the arm gather.hitsReadback, GatherStatus::rays) of the probe cell holding "
          "pixel (x, y), over `frames` frames (at most 120) - each ray's frame, octahedral texel, what answered it, its "
          "distance, hit point and normal, the radiance it returned and its re-weight - one line a ray to <file>" },
        { "pick", "pick x y frames file", 4, 4,
          "THE PICK (PHOTON-7 11-2, the reds' instrument): the reflection's trace texel holding full-resolution pixel (x, y) "
          "kept over `frames` frames (at most 60) - each frame's sample (its direction, hit distance and slot, the traced "
          "radiance, C2's traced lobe, the NEE part, the record and its flags) and the temporal pass's rest terms (the "
          "count v, the stop count, the standard error e against its share, the answer, the sample) - one line a frame "
          "to <file> (the arm reflect.pick)" },
        { "colourpick", "colourpick file", 1, 1,
          "THE COLOUR PICK's RING (BUGS-8, the arm colour.pick = 1 + x + 4096 y, set before the frames it reads - e.g. "
          "before a `stillness`): every recorded frame of the last 256, by engine frame, and each fragment the colour "
          "passes drew at the pixel - its template (pbs / atom), fog and blend, depth, target size, the pass-buffer lights' "
          "sum (the colour before the first Forward+ lamp), each Forward+ lamp's attenuation after its shadow ray and the "
          "colour before the second, the colour before the environment's BRDF with the diffuse and specular environment, "
          "the output before the fog law and after it, its alpha and the fog's lit share - one line a fragment to <file>" },
        { "histdump", "histdump file", 1, 1,
          "the reflection's per-texel history count (the state's N / 8 + v, the arm reflect.historyReadback's copy; the "
          "trace's grid, the eyes side by side) as one header line (W H frame) and one row of counts a line to <file> - "
          "two dumps' difference names the texels still converging (PHOTON-7 11-2, with `pick`)" },
        { "envcam", "envcam D", 1, 1, "an environment's dolly camera at stop D metres (envs/<name>.cpp stop())" },
        { "probe", "probe [file]", 0, 1,
          "the Atom cut probe of the next frame: drawn triangles, clusters and visible pixels per object, and its visible pixels by DAG depth (appended to file)" },
        { "measure", "measure D [file.tsv]", 1, 2,
          "an environment's stop D: the camera, settle, the probe, and each predicted quantity beside the measured one "
          "(a TSV row each: env, seed, tier, stop, quantity, predicted, measured)" },
        { "monitor", "monitor <frames> <file> [x,y,z,tx,ty,tz]", 2, 3,
          "THE GPU MONITOR: render N frames on the fixed 1/60 s grid (still, or walking from the current pose to the one "
          "given, linearly, the last frame at it) with the engine's frame monitor on; each frame appends ONE line to "
          "<file> (relative: the data root's) - its index, the engine frame, the frame's GPU span, idle and busy, the TOP-LEVEL passes' and rows' sums "
          "and the unnamed gaps, their OVERLAP over the busy span (time two top-level rows count twice: a row whose "
          "begin timestamp opened while earlier work still ran - a barrier's wait), then every compositor pass "
          "(pass:<node>/<pass>, nested: inside another) and every GPU row (row:<name> - injection, cards, gather, "
          "integrate, reflection, area visibility... - nested-row: inside a pass) in ms, and the frame's counts (count:vct."
          "bricks_passed<c> and vct.inject_marched<c> read back, landing a few frames late; cards.relit_texels_direct / "
          "_indirect and captured_texels), the frame's cascade rebuilds and shader compiles, and its untimed work "
          "(untimed:<name>=units: work inside another row's time); then "
          "one SUMMARY line per name: frames, mean, p95, max. The frames after the N that wait for the records' GPU "
          "timestamps are not measured" },
        { "move", "move x,y,z,tx,ty,tz N", 2, 2,
          "a scripted camera move: N frames walking from the current pose to that one (eye and target linearly, the "
          "last frame exactly at it); N = 0 is a TELEPORT (one frame drawn at the pose)" },
        { "lamp", "lamp <name> intensity <v> | lamp <name> position x,y,z", 3, 3,
          "a lamp step: the named light's intensity or position written in the document (the mirror pushes it on the "
          "next frame); no frame is drawn" },
        { "routes", "routes <gather|reflection|field|cards|store|paused ...> | routes none", 1, 6,
          "THE ROW DECLARES THE ROUTE IT MEASURES (URGENT #146 for the lab; PHOTON-7-9A): the lab view's chain (the "
          "gather, the ray reflection - EXACT, a route it runs and the line did not name is a "
          "mismatch too), the GI pause (exact) and the scene's products (field, cards, store: live by the 16th frame) "
          "judged after the NEXT frame drawn against that frame's own record (the inspect door and the published "
          "GiStatus - enginetest::requireRoutes' doors); prints LAB ROUTES ... ok, or LAB FAILED routes and the run "
          "ends with exit 1" },
        { "fog", "fog off|on", 1, 1,
          "THE LAB WORLD's HEIGHT FOG (labscene.cpp: every environment's world carries one) off or on in the document; the "
          "mirror pushes it on the next frame. The referee traces no fog and refuses a fogged scene by name (PHOTON-S0S: "
          "the reference measure rows judge their scene with it off)" },
        { "sky", "sky brightness <v> | sky rayleigh <v>", 2, 2,
          "THE SKY's DIALS (PHOTON-7-9A, the sky-invariance row's levers): the realistic sky's skyBrightness (Unreal's "
          "sky luminance factor: the sky's pixels, the Sky Light, reflections, the aerial in-scatter - never the sun) or "
          "its rayleighScale (the molecular density: the sky's COLOUR, and the sun's through the air) written in the "
          "document, a number in 0..10 (the document's own range; outside it is REFUSED, never clamped); refused on a "
          "scene whose sky is not the realistic one; the mirror pushes it on the next frame" },
        { "material", "material <object> colour r,g,b | material <object> roughness <v> | material <object> normalmap off | "
          "material <object> scroll u,v | material <object> blend <alpha>", 3, 3,
          "a material edit (PHOTON-2 fix F5): the named object's PBR base colour (0..1 each) or roughness written in "
          "the document, or its normal map taken off (RLH1-S4: a walk's control arm in the same session) (the mirror "
          "pushes it on the next frame), or its maps' UV scroll in UV units a second (REDS-C8: a clocked material; it "
          "moves while `play on` runs the clock), or a plain alpha blend (glTF BLEND) of that alpha (REDS-C8 ruling 23); no "
          "frame is drawn" },
        { "slide", "slide <object> dx,dy,dz N", 3, 3,
          "A MOVER's MOTION (PHOTON-7 stage 8B): the named object's position moved by dx,dy,dz metres over N frames in "
          "the document (equal steps, one a frame, the last exactly at the end; N = 0 = one frame drawn at the end) - "
          "the environments carry no animation, so `play` moves nothing in them" },
        { "pin", "pin <c|all> x,y,z [scroll] | pin off", 1, 3,
          "THE GI PLACEMENT PIN (PHOTON-7 stage 1; Scene::setGiPlacementPin, the measuring door): cascade c (or every "
          "cascade) placed for the camera position x,y,z, every other cascade pinned where it stands (its builtCam); "
          "then a forced WHOLE rebuild of each pinned cascade at its pin (the arm gi.rebuildCascade, one frame each) - "
          "`scroll` leaves the re-placement to the scroll path instead (the pinned-scroll arm); `off` releases the pin" },
        { "voxels", "voxels <c> <direct|light|albedo|covp|covn|posp|posn|halves|dir<x|y|z><level>|stats> [file] [x0,y0,z0,x1,y1,z1]", 2, 4,
          "ONE CASCADE'S VOXELS (PHOTON-7 stage 1; Scene::giVoxelVolume / giVoxelStats), read once the chain owes no "
          "voxel work (GiStatus::chainOwed; frames rendered while it does, cap 600): `stats` prints the cascade's "
          "GiVoxelStats; any other kind writes that level-0 array BY WORLD CELL to <data-root>/<file> - one JSON header "
          "line (cascade, kind, res, origin, cell, lo = the first voxel's WORLD cell index, dims) then "
          "dims[0] x dims[1] x dims[2] RGBA float32, x fastest - over the voxels whose centre lies in the world box "
          "(default the whole volume); a placement-free comparison joins two such files on the world cell; `halves` (file and "
          "box required) writes per cell its six half lights then their direct terms (Scene::giVoxelHalves, VOXEL-R13); "
          "`dir<x|y|z><level>` axis a's DIRECTIONAL level (a texel 2^(level+1) cells; header: origin, texel, first = the "
          "box's first texel in the level, dims) per texel its two halves - the one a reader travelling +a reads, then -a" },
        { "regions", "regions [boxes]", 0, 1,
          "THE CHANGED-REGION LIST (PHOTON-7 stage 3; Scene::giChangedRegions) as the last frame closed it: its frame, "
          "its regions per kind (Slab, Card, Edit, Mover, MoverShadow, LampShadow, Lamp), its overflow bits (1 the sun, 2 "
          "the sky, 4 a change with no box), the restart flag, the merges at the 128-box cap and the sun's direction; "
          "`boxes` adds one LAB REGION line per region (kind, world lo, hi, cascade mask). No frame is drawn" },
        { "lights", "lights", 0, 0,
          "every light of the document: its name, type, WORLD position, intensity, range and source radius (one LAB LIGHT "
          "line each) - where a lamp is, for a pin or a camera (PHOTON-7 stage 1's Bistro read)" },
        { "arm", "arm <name> <value>", 2, 2,
          "a measuring arm (Engine::setArm, the engine's arm registry - e.g. gather.classOff 1); no frame is drawn" },
        { "row", "row <id> <value>", 2, 2,
          "a WORLD ROW set on the document through the World panel's own setter (irisgl worldmodes::row - e.g. "
          "aaDesktop 0, in the row's own units); the mirror pushes it with the next frame; no frame is drawn" },
        { "particles", "particles x,y,z", 1, 1,
          "a particle system at a point (the document's emitter, slow and small: untextured white quads; it draws while "
          "`play on` runs the clock) - REDS-C8's raster change no reflection ray reads; no frame is drawn" },
        { "atframe", "atframe <K> <line>", 2, 12,
          "THE NEXT stillness runs <line> (any lab line, e.g. `lamp lamp intensity 32`) just before it draws its window "
          "frame K (K >= 1: the door reads frame K's change against frame K - 1, so a scene change lands inside the "
          "measured window - REDS-C8's real change at rest); once; a K past the window refuses the stillness" },
        { "stillness", "stillness <script|@file> <frames> [path] [age=N] [trail=N] [restarts] [dump=<name>|dumprgb=<name>] [freeze|freeze=world] [out=<name>]", 2, 9,
          "THE STILLNESS DOOR (PHOTON-2; irisgl Stillness.h): the move script (teleport:x,y,z,tx,ty,tz / "
          "walk:x,y,z,tx,ty,tz:N / hold:N, '/'-separated, or @file), the stop, then <frames> frames measured: the "
          "per-frame change in 8-bit codes on the pixels the gather saw before the stop (history count >= age, "
          "default 10), per material class (plaster >= 0.8, rough, glossy < 0.4, mirror, foliage = alpha-tested (cut-out), "
          "mover; by the "
          "environment's objects), the GI cache rows that fired, the gather's rest and the reflection count "
          "histogram; `path` adds the teleport window and the walk-vs-teleport comparison; `trail=N` measures the last N "
          "frames of the move too (every pixel, the ray levels re-fitted); `restarts` adds per frame the gather's foliage "
          "pixels and how many restarted their history (the class bit of its own history word); `dump=<name>` writes "
          "every trail frame's picture, the gather's view distance and surface test, its classes and camera to "
          "<data-root>/stillness/dump-<name>/ (M1's moving window, computed offline), `dumprgb=<name>` the pictures and "
          "cameras alone (a walk compared byte for byte); `freeze` switches the arm "
          "gi.freeze on at the script's first walk frame, only when the gather and the reflection HELD on the frame before "
          "(M1's frozen walk from the converged picture; the run fails otherwise - settle longer), restored at the end; "
          "`freeze=world` sets it to 2 instead - THE WORLD HELD: the caches and the gather frozen, the reflections live "
          "(rtreflect.walk_world: the reflection's own estimator alone). "
          "Writes "
          "<data-root>/stillness/<out>.tsv and the windows' last pictures; prints the STILLNESS lines" },
        { "js", "js load <file.js> | js run | js next | js clear", 1, 64,
          "THE ENGINE's SCRIPTS IN THE LAB (LAB-SCRIPTS-1; the engine's script host, jahengine's commands): `load` names "
          "the script (the rest of the line is its path); `run` re-reads it from disk and runs it in a FRESH host to its "
          "end - its checks printed `LAB JS ok:   ...` / `LAB JS FAIL: ...`, its console's lines `LAB JS LOG: ...` (a "
          "script can never print the lab's own words), then `LAB JS END <file> ok (k checks, f frames)` or `FAILED (n)` (in "
          "the window a run that failed nothing and checked nothing reads `ran: no checks`); a failed run sets the exit "
          "to 1 and never ends the lab; `next` (Load) loads the next .js of THE SCRIPTS FOLDER - the loaded script's, "
          "else --js-dir's, else <data root>/scripts - in bytewise name order, the list re-read at every press, the "
          "first after the last (an empty folder says `no scripts in <folder>`); `clear` shows the lab's world again. A script draws in the lab's view through `lab.view()` (the "
          "view handed over DETACHED: the script binds its own scene, engine.view.setScene; it drives that view, never "
          "destroys it). A run's scenes and views END WITH ITS HOST - at the next run, `js clear` or the lab's end: Run "
          "pressed twice starts clean" },
        { "reference", "reference take <file> [se <codes>] [cap <batches>] [paths <n>] [eye left|right|both] | reference "
          "compare <file> [term] [region x0,y0,x1,y1] [self] | reference region x0,y0,x1,y1 [term] [batches]", 2, 10,
          "THE REFEREE (PHOTON-REBUILD S0 a5; Scene::reference, a plain path tracer over the scene's own structure, "
          "materials and lights, through the view's camera): `take` traces the view's picture in batches of `paths` paths "
          "a pixel (default 64, at most 4096) until 99 % of its pure "
          "pixels hold their SE at or under `se` display codes (default 0.5) or `cap` batches (default 1024) and stores it "
          "as <data-root>/reference/<file>.jref (an absolute <file>: that path) with its KEY (sha256 of every content it "
          "depends on: the material and light "
          "rows, the sky, the instances' transforms and geometry, the cameras, the size, the kernel's SPIR-V, the seed) and "
          "its ENVIRONMENT (the driver, the card's PCI ids) - "
          "an unconverged take is REFUSED, never stored; a take whose sized lamps' BRDF hits are under the hit-count floor "
          "(src/referee/referencelaw.h: its comparisons refuse OUTSIDE) is said so with the paths a pixel it needs; `compare` rebuilds the key from the LIVE scene (a missing file, a stale key or a take of another "
          "environment REFUSED by name), shows the engine's own picture of the term (Scene::setPhotonView: whole the "
          "picture, indirect_d the Diffuse view, indirect_s the Reflections view; a switch rests the scene again; emit and "
          "direct_* have no engine picture of their own: REFUSED) and judges its radiance (three takes 5 x the gather's "
          "published history "
          "apart; `self`: the take against itself, the plumbing's zero) against it over the pure pixels of the region "
          "(default the whole picture), per channel: the LAW lines ref.<file>.<term>.<r|g|b>.bias / .outside / .null / "
          ".structure / .se_ref / .pure, and .hits / .hits_floor where a sized lamp is met (src/referee/referencelaw.h, the "
          "one law); `region` traces those pixels live to the same 0.5-code target (`batches` its cap, even, default 32; "
          "unconverged: REFUSED) and judges them the same way. term: emit, direct_d, direct_s, indirect_d, indirect_s, whole (default). eye: a "
          "mono view's is left; right and both are S0 (e)'s" },
        { "help", "help", 0, 0, "print this table" },
        { "echo", "echo words...", 0, 64, "print the words (an agent's sync marker on stdout)" },
        { "quit", "quit", 0, 0, "end the run" },
    };
    return v;
}

const std::vector<std::pair<std::string, std::string>> &keyTable()
{
    static const std::vector<std::pair<std::string, std::string>> t = {
        { "F1", "help" },
        { "F2", "view next" },
        { "F3", "overlay toggle" },
        { "F4", "tier next" },
        { "F5", "save" },
        { "F6", "occlusion toggle" },
        { "F7", "draw toggle" },
        { "F8", "gi toggle" },
        { "F9", "js run" },
        { "F10", "js next" },
        { "F12", "shot" },
        { "Escape", "quit" },
    };
    return t;
}

const std::vector<StripButton> &stripButtons()
{
    static const std::vector<StripButton> b = {
        { "Run", "js run", 4, 68 },
        { "Load", "js next", 72, 136 },
        { "Clear", "js clear", 140, 204 },
    };
    return b;
}

std::string stripHit(int x, int y)
{
    if (y < 0 || y >= kStripHeight) return std::string();
    for (const StripButton &b : stripButtons())
        if (x >= b.x0 && x < b.x1) return b.line;
    return std::string();
}

std::string keyLine(const std::string &key)
{
    for (const auto &k : keyTable())
        if (k.first == key) return k.second;
    return std::string();
}

const std::vector<std::string> &atomViewNames()
{
    static const std::vector<std::string> n = { "off", "triangles", "levels", "buckets", "objects", "density" };
    return n;
}

const std::vector<std::string> &tierNames()
{
    static const std::vector<std::string> n = { "low", "medium", "high", "epic" };
    return n;
}

static std::string v_usage(const std::string &verb)
{
    for (const VerbDoc &v : verbs())
        if (verb == v.verb) return v.usage;
    return verb;
}

bool parse(const std::string &lineIn, Command &out, std::string &error)
{
    error.clear();
    out = Command();
    std::string line = lineIn;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
    out.line = line;
    std::istringstream in(line);
    std::string w;
    if (!(in >> w) || w[0] == '#') return false;
    for (char &c : w) c = char(std::tolower(static_cast<unsigned char>(c)));
    out.verb = w;
    while (in >> w) out.args.push_back(w);
    for (const VerbDoc &v : verbs()) {
        if (out.verb != v.verb) continue;
        if (int(out.args.size()) < v.minArgs || int(out.args.size()) > v.maxArgs) {
            error = "'" + line + "': " + v.usage;
            return false;
        }
        // camera takes "x,y,z,tx,ty,tz" as one word or six: normalised to six words
        if (out.verb == "camera") {
            std::string joined;
            for (const std::string &a : out.args) joined += (joined.empty() ? "" : ",") + a;
            std::vector<std::string> six;
            std::string cur;
            for (char c : joined + ",") {
                if (c == ',') { if (!cur.empty()) six.push_back(cur); cur.clear(); }
                else cur += c;
            }
            if (six.size() != 6) { error = "'" + line + "': " + v.usage; return false; }
            for (const std::string &s : six) {
                char *end = nullptr;
                std::strtod(s.c_str(), &end);
                if (!end || *end) { error = "'" + line + "': '" + s + "' is not a number"; return false; }
            }
            out.args = six;
        }
        // NUMBERS ARE THE GRAMMAR'S: `frames abc` is a parse error, never 0 frames
        const auto number = [&](size_t i, double lo, bool integer) {
            if (i >= out.args.size()) return true;
            char *end = nullptr;
            const double v = std::strtod(out.args[i].c_str(), &end);
            if (!end || *end || v < lo || (integer && v != double((long long)v))) {
                error = "'" + line + "': '" + out.args[i] + "' is not " + (integer ? "a whole number" : "a number") +
                        " >= " + std::to_string((long long)lo) + " (" + v_usage(out.verb) + ")";
                return false;
            }
            return true;
        };
        if (out.verb == "frames" && !number(0, 0, true)) return false;
        if (out.verb == "settle" && !number(0, 1, true)) return false;
        if (out.verb == "rest" && !number(0, 1, true)) return false;
        if (out.verb == "rest" && out.args.size() > 1 && out.args[1] != "held") {
            error = "'" + line + "': '" + out.args[1] + "' is not 'held' (" + v_usage(out.verb) + ")";
            return false;
        }
        if (out.verb == "until") {
            UntilWait w;
            std::string why;
            if (!parseUntil(out.args, w, why)) { error = "'" + line + "': " + why + " (" + v_usage(out.verb) + ")"; return false; }
        }
        if ((out.verb == "envcam" || out.verb == "measure") && !number(0, 0, false)) return false;
        if (out.verb == "move" && !number(1, 0, true)) return false;
        if (out.verb == "slide" && !number(2, 0, true)) return false;
        if (out.verb == "stillness" && !number(1, 2, true)) return false;
        if (out.verb == "atframe" && !number(0, 1, true)) return false;
        if (out.verb == "arm" && !number(1, -1e9, false)) return false;
        if (out.verb == "reference") {
            ReferenceCommand r;
            std::string why;
            if (!parseReference(out.args, r, why)) { error = "'" + line + "': " + why + " (" + v_usage(out.verb) + ")"; return false; }
        }
        // js: one of its four words; `load` takes the REST OF THE LINE as the path (a path may hold spaces), the others
        // nothing more
        if (out.verb == "js") {
            const std::string &w0 = out.args[0];
            if (w0 == "load") {
                // the words: the verb, `load`, then the path's first character
                size_t b = line.find_first_not_of(" \t");
                for (int word = 0; word < 2 && b != std::string::npos; ++word)
                    b = line.find_first_not_of(" \t", line.find_first_of(" \t", b));
                std::string path = b == std::string::npos ? std::string() : line.substr(b);
                while (!path.empty() && (path.back() == ' ' || path.back() == '\t')) path.pop_back();
                if (path.empty()) { error = "'" + line + "': js load needs a file (" + v_usage(out.verb) + ")"; return false; }
                out.args = { "load", path };
            } else if (w0 != "run" && w0 != "next" && w0 != "clear") {
                error = "'" + line + "': '" + w0 + "' is not load|run|next|clear (" + v_usage(out.verb) + ")";
                return false;
            } else if (out.args.size() != 1) {
                error = "'" + line + "': js " + w0 + " takes nothing more (" + v_usage(out.verb) + ")";
                return false;
            }
        }
        return true;
    }
    error = "'" + line + "': unknown command '" + out.verb + "' (help lists them)";
    return false;
}

bool parseUntil(const std::vector<std::string> &words, UntilWait &out, std::string &error)
{
    out = UntilWait();
    if (words.size() != 4) { error = "until takes a key, an operator, a number and a bound"; return false; }
    if (words[0].empty() || words[0].front() == '.' || words[0].back() == '.') {
        error = "'" + words[0] + "' is not a dotted key";
        return false;
    }
    if (words[1] != ">=" && words[1] != "==") { error = "'" + words[1] + "' is not >= or =="; return false; }
    char *end = nullptr;
    const double v = std::strtod(words[2].c_str(), &end);
    if (!end || *end || !std::isfinite(v)) { error = "'" + words[2] + "' is not a number"; return false; }
    const double b = std::strtod(words[3].c_str(), &end);
    if (!end || *end || b < 1.0 || b > 1e6 || b != double((long long)b)) {
        error = "'" + words[3] + "' is not a whole number of frames >= 1";
        return false;
    }
    out.key = words[0];
    out.equal = words[1] == "==";
    out.value = v;
    out.bound = int(b);
    return true;
}

namespace {
size_t skipSpace(const std::string &s, size_t i)
{
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return i;
}
/// The end of the JSON value that starts at i (npos: the text ends inside it).
size_t skipValue(const std::string &s, size_t i)
{
    i = skipSpace(s, i);
    if (i >= s.size()) return std::string::npos;
    if (s[i] == '"') {
        for (++i; i < s.size(); ++i) {
            if (s[i] == '\\') ++i;
            else if (s[i] == '"') return i + 1;
        }
        return std::string::npos;
    }
    if (s[i] == '{' || s[i] == '[') {
        int depth = 0;
        while (i < s.size()) {
            if (s[i] == '"') {
                i = skipValue(s, i);
                if (i == std::string::npos) return i;
                continue;
            }
            if (s[i] == '{' || s[i] == '[') ++depth;
            else if ((s[i] == '}' || s[i] == ']') && --depth == 0) return i + 1;
            ++i;
        }
        return std::string::npos;
    }
    while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ']') ++i;
    return i;
}
}   // namespace

bool statusNumber(const std::string &json, const std::string &key, double &out)
{
    size_t pos = 0, from = 0;
    while (from <= key.size()) {
        const size_t dot = std::min(key.find('.', from), key.size());
        const std::string name = key.substr(from, dot - from);
        from = dot + 1;
        // the member `name` of the object at pos
        pos = skipSpace(json, pos);
        if (pos >= json.size() || json[pos] != '{') return false;
        ++pos;
        for (;;) {
            pos = skipSpace(json, pos);
            if (pos < json.size() && json[pos] == ',') pos = skipSpace(json, pos + 1);
            if (pos >= json.size() || json[pos] != '"') return false;   // the object's end: no such member
            const size_t nameEnd = skipValue(json, pos);
            if (nameEnd == std::string::npos) return false;
            const bool match = json.compare(pos + 1, nameEnd - pos - 2, name) == 0 && nameEnd - pos - 2 == name.size();
            pos = skipSpace(json, nameEnd);
            if (pos >= json.size() || json[pos] != ':') return false;
            ++pos;
            if (match) break;
            pos = skipValue(json, pos);
            if (pos == std::string::npos) return false;
        }
    }
    // the member's value: a number, the whole of it
    pos = skipSpace(json, pos);
    if (pos >= json.size() || !(json[pos] == '-' || std::isdigit(static_cast<unsigned char>(json[pos])))) return false;
    char *end = nullptr;
    const double v = std::strtod(json.c_str() + pos, &end);
    const size_t after = skipSpace(json, size_t(end - json.c_str()));
    if (after < json.size() && json[after] != ',' && json[after] != '}' && json[after] != ']') return false;
    out = v;
    return true;
}

UntilResult runUntil(const UntilWait &w, const std::function<bool()> &step, const std::function<std::string()> &status)
{
    UntilResult r;
    while (r.frames < w.bound && step()) {
        ++r.frames;
        if (!statusNumber(status(), w.key, r.last)) { r.verdict = UntilVerdict::NoNumber; return r; }
        if (w.equal ? r.last == w.value : r.last >= w.value) { r.verdict = UntilVerdict::Met; return r; }
    }
    r.verdict = UntilVerdict::Bound;
    return r;
}

std::string helpText()
{
    std::ostringstream o;
    o << "jahlab - the engine-only harness (Atom + Photon + the core engine, no Studio)\n\n"
         "usage: jahlab [flags] <scene.fbx|.obj|.gltf|.glb|.jlab>   |   jahlab [flags] --env <name>   |   jahlab [flags] "
         "--js <file.js>\n\n"
         "flags:\n"
         "  --data-root <dir>   bakes, shots, .jlab saves and the shader cache (default ~/.local/share/jahlab)\n"
         "  --shader-cache-from <dir>   a shader cache (the box's: `scripts/warm-app-cache.sh --where engine`) copied into\n"
         "                      the data root's cache when that holds nothing yet; <dir> is never written\n"
         "  --headless          render OFFSCREEN (a Vulkan offscreen view, no window; Ogre-Next's Vulkan still opens an X\n"
         "                      connection at boot, so DISPLAY must name a server — the rig's Xvfb)\n"
         "  --script <file>     run the file's command lines after the load (then stdin, unless --no-stdin)\n"
         "  --js <file.js>      load the engine script and run it once after the first frame (`js load` + `js run`; the\n"
         "                      overlay on); with no model and no --env the lab's world is EMPTY\n"
         "  --js-dir <dir>      the scripts folder Load (`js next`, F10) walks while no script is loaded (default\n"
         "                      <data root>/scripts, made at boot: drop your .js files there)\n"
         "  --no-stdin          do not read commands from stdin\n"
         "  --no-idle-frames    for a DRIVER of the window (an agent, a row): it draws EXACTLY the frames asked for\n"
         "                      (`frames`, a shot, a run) - none while it waits; its keys, clicks and close are served\n"
         "                      meanwhile, without a frame; it waits on stdin as --headless does and ends when stdin\n"
         "                      closes. Both stay synchronous; a window drawing idle frames compiles in the background,\n"
         "                      its ray pipelines started at boot (a script that needs a finished picture calls\n"
         "                      engine.shaders.wait)\n"
         "  --env <name>        a generated test environment instead of a file (--env-list: the catalogue)\n"
         "  --seed N            the environment's seed (default 1)\n"
         "  --env-list          the catalogue: each environment, its law and its prediction at 22/88/177/354 m; exits\n"
         "  --env-check         every environment (or --env NAME's) built and baked (timed, <= 5 s) and again: the same\n"
         "                      triangles, scene hash and bake hash; another seed another hash; exits 0 green, 1 red\n"
         "  --footprint N       the occlusion test's footprint (texels) the expectations assume (default 2: this base)\n"
         "  --bake-only         bake the file into the data root (or find its bake) and exit: CPU only, no engine\n"
         "                      (a run on a model whose bake is not cached refuses, exit 5: never a bake under the card)\n"
         "  --arm <name>=<value>  an engine arm set before any scene is made (repeatable): a cache's first gather takes it\n"
         "  --camera x,y,z,tx,ty,tz   the camera at the start\n"
         "  --tier low|medium|high|epic   the World Mode at the start (default epic, a new scene's)\n"
         "  --size WxH          the window / offscreen size (default 1920x1080)\n"
         "  --print-shader-identity   the engine's shader identity for this binary's media/ (no window, no GPU); exits\n"
         "  --merge-shader-cache <into> <from>   <from>'s shader cache entries joined into <into> (no window, no GPU);\n"
         "                      exits 0 merged, 1 REFUSED (a corrupt or foreign-identity input: <into> untouched)\n"
         "  --help              this text\n\n"
         "keys (each runs the command line beside it, through the same parser):\n";
    for (const auto &k : keyTable()) o << "  " << k.first << std::string(k.first.size() < 8 ? 8 - k.first.size() : 1, ' ') << k.second << "\n";
    o << "  W/A/S/D move, Q/E down/up, Shift x4, right mouse button held = look\n"
         "the strip above the window's picture (each button runs the command line beside it, through the same parser):\n";
    for (const StripButton &b : stripButtons()) o << "  " << b.label << std::string(8 - std::string(b.label).size(), ' ') << b.line << "\n";
    o << "\n"
         "commands (--script lines, stdin lines and the keys' lines):\n";
    for (const VerbDoc &v : verbs()) o << "  " << v.usage << "\n      " << v.what << "\n";
    o << "\na --script line the lab refuses STOPS the script there (exit 1, LAB SCRIPT STOPPED naming the line and its "
         "reason);\n  try <line>\n      opts that one line out: its refusal is said (LAB TRY) and the script goes on\n";
    return o.str();
}

bool parseSkyDial(const std::string &word, float &out, std::string &error)
{
    // a plain decimal: strtod's whole word, finite by its BITS' meaning (no "nan", "inf", hex floats), in the document's
    // range [0, 10] (Scene::clampSkyRealistic) - refused outside it, never clamped (the row must set what it says)
    char *end = nullptr;
    const double v = word.empty() ? 0.0 : std::strtod(word.c_str(), &end);
    bool plain = !word.empty();
    for (char ch : word)
        plain = plain && (std::isdigit(static_cast<unsigned char>(ch)) || ch == '.' || ch == '-' || ch == '+');
    if (!plain || !end || *end || !(v >= 0.0 && v <= 10.0)) {
        error = "'" + word + "' is not a sky dial's value (a number in 0..10)";
        return false;
    }
    out = float(v);
    return true;
}

const std::vector<std::string> &referenceTermNames()
{
    static const std::vector<std::string> n = { "emit", "direct_d", "direct_s", "indirect_d", "indirect_s", "whole" };
    return n;
}

bool parseReference(const std::vector<std::string> &words, ReferenceCommand &out, std::string &error)
{
    out = ReferenceCommand();
    const auto whole = [&](const std::string &w, double lo, double hi, double &v) {
        char *end = nullptr;
        v = w.empty() ? -1.0 : std::strtod(w.c_str(), &end);
        if (w.empty() || !end || *end || !(v >= lo && v <= hi) || v != double((long long)v)) {
            error = "'" + w + "' is not a whole number in " + std::to_string((long long)lo) + ".." + std::to_string((long long)hi);
            return false;
        }
        return true;
    };
    const auto region = [&](const std::string &w) {
        unsigned v[4];
        char tail = 0;
        if (std::sscanf(w.c_str(), "%u,%u,%u,%u%c", &v[0], &v[1], &v[2], &v[3], &tail) != 4 || !(v[0] < v[2] && v[1] < v[3])) {
            error = "'" + w + "' is not a region x0,y0,x1,y1 (whole pixels, x0 < x1, y0 < y1)";
            return false;
        }
        for (int k = 0; k < 4; ++k) out.region[k] = v[k];
        out.hasRegion = true;
        return true;
    };
    const auto term = [&](const std::string &w) {
        for (const std::string &n : referenceTermNames())
            if (w == n) { out.term = w; return true; }
        return false;
    };
    if (words.size() < 2) { error = "a mode and its argument"; return false; }
    const std::string &mode = words[0];
    size_t i = 2;
    if (mode == "take") {
        out.mode = ReferenceMode::Take;
        out.file = words[1];
        while (i < words.size()) {
            const std::string &k = words[i];
            if (i + 1 >= words.size()) { error = "'" + k + "' without its value"; return false; }
            const std::string &v = words[i + 1];
            double n = 0.0;
            if (k == "se") {
                char *end = nullptr;
                n = std::strtod(v.c_str(), &end);
                if (!end || *end || !(n > 0.0 && n <= 255.0)) { error = "se '" + v + "' is not a number of codes in (0, 255]"; return false; }
                out.se = n;
            } else if (k == "cap") {
                if (!whole(v, 32, 1 << 20, n)) return false;
                out.cap = unsigned(n);
            } else if (k == "paths") {
                if (!whole(v, 1, 4096, n)) return false;   // ReferenceQuestion::samplesPerBatch's range
                out.paths = unsigned(n);
            } else if (k == "eye") {
                if (v != "left" && v != "right" && v != "both") { error = "eye '" + v + "' is not left, right or both"; return false; }
                out.eye = v;
            } else {
                error = "'" + k + "' is not se, cap, paths or eye";
                return false;
            }
            i += 2;
        }
    } else if (mode == "compare") {
        out.mode = ReferenceMode::Compare;
        out.file = words[1];
        for (; i < words.size(); ++i) {
            const std::string &w = words[i];
            if (w == "self") out.self = true;
            else if (w == "region") {
                if (i + 1 >= words.size() || !region(words[i + 1])) { if (error.empty()) error = "region without x0,y0,x1,y1"; return false; }
                ++i;
            } else if (!term(w)) {
                error = "'" + w + "' is not a term (emit, direct_d, direct_s, indirect_d, indirect_s, whole), region or self";
                return false;
            }
        }
    } else if (mode == "region") {
        out.mode = ReferenceMode::Region;
        if (!region(words[1])) return false;
        if (i < words.size() && term(words[i])) ++i;
        if (i < words.size()) {
            double n = 0.0;
            if (!whole(words[i], 32, 1 << 20, n)) return false;
            if (unsigned(n) % 2u) { error = "batches " + words[i] + " is odd: the reference's two halves are equal"; return false; }
            out.batches = unsigned(n);
            ++i;
        }
        if (i < words.size()) { error = "'" + words[i] + "' after the region's term and batches"; return false; }
    } else {
        error = "'" + mode + "' is not take, compare or region";
        return false;
    }
    return true;
}

bool parseRoutes(const std::vector<std::string> &words, RouteSet &out, std::string &error)
{
    out = RouteSet();
    if (words.size() == 1 && words[0] == "none") return true;
    for (const std::string &w : words) {
        bool *slot = w == "gather" ? &out.gather : w == "reflection" ? &out.reflection
                   : w == "field" ? &out.field : w == "cards" ? &out.cards : w == "store" ? &out.store
                   : w == "paused" ? &out.paused : nullptr;
        if (!slot) { error = "'" + w + "' is not a route (gather reflection field cards store paused, or none)"; return false; }
        if (*slot) { error = "'" + w + "' named twice"; return false; }
        *slot = true;
    }
    if (words.empty()) { error = "no route named (none for none)"; return false; }
    return true;
}

std::string routesText(const RouteSet &r)
{
    std::string t;
    const auto add = [&t](bool on, const char *w) { if (on) { if (!t.empty()) t += ' '; t += w; } };
    add(r.gather, "gather"); add(r.reflection, "reflection");
    add(r.field, "field"); add(r.cards, "cards"); add(r.store, "store"); add(r.paused, "paused");
    return t.empty() ? std::string("none") : t;
}

RouteVerdict judgeRoutes(const RouteSet &declared, const RouteSet &actual, int frame)
{
    const bool chainOk = declared.gather == actual.gather && declared.reflection == actual.reflection && declared.paused == actual.paused;
    const bool productsOk = (!declared.field || actual.field) && (!declared.cards || actual.cards) &&
                            (!declared.store || actual.store);
    if (chainOk && productsOk) return RouteVerdict::Match;
    if (chainOk && frame < kRouteProductFrames) return RouteVerdict::Wait;   // a product still coming live
    return RouteVerdict::Mismatch;
}

}   // namespace lab
