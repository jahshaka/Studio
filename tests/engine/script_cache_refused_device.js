// engine.cache_refused_device's engine half (cache_refused_device.py says the laws): run by jahengine under
// JAHSHAKA_RAY_DENY_STORAGE_FORMAT=R32G32_UINT. A scene before any view makes the device (prepareDevice), which is refused:
// the engine never loads its shader cache; the process then tears the engine down (its teardown save), and the driver
// reads the cache back.
const scene = engine.scene.create("refused");
const why = host.lastError();
const rq = engine.rayQuery();
host.check({ok: !scene && !rq.available,
            what: "the device without ray query refused the scene before any view (" + why + "; rayQuery " + JSON.stringify(rq) + ")"});
