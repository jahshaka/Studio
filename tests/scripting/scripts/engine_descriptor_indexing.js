// engine.descriptorIndexing (PHOTON-S1 a) — THE VERB READS THE DEVICE's DESCRIPTOR-INDEXING BITS AS A RESULT: an arm of
// pool.host_low (--headless --render-offscreen: a Vulkan device). On a device the engine renders with (it holds every
// ray fact, descriptor-indexing among them), the driver REPORTED the four bits a bindless read of texture arrays needs
// and the device ENABLED exactly those, update-after-bind off; the driver's version is named. The result is printed whole
// (the device's bits are the brief's RESULT). The GPU read itself is engine.bindless_nonuniform's.

function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}

var guid = project.create("Descriptor Indexing " + Date.now());
assert(guid.length > 10, "project.create -> " + guid);
editor.frame(2);   // (a view exists: the device is made)

var d = engine.descriptorIndexing();
console.log("engine.descriptorIndexing: " + JSON.stringify(d));
assert(d.renderSystem.indexOf("Vulkan") >= 0, "the engine renders on Vulkan (" + d.renderSystem + ")");
assert(d.driverVersion.length > 0, "the driver's version is named (" + d.driverVersion + ")");
var four = ["runtimeDescriptorArray", "sampledImageNonUniformIndexing", "partiallyBound", "variableDescriptorCount"];
for (var i = 0; i < four.length; ++i) {
    assert(d.reported[four[i]] === true, "the driver reports " + four[i]);
    assert(d.enabled[four[i]] === true, "the device enabled " + four[i]);
}
assert(d.enabled.sampledImageUpdateAfterBind === false,
       "update-after-bind is not enabled (reported " + d.reported.sampledImageUpdateAfterBind + ")");
