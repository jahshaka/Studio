// Cold launch: the verbs report a real cache, saving writes it, clearing
// removes it, and the session carries on with its cache deleted underneath it.
// The driver (test_shader_cache_app.cpp) asserts on the object printed last.

// THE FIRST ACT: read before this script saves anything, so s.save says what the startup gate's own save left on disk.
var s = app.shaderCache();
if (!s.enabled) throw new Error("shader cache disabled in a default session");
// THE COMPUTE COUNTERS at the first act, printed by the driver (their negative control: gi.async_arm_cold law 4).
s.async = app.asyncShaders();
// THE GATE DRAWS WHAT THE EDITOR DRAWS (SHADER-SYSTEM-1 stage 7a): the editor's first frames, then frames until nothing is
// pending; the driver reads what they built in a frame against app.asyncShaders().atGate.
editor.frame(30, 1 / 60);
// ...AND WITH A NODE SELECTED (REDS-C2, the final read's F1): the first mesh under the root - the node the gate selects
// (shaderbuildgate.cpp) - so the editor's frames draw its outline and the gizmo; the gap law covers them too.
var firstMesh = scene.nodes({ subtree: scene.root(), depth: 1 }).filter(function (n) { return n.type === "mesh"; })[0];
if (!firstMesh) throw new Error("the editor's world has no mesh under its root to select");
if (!editor.select(firstMesh.id)) throw new Error("editor.select(" + firstMesh.id + ") failed");
s.selected = editor.selectionSet().length;
editor.frame(30, 1 / 60);
for (var i = 0; i < 600 && app.asyncShaders().pending > 0; ++i) editor.frame(1, 1 / 60);
s.asyncAfterFrames = app.asyncShaders();

// Save on demand, then read the file count back through the same verb. The
// save SERIALIZES here and writes on the engine's writer thread (FSYNC-1), so
// the flush is what makes "the files are on disk" a question with an answer.
if (!app.saveShaderCache()) throw new Error("app.saveShaderCache() failed");
if (!app.flushShaderCache(30000)) throw new Error("app.flushShaderCache() timed out");
s.afterSaveFiles = app.shaderCache().files;

// Clear, and prove the running session is unharmed: the verbs still answer and
// the app still quits cleanly (the shaders it needs are already in memory).
if (!app.clearShaderCache()) throw new Error("app.clearShaderCache() failed");
s.afterClearFiles = app.shaderCache().files;

console.log("SHADERCACHE " + JSON.stringify(s));
app.quit();
