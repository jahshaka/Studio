// Re-writes EVERY shipped sample archive (scenes/*.zip, scenes/ogre/*.zip: 20)
// through the app's own reader and writer: what a change of the stored scene
// format is applied to the shipped samples with (SCENE FORMAT V2, SPECS/
// SCENEGRAPH_SPEC.md §3 step 4; then OLDWAYS-O5, the probe grid's project-file
// keys deleted and the "vct_pcc_hybrid" technique name with them; then
// PHOTON_REWRITE P5, the raster mirror's keys).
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
// stored editor state. No preview is re-shot (the sample's picture is not what
// this tool changes) - but an engine-up project.save re-shoots the LIBRARY
// THUMBNAIL from the frame in hand, so the run is followed by
//   python3 -I $TREE/scenes/tools/carry_sample_thumbnails.py $TREE HEAD <the 20 archives>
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
// THE ONE STEP BEYOND THE SAVE (PHOTON_REWRITE P5, commit 8): the raster mirror's
// keys (planarReflectionBudget / planarReflectionResolution, a node's
// planarReflector, a "planarBudget" pin) are read and written by nothing now,
// so the save alone drops them. ONE sample changes on purpose: in
// ogre/PlanarReflections the two mirrors were marked in a scene with Photon OFF,
// and nothing would trace them, so it gets Photon ON at its World Mode's tier.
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

// The one sample whose mirrors were the raster pass's alone (Photon off).
var PHOTON_ON = { "ogre/PlanarReflections": true };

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
        if (was.enabled) fail(name + ": Photon already on - this sample is not the one whose mirrors were raster ones");
        var now = world.photon({ enabled: true });
        log(name + ": Photon on -> " + JSON.stringify(now));
        if (!now || !now.enabled || now.tier !== was.tier)
            fail(name + ": Photon did not come on at the sample's own tier");
    }

    // THE POINT: a save runs SceneWriter, which writes only the keys it knows.
    if (project.save() !== true) fail(name + ": save failed");

    var out = project.exportArchive(zip);
    if (!out || !out.path) fail(name + ": exportArchive failed");
    log(name + ": wrote " + out.path +
        " (" + out.assets + " assets, " + out.objects + " objects)");

    if (project.close() !== true) fail(name + ": close failed");
}

log("ALL " + SAMPLES.length + " SAMPLES REWRITTEN");
