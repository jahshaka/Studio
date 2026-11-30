// project.reopen_as_saved's JS half (SAVED-SCENE-FORMAT-1 stage 1). Each process runs this file plus ONE call.
// Process 1 makes one node of every type the verbs can add, hidden, beside a VISIBLE control of each, and saves;
// process 2 reopens the project and prints one RESULT line a node; the shell asserts.

var kProject = "Reopen As Saved";
var kTypes = ["empty", "camera", "mesh", "light", "emitter", "decal"];

function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}

function addOf(type) {
    switch (type) {
    case "empty":   return scene.addEmpty({});
    case "camera":  return scene.addCamera({});
    case "mesh":    return scene.addPrimitive("cube", {});
    case "light":   return scene.addLight("point", {});
    case "emitter": return scene.addParticles();
    case "decal":   return scene.addDecal("");
    }
    throw new Error("no verb adds a " + type);
}

function make() {
    project.create(kProject, { template: "empty" });
    kTypes.forEach(function (type) {
        var hidden = addOf(type);
        node.rename(hidden, "hidden_" + type);
        assert(node.setProperty(hidden, "visible", false) === true, "the " + type + " is hidden");
        assert(node.property(hidden, "visible") === false, "...and reads hidden before the save");
        var shown = addOf(type);
        node.rename(shown, "visible_" + type);
        assert(node.property(shown, "visible") === true, "the control " + type + " is visible");
    });
    assert(project.save() === true, "the project saves");
    console.log("make: ALL OK");
}

function reopen() {
    var rows = project.list().filter(function (p) { return p.name === kProject; });
    assert(rows.length === 1, "'" + kProject + "' is listed");
    assert(project.open(rows[0].guid) === true, "the project reopens");
    ["hidden_", "visible_"].forEach(function (prefix) {
        kTypes.forEach(function (type) {
            var id = scene.find(prefix + type);
            assert(id !== null, prefix + type + " is in the reopened scene");
            console.log("RESULT " + prefix + type + " visible=" + node.property(id, "visible"));
        });
    });
    console.log("reopen: ALL OK");
}
