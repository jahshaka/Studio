// engine.compiler_class_counts (SHADER-SYSTEM-1 7.E) - THE COUNTS BY CLASS, THE TWO MOVE PATHS: the fork's HlmsAsyncCompiler
// counts a REQUEST as an entry into a class (frame graphics, frame compute, ahead) - a submit, or an ahead job's move to the
// frame's own queue - and a resolve by the class the job is in when finish() publishes it. The two moves no live run produces
// on demand: _jahPromote (a pass drawing now asks for a permutation queued ahead) and waitFor taking a queued ahead job (a
// blocking pass). LAW: requests of the three minus the moves = the submits; the resolves of the three = getJahNumResolved,
// each moved job resolved in its FRAME class. A bare Root (its log; no render system) and a low-level Hlms (a graphics
// owner) and a compiler of
// the test's own with ONE service thread held by a blocker job, so every other job stays QUEUED until the test says - each
// wait bounded by an event (the blocker's start, the wait's own count), never a wall margin. CPU code row (no card, no display).
#include <OgreAbiUtils.h>
#include <OgreHlms.h>
#include <OgreHlmsAsyncCompiler.h>
#include <OgreHlmsCommon.h>
#include <OgreHlmsLowLevel.h>
#include <OgreLog.h>
#include <OgreLogManager.h>
#include <OgreRoot.h>

#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <thread>

namespace {

int gFails = 0;
void check(bool ok, const char *what) {
    std::printf("  %s: %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++gFails;
}

// The blocker's gate: the one service thread runs the blocker and waits here until the test opens it.
std::mutex gMutex;
std::condition_variable gCv;
bool gStarted = false, gOpen = false;

struct Job final : Ogre::HlmsAsyncJob {
    bool blocker;
    Job(Ogre::Hlms *owner, const void *key, bool block) : Ogre::HlmsAsyncJob(owner, key), blocker(block) { mWhat = "toy"; }
    void run(size_t) override {
        if (!blocker) return;
        std::unique_lock<std::mutex> lock(gMutex);
        gStarted = true;
        gCv.notify_all();
        gCv.wait(lock, [] { return gOpen; });
    }
    void publish() override {}
    void discard() override {}
};

// THE WAIT's OWN EVENT: waitFor logs "moved to the front" once it has taken the queued job and before it waits - the
// helper opens the blocker on that line (never on the count under test: a count that never comes would hang the row)
bool gMoved = false;
struct MoveWatch final : Ogre::LogListener {
    void messageLogged(const Ogre::String &message, Ogre::LogMessageLevel, bool, const Ogre::String &, bool &) override {
        if (message.find("moved to the front") == Ogre::String::npos) return;
        std::lock_guard<std::mutex> lock(gMutex);
        gMoved = true;
        gCv.notify_all();
    }
};

}  // namespace

int main() {
    static const Ogre::AbiCookie cookie = Ogre::generateAbiCookie();
    std::unique_ptr<Ogre::Root> root(new Ogre::Root(&cookie, "", "", "compiler_class_counts.log", "classes"));
    Ogre::HlmsLowLevel *graphics = OGRE_NEW Ogre::HlmsLowLevel();   // a graphics owner (as the Root's own proxy is made)
    check(graphics->getType() != Ogre::HLMS_COMPUTE, "a low-level Hlms: a graphics owner");
    using AC = Ogre::HlmsAsyncCompiler;
    std::unique_ptr<AC> c(new AC());
    c->setNumThreads(1u, 0);
    const Ogre::HlmsPso pso;
    Ogre::HlmsCache promoted(11u, Ogre::HLMS_LOW_LEVEL, Ogre::HLMS_CACHE_FLAGS_NONE, pso);
    Ogre::HlmsCache waited(22u, Ogre::HLMS_LOW_LEVEL, Ogre::HLMS_CACHE_FLAGS_NONE, pso);
    int blockKey = 0;
    // (1) the blocker, a FRAME COMPUTE job (a null owner counts as compute), holds the one service thread
    c->submit(new Job(nullptr, &blockKey, true));
    {
        std::unique_lock<std::mutex> lock(gMutex);
        gCv.wait(lock, [] { return gStarted; });
    }
    // (2) two graphics jobs in the AHEAD class: queued (the thread is held)
    c->_jahSetAheadClass(true);
    c->submit(new Job(graphics, &promoted, false));
    c->submit(new Job(graphics, &waited, false));
    c->_jahSetAheadClass(false);
    const unsigned long long submits = 3u;
    check(c->getJahRequests(AC::JahAhead) == 2u && c->getJahRequests(AC::JahFrameCompute) == 1u &&
              c->getJahRequests(AC::JahFrameGraphics) == 0u,
          "at submit: 2 ahead requests, 1 frame compute (the blocker), 0 frame graphics");
    // (3) MOVE 1, the promotion: a pass drawing now asks for the permutation 11 - re-tagged FRAME GRAPHICS, one request more
    c->_jahPromote(graphics, 11u);
    check(c->getJahPromoted() == 1u && c->getJahRequests(AC::JahFrameGraphics) == 1u,
          "_jahPromote: the ahead job moves - one frame graphics request, the promotion counted");
    // (4) MOVE 2, the wait: waitFor takes the queued ahead job 22 (counted at the take, before it waits); the blocker is
    // released by a helper on the wait's own log line - an event, no wall margin
    MoveWatch watch;
    Ogre::LogManager::getSingleton().getDefaultLog()->addListener(&watch);
    std::thread opener([] {
        std::unique_lock<std::mutex> lock(gMutex);
        gCv.wait(lock, [] { return gMoved; });
        gOpen = true;
        gCv.notify_all();
    });
    const bool found = c->waitFor(&waited, "the toy's blocking pass");
    opener.join();
    c->waitForAll();
    Ogre::LogManager::getSingleton().getDefaultLog()->removeListener(&watch);
    const unsigned long long fg = c->getJahRequests(AC::JahFrameGraphics), fc = c->getJahRequests(AC::JahFrameCompute),
                             ah = c->getJahRequests(AC::JahAhead);
    const unsigned long long moves = 2u;   // the promotion and the wait, made above
    std::printf("  requests: frame graphics %llu, frame compute %llu, ahead %llu; resolved: %llu %llu %llu (all %llu)\n", fg, fc,
                ah, (unsigned long long)c->getJahResolved(AC::JahFrameGraphics),
                (unsigned long long)c->getJahResolved(AC::JahFrameCompute),
                (unsigned long long)c->getJahResolved(AC::JahAhead), (unsigned long long)c->getJahNumResolved());
    check(found, "waitFor found the queued ahead job");
    check(fg + fc + ah - moves == submits, "LAW: requests of the three classes minus the moves = the submits (3)");
    check(c->getJahResolved(AC::JahFrameGraphics) == 2u && c->getJahResolved(AC::JahFrameCompute) == 1u &&
              c->getJahResolved(AC::JahAhead) == 0u,
          "each moved job resolved in its FRAME class: frame graphics 2, frame compute 1, ahead 0");
    check(c->getJahResolved(AC::JahFrameGraphics) + c->getJahResolved(AC::JahFrameCompute) + c->getJahResolved(AC::JahAhead) ==
              c->getJahNumResolved() && c->getJahNumResolved() == submits && c->getNumOutstanding() == 0u,
          "LAW: the three resolves = getJahNumResolved = the submits, nothing outstanding");
    c.reset();
    OGRE_DELETE graphics;
    root.reset();
    std::printf("engine.compiler_class_counts: %s\n", gFails ? ("FAILED (" + std::to_string(gFails) + ")").c_str() : "PASSED");
    return gFails ? 1 : 0;
}
