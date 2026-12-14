// Re-writes EVERY shipped sample archive (scenes/*.zip, scenes/ogre/*.zip: 20)
// through the app's own reader and writer: what a change of the stored scene
// format is applied to the shipped samples with (SCENE FORMAT V2, SPECS/
// SCENEGRAPH_SPEC.md §3 step 4; then OLDWAYS-O5, the probe grid's project-file
// keys deleted and the "vct_pcc_hybrid" technique name with them; then
// OLDWAYS-O7, the planar mirror's keys).
//
// Run it, do not hand-edit the archives:
//
//   TREE=<absolute path to the source tree>
//   sed "s|@TREE@|$TREE|" $TREE/scenes/tools/resave_samples_v2.js > <scratch>/resave.js
//   cd <a scratch dir>
//   HOME=<a scratch home> DISPLAY=<your Xvfb> <build>/bin/Jahshaka \
//       --data-root <a scratch root> --script <scratch>/resave.js
//
// (@TREE@ is substituted rather than derived: a --script run has no argv and no
// notion of where the tree is, and hardcoding a path in a committed tool is how
// it silently rewrites somebody else's archives.) NOT --headless: the headless
// viewport saves showLightWires true whatever the scene read
// (headlesseditorviewport.h), so a headless re-save would move each sample's
// stored editor state. No preview is re-shot but PREVIEW's (below: the sample's
// picture is not what this tool changes) - and an engine-up project.save
// re-shoots the LIBRARY THUMBNAIL from the frame in hand, so the run is followed by
//   python3 -I $TREE/scenes/tools/carry_sample_thumbnails.py $TREE HEAD <the archives not in PREVIEW>
// which puts each archive's shipped tile back (and proves it).
//
// For each sample it imports the shipped archive into a fresh library, opens
// it, saves it (which is what rewrites the scene blob through the writer: it
// starts from a fresh object, so a key the writer no longer writes is gone) and
// re-exports over the original .zip. Everything else in the archive - the
// catalog rows, the content-addressed objects, the manifest - is reproduced by
// the exporter from the same catalog it just imported, so the only intended
// difference is the scene blob.
//
// THE ONE STEP BEYOND THE SAVE (OLDWAYS-O7): the planar mirror's keys
// (planarReflectionBudget / planarReflectionResolution, a node's
// planarReflector, a "planarBudget" pin) are read and written by nothing now,
// so the save alone drops them. ONE sample's picture changes on purpose (the
// lead's ruling R4): ogre/PlanarReflections, whose two mirrors were
// planar-marked in a scene with Photon OFF - with the planar pass gone nothing
// would trace them, so it gets Photon ON at its World Mode's tier
// (world.photon({enabled: true}): the traced mirror is the one way a user now
// gets one), and its library thumbnail (the save's) and its preview are shot
// from a SETTLED frame (the GI at rest and every reflection view held: a
// tool's wait, bounded). The carry tool is then run on the other 19 only.
// (OLDWAYS-O5's step, the five samples' technique back as world.gi({mode:
// "vct"}), is done: their archives store "vct", and source.sample_gi_modes
// keeps every shipped sample's stored giMode one the reader knows.)
//
// IDEMPOTENT: running it on already-rewritten archives rewrites them to the same
// shape (the reader and the writer are a round trip, samples.resave_bytes; the
// JSON key order is QJsonObject's, i.e. sorted, so even the bytes settle).
//
// WHY A RE-SAVE AND NOT A CONVERTER SCRIPT (the convert_legacy_materials.py
// route): the app's own reader and writer are the only two things that agree on
// all of what a scene blob holds; and why not the make_*.js generators: they
// build a sample FROM NOTHING at today's verbs and defaults and re-shoot its
// preview, which would move the content and the look of a sample for a change
// that is only its stored format (the lead's ruling, OLDWAYS-O5 fix round).

var SAMPLES = ["Matcaps", "Mirror Room", "Particles", "Physics", "Showroom",
               "Skeletal Animation", "Tornado", "World Background",
               "ogre/AreaApproxLights", "ogre/Decals", "ogre/Hdr", "ogre/IesProfiles",
               "ogre/LocalCubemaps", "ogre/PbsMaterials", "ogre/PlanarReflections",
               "ogre/Refractions", "ogre/ScreenSpaceReflections", "ogre/ShadowMapFromCode",
               "ogre/Tutorial_SMAA", "ogre/Tutorial_SSAO"];

// The one sample whose mirrors were the planar pass's alone (Photon off), its
// preview and the preview's probes (make_ogre_planarreflections.js's).
var PHOTON_ON = { "ogre/PlanarReflections": true };
var PREVIEW = { "ogre/PlanarReflections": "ogre/preview/planarreflections.png" };
var PREVIEW_PROBES = [{ x: 0.78, y: 0.45 }, { x: 0.5, y: 0.7 }];
var SETTLE_BOUND = 4000;   // frames: the rest and the hold after it (measured: held ~400 frames after Photon on)

var TREE = "@TREE@";

function log(m) { console.log("[resave] " + m); }
function fail(m) { throw new Error("resave: " + m); }

for (var i = 0; i < SAMPLES.length; i++) {
    var name = SAMPLES[i];
    var zip = TREE + "/scenes/" + name + ".zip";
    log(name + ": importing " + zip);

    var imported = project.importArchive(zip);
    if (!imported || !imported.guid) fail(name + ": importArchive failed");
    log(name + ": imported " + imported.guid +
        " (" + imported.assets + " assets, " + imported.objects + " objects)");

    if (project.open(imported.guid) !== true) fail(name + ": open failed");
    var nodes = scene.nodes().length;
    log(name + ": opened, " + nodes + " nodes");
    if (nodes < 2) fail(name + ": opened with " + nodes + " nodes — that is not the sample");

    if (PHOTON_ON[name]) {
        var was = world.photon();
        log(name + ": as read " + JSON.stringify(was));
        if (was.enabled) fail(name + ": Photon already on - this sample is not the one whose mirrors were planar");
        var now = world.photon({ enabled: true });
        log(name + ": Photon on -> " + JSON.stringify(now));
        if (!now || !now.enabled || now.tier !== was.tier)
            fail(name + ": Photon did not come on at the sample's own tier");
    }
    if (PREVIEW[name]) {
        // THE SETTLED FRAME the save's thumbnail and the preview are shot from: the scene as the
        // tile shows it (Game View), frames until the GI is at rest and the live view's reflection
        // held (rayQuery.reflectHeld: world.giStatus() publishes no 'readersHeld' though its text
        // names one - the live view is the one reader view here).
        editor.gameView(true);
        var f = 0;
        for (; f < SETTLE_BOUND; ++f) {
            var st = world.giStatus();
            if (st.giAtRest && st.rayQuery && st.rayQuery.reflectHeld === true) break;
            editor.frame(1);
        }
        if (f >= SETTLE_BOUND) fail(name + ": not at rest and held after " + SETTLE_BOUND + " frames");
        log(name + ": at rest and held after " + f + " frames");
    }

    // THE POINT: a save runs SceneWriter, which writes only the keys it knows.
    if (project.save() !== true) fail(name + ": save failed");

    if (PREVIEW[name]) {
        var shot = editor.screenshot(TREE + "/scenes/" + PREVIEW[name], 1280, 720, PREVIEW_PROBES, "scene");
        log(name + ": preview " + JSON.stringify({ settleFrames: shot.settleFrames, atRest: shot.atRest,
                                                   held: shot.held, probes: shot.probes }));
        if (!shot.atRest || !shot.held) fail(name + ": the preview is not a settled picture");
        editor.gameView(false);
    }

    var out = project.exportArchive(zip);
    if (!out || !out.path) fail(name + ": exportArchive failed");
    log(name + ": wrote " + out.path +
        " (" + out.assets + " assets, " + out.objects + " objects)");

    if (project.close() !== true) fail(name + ": close failed");
}

log("ALL " + SAMPLES.length + " SAMPLES REWRITTEN");
