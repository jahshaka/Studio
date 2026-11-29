// engine.compiler_class_counts (SHADER-SYSTEM-1 7.E) - THE COUNTS BY CLASS, THE TWO MOVE PATHS: the fork's HlmsAsyncCompiler
// counts a REQUEST as an entry into a class (frame graphics, frame compute, ahead) - a submit, or an ahead job's move to the
// frame's own queue - and a resolve by the class the job is in when finish() publishes it. The two moves no live run produces
// on demand: _jahPromote (a pass drawing now asks for a permutation queued ahead) and waitFor taking a queued ahead job (a
// blocking pass). And THE REPLAY CLASS (7.5): two REPLAY jobs (submitReplay: a warm boot's recorded programs), one BOOSTED by
// _jahBoost (the asynchronous request on a record whose job is queued) to the FRONT of the frame's own queue - counted
// `boosted` and as a frame compute request - and taken before the other, which runs LAST (the take order, read by the
// run order), at most one REPLAY job running at once. LAW: requests of the four minus the moves = the submits; the
// resolves of the four = getJahNumResolved, each moved job resolved in its FRAME class. A bare Root (its log; no render
// system) and a low-level Hlms (a graphics owner) and a compiler of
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
#include <vector>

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
std::vector<const void *> gRunOrder;   // the keys in the order the service ran them (one thread: the take order)

struct Job final : Ogre::HlmsAsyncJob {
    bool blocker;
    Job(Ogre::Hlms *owner, const void *key, bool block) : Ogre::HlmsAsyncJob(owner, key), blocker(block) { mWhat = "toy"; }
    void run(size_t) override {
        {
            std::lock_guard<std::mutex> lock(gMutex);
            gRunOrder.push_back(mKey);
        }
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
    // (2b) two REPLAY jobs (null owner: compute), queued behind every class
    int replayBoosted = 0, replayLast = 0;
    c->submitReplay(new Job(nullptr, &replayBoosted, false));
    c->submitReplay(new Job(nullptr, &replayLast, false));
    const unsigned long long submits = 5u;
    check(c->getJahRequests(AC::JahAhead) == 2u && c->getJahRequests(AC::JahFrameCompute) == 1u &&
              c->getJahRequests(AC::JahFrameGraphics) == 0u && c->getJahRequests(AC::JahReplay) == 2u,
          "at submit: 2 ahead requests, 1 frame compute (the blocker), 0 frame graphics, 2 replay");
    // (3) MOVE 1, the promotion: a pass drawing now asks for the permutation 11 - re-tagged FRAME GRAPHICS, one request more
    c->_jahPromote(graphics, 11u);
    check(c->getJahPromoted() == 1u && c->getJahRequests(AC::JahFrameGraphics) == 1u,
          "_jahPromote: the ahead job moves - one frame graphics request, the promotion counted");
    // (3b) MOVE 2, THE BOOST: the asynchronous request on a record whose replay job is queued - to the FRONT of the frame's
    // own queue, re-tagged FRAME COMPUTE, counted boosted; a key in no REPLAY queue moves nothing
    const bool boostedOne = c->_jahBoost(&replayBoosted), boostedNone = c->_jahBoost(&blockKey);
    check(boostedOne && !boostedNone && c->getJahBoosted() == 1u && c->getJahRequests(AC::JahFrameCompute) == 2u,
          "_jahBoost: the queued replay job moves - one frame compute request, boosted 1; the running blocker's key moves nothing");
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
                             ah = c->getJahRequests(AC::JahAhead), rp = c->getJahRequests(AC::JahReplay);
    const unsigned long long moves = 3u;   // the promotion, the boost and the wait, made above
    std::printf("  requests: frame graphics %llu, frame compute %llu, ahead %llu, replay %llu; resolved: %llu %llu %llu %llu "
                "(all %llu)\n", fg, fc, ah, rp, (unsigned long long)c->getJahResolved(AC::JahFrameGraphics),
                (unsigned long long)c->getJahResolved(AC::JahFrameCompute),
                (unsigned long long)c->getJahResolved(AC::JahAhead), (unsigned long long)c->getJahResolved(AC::JahReplay),
                (unsigned long long)c->getJahNumResolved());
    check(found, "waitFor found the queued ahead job");
    check(fg + fc + ah + rp - moves == submits, "LAW: requests of the four classes minus the moves = the submits (5)");
    check(c->getJahResolved(AC::JahFrameGraphics) == 2u && c->getJahResolved(AC::JahFrameCompute) == 2u &&
              c->getJahResolved(AC::JahAhead) == 0u && c->getJahResolved(AC::JahReplay) == 1u,
          "each moved job resolved in its FRAME class: frame graphics 2, frame compute 2 (the boosted one), ahead 0, replay 1");
    check(c->getJahResolved(AC::JahFrameGraphics) + c->getJahResolved(AC::JahFrameCompute) + c->getJahResolved(AC::JahAhead) +
              c->getJahResolved(AC::JahReplay) == c->getJahNumResolved() && c->getJahNumResolved() == submits &&
              c->getNumOutstanding() == 0u,
          "LAW: the four resolves = getJahNumResolved = the submits, nothing outstanding");
    // THE TAKE ORDER (one thread): the blocker, the waited job (the front), the BOOSTED replay job (the front before it),
    // the promoted one (the back), and the other replay job LAST
    const std::vector<const void *> want = { &blockKey, &waited, &replayBoosted, &promoted, &replayLast };
    check(gRunOrder == want, "THE ORDER: blocker, waited, boosted replay, promoted, the other replay LAST");
    check(c->getJahReplayRunningMax() == 1u, "THE BUDGET: at most one REPLAY job ran at once (1)");
    c.reset();
    OGRE_DELETE graphics;
    root.reset();
    std::printf("engine.compiler_class_counts: %s\n", gFails ? ("FAILED (" + std::to_string(gFails) + ")").c_str() : "PASSED");
    return gFails ? 1 : 0;
}
