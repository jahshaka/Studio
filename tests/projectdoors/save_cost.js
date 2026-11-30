// project.save_cost's JS half (SAVED-SCENE-FORMAT-1 stage 1; label `measure`: a REPORT, it gates nothing).
// Builds OUR harness scene by verbs and times five blocking saves from the script's own clock. The shell prepends
// `var kFixtures = "<tests/scripting/fixtures>";`. The verb blocks for the whole save: that IS today's freeze.
//
// THE SCENE: 2,000 mesh nodes in a 3-level tree (20 roots x 9 children x 10 grandchildren: 20 + 180 + 1,800),
// 200 distinct materials (distinct by roughness; each binds the five fixture PNGs to five texture rows), 20 lights,
// 2 cameras, 2 emitters, 10 nodes with key frames. (A material.set on each of the 2,000 meshes cost 31 s of the
// row's 44 s: the materials are set on two 100-mesh templates and the templates duplicated.)

function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
}

function build() {
    project.create("Save Cost", { template: "empty" });
    var images = ["cutout_checker", "implane_alpha", "implane_tall", "implane_wide", "tiny"].map(function (n) {
        return assets.importFile(kFixtures + "/" + n + ".png");
    });
    // TWO TEMPLATE ROOTS of 100 meshes each (1 + 9 + 90), each mesh its own material (200 distinct: 200
    // material.set calls), then each template duplicated 9 times (node.duplicate copies the materials): 20 roots.
    var roots = [];
    for (var t = 0; t < 2; ++t) {
        var root = scene.addPrimitive("cube", {});
        var tree = [root];
        scene.addPrimitive("cube", { count: 9, parent: root }).forEach(function (c) {
            tree.push(c);
            scene.addPrimitive("cube", { count: 10, parent: c }).forEach(function (g) { tree.push(g); });
        });
        tree.forEach(function (id, j) {
            material.set(id, {
                roughness: 0.002 + (t * 100 + j) / 200.0,
                baseColorMap: images[0], normalMap: images[1], roughnessMap: images[2],
                metallicMap: images[3], emissiveMap: images[4]
            });
        });
        roots.push(root);
        for (var d = 0; d < 9; ++d) roots.push(node.duplicate(root));
    }
    for (var l = 0; l < 20; ++l) scene.addLight("point", { position: [l, 2, 0] });
    scene.addCamera({});
    scene.addCamera({});
    scene.addParticles();
    scene.addParticles();
    for (var a = 0; a < 10; ++a) {   // ten roots animated (each a duplicate's or a template's root, never both)
        anim.create(roots[a]);
        anim.keyframe(roots[a], "position", 0);
        node.transform(roots[a], { position: [a, 1, 0] });
        anim.keyframe(roots[a], "position", 1);
    }
    return scene.nodes().filter(function (n) { return n.type === "mesh"; }).length;
}

function run() {
    var nodes = build();
    assert(nodes >= 2000, "the harness scene holds 2,000 mesh nodes (" + nodes + ")");
    var times = [];
    for (var i = 0; i < 5; ++i) {
        scene.addEmpty({});   // dirty: every save writes
        var t0 = Date.now();
        assert(project.save() === true, "save " + i + " writes the row");
        times.push(Date.now() - t0);
    }
    times.sort(function (a, b) { return a - b; });
    // the blob's bytes are read by the shell from the row (the verbs report no blob size)
    console.log("SAVETIMES median_ms=" + times[2] + " spread_ms=" + (times[4] - times[0]) + " nodes=" + nodes +
                " materials=200");
    console.log("save_cost: ALL OK");
}
