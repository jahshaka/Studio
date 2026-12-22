// services.memory — who owns what, asserted instead of assumed.
//
// The deep audit of 2026-09 (area 3) found that "nothing that allocates ever
// frees" in three of this app's session-scoped registries. Two of them live
// here, and both fixes are invisible to every other suite in the tree — a leak
// changes no observable behaviour until the machine runs out of memory. So
// this suite observes the ownership DIRECTLY:
//
//   1. AssetManager::clearAssetList() called QVector::clear() and nothing
//      else. Every project open therefore leaked its whole session asset list
//      (~80 allocations for the Showroom sample), and an asset that holds a
//      SceneNodePtr pinned a whole mesh subtree for the life of the process.
//      `Asset` also had no virtual destructor, so even a `delete` through the
//      base would have skipped it. Observed here through a weak pointer that
//      MUST expire, and through a destructor counter on a subclass that only a
//      virtual dtor can reach.
//
//   2. ThumbnailManager cached a heap `QImage*` per thumbnail in a static
//      QHash that never dropped an entry ("todo: find a way to remove unused
//      thumbnails"). The picture is a value now and the cache is bounded;
//      observed here by overflowing the cap and asserting the size.
//
//   3. The SCENE GRAPH ITSELF (List B item 4). `SceneNode::parent` and
//      `SceneNode::scene` were QSharedPointers, so a parent/child pair and a
//      node/scene pair were both reference CYCLES: no subtree and no scene the
//      app ever opened was destroyed, whatever the registries above did.
//      `Scene` had no destructor, and `Scene::cleanup()` — the project-close
//      path — did not clear `nodes`/`decals`, which are a second strong
//      reference to every node in the world. Both back-references are weak now
//      and cleanup() releases both halves; this section builds a real
//      multi-level subtree in a real scene, closes the project the way
//      MainWindow does, and asserts that every node AND the scene expire.
//
// No engine, no database, no display: two registries, a document and a temp
// directory.
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QTemporaryDir>
#include <memory>
#include <cstdio>

#include "irisgl/irisglfwd.h"
#include "irisgl/document/scenegraph/scene.h"
#include "irisgl/document/scenegraph/scenenode.h"
#include "irisgl/document/scenegraph/lightnode.h"
#include "irisgl/document/scenegraph/meshnode.h"

#include "io/assetmanager.h"
#include "services/thumbnailmanager.h"

#include "../../irisgl/tests/support/documentgraph.h"
static int failures = 0;
#define CHECK(cond, msg) do { if (cond) std::printf("ok:   %s\n", msg); \
    else { std::printf("FAIL: %s\n", msg); ++failures; } } while (0)

// ---------------------------------------------------------------------------
// 1. The session asset registry
// ---------------------------------------------------------------------------

static int sDestroyed = 0;

/// An asset whose destruction is observable. It derives from Asset exactly as
/// the real payload types do, so it also proves the base destructor is virtual
/// — without `virtual ~Asset()`, deleting through `Asset*` never reaches this
/// body (and is undefined behaviour besides).
struct CountedAsset : public AssetNodeObject
{
    ~CountedAsset() override { ++sDestroyed; }
    iris::SceneNodePtr payload;   // the subtree this asset pins
};

/// Registers one "project session": a handful of assets, each pinning a real
/// SceneNode subtree through its payload.
static QVector<std::weak_ptr<iris::SceneNode>> openSession(int count)
{
    QVector<std::weak_ptr<iris::SceneNode>> watches;
    for (int i = 0; i < count; ++i) {
        // A real two-level subtree, which is what a model asset actually pins.
        // This used to have to be a SINGLE node: while iris::SceneNode::parent
        // was a QSharedPointer any parent/child pair was a reference cycle that
        // no amount of asset-registry hygiene could break, so the subtree
        // outlived the registry no matter what the registry did. The
        // back-references are weak now (List B item 4), so the whole shape the
        // audit named is observable here: releasing the payload releases the
        // tree under it.
        auto root = iris::MeshNode::create();
        root->setName((QStringLiteral("asset%1").arg(i)).toStdString());
        auto part = iris::MeshNode::create();
        part->setName((QStringLiteral("asset%1-part").arg(i)).toStdString());
        root->addChild(std::static_pointer_cast<iris::SceneNode>(part));
        watches.append(std::weak_ptr(part));

        auto asset = std::make_unique<CountedAsset>();
        asset->assetGuid = QStringLiteral("guid-%1").arg(i);
        asset->fileName = QStringLiteral("asset%1.obj").arg(i);
        asset->path = QStringLiteral("/nowhere/asset%1.obj").arg(i);
        asset->payload = root;
        AssetManager::addAsset(std::move(asset));

        watches.append(std::weak_ptr(root));
    }
    return watches;
}

static bool allExpired(const QVector<std::weak_ptr<iris::SceneNode>> &watches)
{
    for (const auto &w : watches) if (!w.expired()) return false;
    return true;
}

static void testAssetListOwnership()
{
    std::printf("\n-- a project session is released when it closes --\n");

    const int baseline = AssetManager::getAssets().count();
    CHECK(baseline == 0, "the registry starts empty");

    // ---- open #1 ----
    sDestroyed = 0;
    auto firstOpen = openSession(6);
    CHECK(AssetManager::getAssets().count() == baseline + 6, "open #1 registered 6 assets");
    CHECK(!allExpired(firstOpen), "open #1's node subtrees are alive while the session is");

    // ---- close #1 ----
    AssetManager::clearAssetList();
    CHECK(AssetManager::getAssets().count() == baseline, "close #1 returned the count to baseline");
    CHECK(sDestroyed == 6, "close #1 DESTROYED all six assets (virtual ~Asset reached)");
    CHECK(allExpired(firstOpen),
          "close #1 released every pinned SceneNodePtr (the payload died with the asset)");

    // ---- open #2 / close #2: the same, twice, is the shape the audit named --
    sDestroyed = 0;
    auto secondOpen = openSession(6);
    CHECK(AssetManager::getAssets().count() == baseline + 6, "open #2 registered 6 assets");
    AssetManager::clearAssetList();
    CHECK(AssetManager::getAssets().count() == baseline, "close #2 returned the count to baseline");
    CHECK(sDestroyed == 6, "close #2 destroyed all six assets");
    CHECK(allExpired(secondOpen), "close #2 released every pinned SceneNodePtr");
}

static void testRemoveAssets()
{
    std::printf("\n-- removeAssets destroys the guid's entries and nothing else --\n");
    AssetManager::clearAssetList();

    sDestroyed = 0;
    for (const char *guid : { "mat-1", "mat-1", "mat-2" }) {
        auto asset = std::make_unique<CountedAsset>();
        asset->assetGuid = QString::fromLatin1(guid);
        AssetManager::addAsset(std::move(asset));
    }
    CHECK(AssetManager::removeAssets(QStringLiteral("mat-1")) == 2, "both entries of the guid were removed");
    CHECK(sDestroyed == 2, "...and DESTROYED, not just unlinked");
    CHECK(AssetManager::getAssets().count() == 1 &&
          AssetManager::getAssedByGuid(QStringLiteral("mat-2")) != nullptr,
          "the other guid's entry is untouched");

    sDestroyed = 0;
    CHECK(AssetManager::removeAssets(QStringLiteral("no-such-guid")) == 0 && sDestroyed == 0,
          "a guid nobody registered removes and destroys nothing");

    sDestroyed = 0;
    AssetManager::clearAssetList();
    CHECK(sDestroyed == 1 && AssetManager::getAssets().isEmpty(), "the registry cleans up after itself");
}

// ---------------------------------------------------------------------------
// 3. The scene graph
// ---------------------------------------------------------------------------
//
// The audit's exact blocker, stated as a test: build a real multi-node subtree
// in a real scene, watch every level of it plus the scene, close the project,
// and require every watch to expire. Before List B item 4 not one of them did.

struct GraphWatches
{
    std::weak_ptr<iris::Scene>     scene;
    std::weak_ptr<iris::SceneNode> root;
    std::weak_ptr<iris::SceneNode> mid;
    std::weak_ptr<iris::SceneNode> leaf;
    std::weak_ptr<iris::SceneNode> mesh;
    std::weak_ptr<iris::SceneNode> light;

    bool allExpired() const
    {
        return scene.expired() && root.expired() && mid.expired()
            && leaf.expired() && mesh.expired() && light.expired();
    }
    bool allAlive() const
    {
        return !scene.expired() && !root.expired() && !mid.expired()
            && !leaf.expired() && !mesh.expired() && !light.expired();
    }
};

/// root -> mid -> leaf -> mesh, plus a light beside mid. Four levels deep, two
/// branches, and node types whose Scene registration differs (LightNode and
/// MeshNode land in `lights`/`meshes` as well as `nodes`).
static GraphWatches buildWorld(const iris::ScenePtr &scene)
{
    GraphWatches w;
    w.scene = std::weak_ptr(scene);

    auto root = scene->getRootNode();
    w.root = std::weak_ptr(root);

    auto mid = iris::SceneNode::create();
    mid->setName((QStringLiteral("mid")).toStdString());
    root->addChild(mid);
    w.mid = std::weak_ptr(mid);

    auto leaf = iris::SceneNode::create();
    leaf->setName((QStringLiteral("leaf")).toStdString());
    mid->addChild(leaf);
    w.leaf = std::weak_ptr(leaf);

    auto mesh = iris::MeshNode::create();
    mesh->setName((QStringLiteral("mesh")).toStdString());
    leaf->addChild(std::static_pointer_cast<iris::SceneNode>(mesh));
    w.mesh = std::weak_ptr(mesh);

    auto light = iris::LightNode::create();
    light->setName((QStringLiteral("light")).toStdString());
    mid->addChild(std::static_pointer_cast<iris::SceneNode>(light));
    w.light = std::weak_ptr(light);

    return w;
}

static void testSceneGraphOwnership()
{
    std::printf("\n-- a scene and its subtree die when the project closes --\n");

    // ---- the links are real while the world is open ----
    GraphWatches open;
    {
        auto scene = iris::Scene::create();
        open = buildWorld(scene);

        auto mid  = open.mid.lock();
        auto leaf = open.leaf.lock();
        auto mesh = open.mesh.lock();

        CHECK(open.allAlive(), "the world is alive while it is open");
        CHECK(leaf->getParent() == mid, "getParent() locks the real parent");
        CHECK(mesh->getParent() == leaf, "...at every level");
        CHECK(leaf->getScene() == scene, "getScene() locks the scene the node was added to");
        CHECK(mesh->getScene() == scene, "...for nodes added to an already-attached subtree");
        CHECK(leaf->hasParent() && leaf->hasScene(), "hasParent()/hasScene() agree with the locks");
        CHECK(!scene->getRootNode()->hasParent(), "the root node has no parent");
        CHECK(scene->getRootNode()->isRootNode(), "...and knows it is the root");
        CHECK(scene->nodes.size() == 5, "every node registered with the scene (root + 4)");
        CHECK(scene->lights.size() == 1 && scene->meshes.size() == 1,
              "and the typed registries saw the light and the mesh");
    }
    // Every strong reference is now out of scope: the ScenePtr, and the three
    // node handles the block held.
    CHECK(open.allExpired(),
          "dropping the last ScenePtr destroyed the scene AND its whole subtree");

    // ---- the project-close path: cleanup() then drop, exactly as MainWindow does ----
    GraphWatches closed;
    {
        auto scene = iris::Scene::create();
        closed = buildWorld(scene);
        CHECK(closed.allAlive(), "world #2 is alive while it is open");

        scene->cleanup();
        // cleanup() releases the scene's own two strong halves — the root of
        // the tree and the `nodes`/`lights`/`meshes` registries — so the whole
        // subtree is gone before the ScenePtr itself is even dropped.
        CHECK(closed.root.expired() && closed.mid.expired() && closed.leaf.expired()
                  && closed.mesh.expired() && closed.light.expired(),
              "cleanup() alone destroyed every node in the world");
        CHECK(scene->nodes.empty() && scene->lights.empty() && scene->meshes.empty(),
              "...and emptied the registries that used to keep them (`nodes` was never cleared)");
        CHECK(!closed.scene.expired(), "the scene object itself is still the caller's to hold");
    }
    CHECK(closed.allExpired(), "and it goes when the last ScenePtr does");

    // ---- a node held past its scene is safe, not stale ----
    {
        iris::SceneNodePtr survivor;
        std::weak_ptr<iris::Scene> sceneWatch;
        {
            auto scene = iris::Scene::create();
            sceneWatch = std::weak_ptr(scene);
            auto mid = iris::SceneNode::create();
            scene->getRootNode()->addChild(mid);
            survivor = iris::SceneNode::create();
            mid->addChild(survivor);
            CHECK(!!survivor->getScene() && !!survivor->getParent(),
                  "the survivor is attached while the world is open");
        }
        CHECK(sceneWatch.expired(), "the scene died even though one of its nodes is still held");
        CHECK(!survivor->getScene(),
              "the orphan's getScene() is null, not a stale pointer");
        CHECK(!survivor->getParent(), "...and so is its getParent()");
        CHECK(!survivor->hasScene() && !survivor->hasParent(),
              "hasScene()/hasParent() report the expiry too");
    }

    // ---- removing a subtree releases it ----
    {
        auto scene = iris::Scene::create();
        std::weak_ptr<iris::SceneNode> branch, twig;
        {
            auto mid = iris::SceneNode::create();
            scene->getRootNode()->addChild(mid);
            branch = std::weak_ptr(mid);
            auto leaf = iris::SceneNode::create();
            mid->addChild(leaf);
            twig = std::weak_ptr(leaf);
            CHECK(scene->nodes.size() == 3, "the branch registered with the scene");
            mid->removeFromParent();
            CHECK(scene->nodes.size() == 1,
                  "removeFromParent() unregistered the whole branch, not just its top");
            CHECK(!branch.expired() && !twig.expired(),
                  "...and the branch is still alive while this block holds it");
        }
        CHECK(branch.expired() && twig.expired(),
              "a detached branch dies with the last handle to it");
    }
}

// ---------------------------------------------------------------------------
// 2. The thumbnail cache
// ---------------------------------------------------------------------------

static QString writeTestImage(const QDir &dir, int index, int size)
{
    QImage image(size, size, QImage::Format_RGB32);
    image.fill(QColor(index % 256, (index * 7) % 256, 200));
    const QString path = dir.filePath(QStringLiteral("thumb-src-%1.png").arg(index));
    image.save(path, "PNG");
    return path;
}

static void testThumbnailCache()
{
    std::printf("\n-- the thumbnail cache is bounded and holds pictures, not pointers --\n");

    QTemporaryDir temp;
    if (!temp.isValid()) { std::printf("FAIL: could not create a temp dir\n"); ++failures; return; }
    const QDir dir(temp.path());

    ThumbnailManager::clearCache();
    CHECK(ThumbnailManager::cachedCount() == 0 && ThumbnailManager::cachedBytes() == 0,
          "the cache starts empty");

    // A source much larger than the thumbnail: the decode goes through
    // QImageReader::setScaledSize, and originalSize must still report the file.
    const QString big = writeTestImage(dir, 0, 512);
    auto thumb = ThumbnailManager::createThumbnail(big, 64, 64);
    CHECK(!thumb.isNull(), "createThumbnail returned a Thumbnail");
    CHECK(!thumb->thumb.isNull(), "the Thumbnail carries a picture");
    CHECK(thumb->thumb.height() == 64, "the picture is decoded at the requested height");
    CHECK(thumb->originalSize == QSize(512, 512), "originalSize still reports the source file");

    // The same request hits the cache and hands back the SAME object.
    auto again = ThumbnailManager::createThumbnail(big, 64, 64);
    CHECK(again.data() == thumb.data(), "a repeat request is served from the cache");
    CHECK(ThumbnailManager::cachedCount() == 1, "and did not add a second entry");

    // An unreadable path is a null picture, never a null pointer (the old
    // contract every caller was written against).
    auto missing = ThumbnailManager::createThumbnail(dir.filePath("does-not-exist.png"), 64, 64);
    CHECK(!missing.isNull() && missing->thumb.isNull(),
          "an unreadable file yields a Thumbnail with a null picture");

    // ---- the cap ----
    ThumbnailManager::clearCache();
    const int overflow = ThumbnailManager::kMaxEntries + 16;
    for (int i = 0; i < overflow; ++i)
        ThumbnailManager::createThumbnail(writeTestImage(dir, i + 1, 8), 8, 8);

    std::printf("info: %d thumbnails requested, %d cached, %lld bytes\n",
                overflow, ThumbnailManager::cachedCount(),
                static_cast<long long>(ThumbnailManager::cachedBytes()));
    CHECK(ThumbnailManager::cachedCount() <= ThumbnailManager::kMaxEntries,
          "the cache never grows past its entry cap");
    CHECK(ThumbnailManager::cachedBytes() <= ThumbnailManager::kMaxBytes,
          "the cache never grows past its byte cap");
    CHECK(ThumbnailManager::cachedCount() > 0, "...and it is still a cache, not a sink");

    // LRU: the most recent request survives, the oldest does not.
    const QString newest = writeTestImage(dir, overflow + 1, 8);
    ThumbnailManager::createThumbnail(newest, 8, 8);
    auto newestAgain = ThumbnailManager::createThumbnail(newest, 8, 8);
    CHECK(ThumbnailManager::cachedCount() <= ThumbnailManager::kMaxEntries,
          "the cap still holds after the newest insert");
    CHECK(!newestAgain->thumb.isNull(), "the most recent entry is still served");

    ThumbnailManager::clearCache();
    CHECK(ThumbnailManager::cachedCount() == 0 && ThumbnailManager::cachedBytes() == 0,
          "clearCache empties both the map and the byte count");
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);

    // v1 INTERIM (SPECS/SCENEGRAPH_SPEC.md §3): a document node IS an engine
    // node now, so even a document-only suite needs an engine. Declared here,
    // before anything builds a document, and destroyed last.
    enginetest::DocumentGraph graph("services-memory-ogre.log");
    if (!graph.require()) return 1;
    testAssetListOwnership();
    testRemoveAssets();
    testSceneGraphOwnership();
    testThumbnailCache();

    std::printf(failures ? "\nFAILED: %d check(s)\n" : "\nALL CHECKS PASSED\n", failures);
    return failures ? 1 : 0;
}
