// pool.editor's BASELINE (jah_add_pool BASELINE, tests/CMakeLists.txt): run by the app after EVERY arm, green or red -
// what an arm changes in the process and cannot put back on a red path. thumbnails_coverage takes the asset store
// offline (assets.setStoreRoot to an empty root) and puts it back at its end; a red between the two would leave every
// later arm on an offline store. So the store is put back at its default root here, after every arm.
if (assets.setStoreRoot("", {}) !== true)
    throw new Error("pool.editor baseline: assets.setStoreRoot('') did not put the store back at its default root");
// TEST-COST-1 B1 MEASURING ARM (reverted by a new commit): every dock's width and the viewport's after each arm
console.log("B1-DOCKS " + JSON.stringify(app.docks().map(function (d) { return [d.name, d.width, d.minWidth, d.shown, d.area]; })) + " viewport " + editor.viewportState().width);
