// Re-writes EVERY shipped sample archive (scenes/*.zip, scenes/ogre/*.zip: 20)
// through the app's own reader and writer: what a change of the stored scene
// format is applied to the shipped samples with (SCENE FORMAT V2, SPECS/
// SCENEGRAPH_SPEC.md §3 step 4; then OLDWAYS-O5, the probe grid's project-file
// keys deleted and the "vct_pcc_hybrid" technique name with them).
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
// THE ONE STEP BEYOND THE SAVE (OLDWAYS-O5): the samples in PHOTON_ON were
// saved by a build whose High/Epic tiers wrote the technique "vct_pcc_hybrid",
// which ran exactly as VCT; the reader no longer knows that name and reads it
// as OFF (forward-only: no reader maps an old name). So each of them gets its
// technique back as world.gi({mode: "vct"}): the technique ONLY, with the one
// override key that writes (it equals every tier's technique row, so the sample
// still reads custom: false). NOT world.photon({enabled, tier}): turning Photon
// on re-applies the tier's machinery (worldmodes::setPhoton), which would move
// three of these samples' stored quality and irradiance field (the lead's
// ruling (b), OLDWAYS-O5 fix round). source.sample_gi_modes keeps every shipped
// sample's stored giMode one the reader knows.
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

// The five whose stored giMode was "vct_pcc_hybrid" (measured over the 20
// archives' scene blobs: spikes/oldways-o5/fix/scan-before.txt).
var PHOTON_ON = { "Mirror Room": true, "Showroom": true, "Tornado": true,
                  "ogre/LocalCubemaps": true, "ogre/ScreenSpaceReflections": true };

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
        if (was.enabled) fail(name + ": Photon already on - this sample is not one the reader turned off");
        if (world.gi({ mode: "vct" }) !== true) fail(name + ": world.gi({mode: vct}) refused");
        var now = world.photon();
        log(name + ": technique vct -> " + JSON.stringify(now));
        // ('ddgi' is not compared: it is the RESOLVED field, and a stored auto (-1) resolves off
        // while Photon is off and on under VCT - worldmodes::photonFieldAuto; the stored giDdgi
        // does not move, which the archive's key diff shows. 'custom' is not compared either: with
        // Photon off nothing deviates, and a sample's OWN pin - LocalCubemaps' and
        // ScreenSpaceReflections' giQuality "high" against the Epic row - deviates again once it is
        // on, as it did when the hybrid ran; only the technique pin this step writes must not.)
        if (!now.enabled || now.technique !== "vct" || now.tier !== was.tier ||
            now.quality !== was.quality || now.bounces !== was.bounces ||
            now.deviations.indexOf("Photon Technique") >= 0)
            fail(name + ": more than the technique moved (or it did not come on)");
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
