// warm_report.js — THE ENGINE BOOT's COMPILE REPORT ON STDOUT (SHADER-SYSTEM-1 stage 8: the warm-up prints it;
// scripts/warm-app-cache.sh's engine-off / engine-on boots run it in jahlab at their end: `js load` + `js run`). Its line
// is the lab's `LAB JS LOG: compile-report: {...}`: the totals and cache-layer reads, the entries counted - the projection
// the app's boots print (tests/support/warm_tier.js, the selftest's end). A headless run checks one law (a run that checks
// nothing fails): the boot's report holds the cache layers it read (ShaderCache::load, one entry a layer, 0 bytes when cold).
const r = engine.shaders.compileReport();
console.log("compile-report: " + JSON.stringify({feedback: r.feedback, cap: r.cap, dropped: r.dropped, entries: r.entries.length,
                                                 totals: r.totals, layers: r.layers}));
host.check({ok: r.layers.length > 0, what: "the boot's compile report holds the cache layers it read"});
