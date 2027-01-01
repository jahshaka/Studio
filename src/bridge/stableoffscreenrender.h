#ifndef STABLEOFFSCREENRENDER_H
#define STABLEOFFSCREENRENDER_H

// renderStableFrames — "render until the picture cannot change any more"
// (SPECS/THREADING_ADOPTION_SPEC.md P2 item 4).
//
// THE PROBLEM THIS REPLACES. Every offscreen readback in the app rendered a
// FIXED two frames and then read the pixels. Two was right for one reason (a
// swapchain-less RTT needs a second pass through the compositor before its
// contents are stable — see bridge/offscreenrenderscope.h) and was silently
// relied on for a second, different reason: textures were loaded synchronously,
// so by the time anything rendered they were all resident. Since P2 they are
// not: loadTexture SCHEDULES and the frame edge collects. A texture whose load
// request is raised DURING a frame is resident for the NEXT one, so a fixed
// count can, in the rare case, read back a frame drawn without it.
//
// THE FIX IS UPSTREAM'S OWN RECIPE, quoted at OgreTextureGpuManager.h:849-868:
// wait for streaming, snapshot getLoadRequestsCounter(), render, and if the
// counter moved, wait and render again. Applied on top of the existing minimum
// rather than instead of it, because the two frames were never only about
// textures — dropping to one would be a compositor change wearing a texture
// change's clothes, and the pixel suites are the wrong place to discover that.
//
// COST IN THE COMMON CASE: two `isDoneStreaming()` reads and one 64-bit compare.
// Nothing that was not already loading causes an extra frame.
//
// UI THREAD ONLY, like every Engine call, and meant to be used INSIDE an
// OffscreenRenderScope so the on-screen views do not pay for the extra frames.

#include <QImage>

#include <chrono>
#include <cstring>
#include <functional>
#include <thread>
#include <vector>

#include "jahshaka/engine/Engine.h"
#include "jahshaka/engine/FrameInput.h"
#include "jahshaka/engine/Monitor.h"
#include "jahshaka/engine/PhotonStatus.h"
#include "jahshaka/engine/Pictures.h"
#include "jahshaka/engine/Published.h"
#include "services/framemonitor.h"

/// Renders at least `minFrames` frames, then keeps rendering while the engine's
/// texture load-request counter moves between frames, up to `maxExtra` more.
/// Returns how many frames were actually rendered.
///
/// `maxExtra` is a safety stop, not a policy: a scene that genuinely schedules
/// new textures on every frame (nothing in this app does — the mirror walk that
/// requests them runs before the frame) would otherwise spin here. Reaching it
/// means something is wrong, and the caller still gets a picture.
inline unsigned renderStableFrames(jahshaka::engine::Engine *engine,
                                   unsigned minFrames = 2u, unsigned maxExtra = 4u)
{
    if (!engine) return 0u;
    unsigned rendered = 0u;
    // FRAMES NOBODY SAW (RENDER_LOOP_MONITOR_SPEC §4.2's frame reason): a
    // thumbnail, a screenshot or a preview readback renders the whole engine
    // and is never displayed. A capture that could not tell those from the
    // owner's own frames would read as a loop running at twice the rate, with
    // half its frames mysteriously cheap. The cause is set before EVERY
    // renderOneFrame because the engine consumes it and resets to Driver.
    auto markOffscreen = [engine] {
        if (framemonitor::active())
            engine->submitFrame(jahshaka::engine::FrameInput::withCause(jahshaka::engine::FrameCause::Offscreen));
    };
    for (unsigned i = 0; i < minFrames; ++i) { markOffscreen(); engine->renderOneFrame(); ++rendered; }
    // renderOneFrame already waited at its head, so the counter read here is
    // taken with the streaming worker idle: any movement it shows afterwards
    // was caused by the frames above, which is exactly the condition of
    // interest.
    // THE STREAMING COUNTERS ARE A REQUEST (U3 stage 3): the worker's own, read on the engine's side — and the wait
    // and the reads after it are ONE request, so the answer is the wait's.
    unsigned long long seen = 0;
    engine->request([&](jahshaka::engine::Engine &e) { seen = e.textureLoadRequests(); });
    for (unsigned extra = 0; extra < maxExtra; ++extra) {
        bool gaveUp = false;
        unsigned long long now = 0;
        // THE WAIT IS THE HOST'S (WAIT-TEXTURE-LOADS-1): the render thread takes ONE step of the bounded drain per
        // request (Engine::pumpTextureLoads) and this thread waits between them - the render thread is never held by
        // the wait, so a free-running view's frames go on beside it. The drain, its budget and its cadence are the
        // ones waitForTextureLoads ran in one piece; only where the millisecond's sleep happens has moved.
        for (int step = 1; step == 1;) {
            engine->request([&](jahshaka::engine::Engine &e) {
                step = e.pumpTextureLoads();
                if (step != 1) {
                    gaveUp = e.textureWaitTimeouts() > 0u;
                    now = e.textureLoadRequests();
                }
            });
            if (step == 1) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        // A WAIT THAT GAVE UP ENDS THE LOOP (defect 2026-09-08). Engine.h's
        // texture-wait contract says the wait is bounded: it drains while the
        // pending set shrinks and then stops, loudly. If that happened, the
        // load-request counter can keep moving without anything ever becoming
        // resident, and re-rendering would only spend maxExtra more frames
        // learning the same thing. The caller gets the picture it can have.
        if (gaveUp) break;
        if (now == seen) break;
        seen = now;
        markOffscreen();
        engine->renderOneFrame();
        ++rendered;
    }
    return rendered;
}

// ---- THE PICTURE SERVICE (ENGINE-UPGRADE-U3 stage 3; ONE_PICTURE E3) ------------------------------------------------
// EVERY PICTURE LEAVES THE ENGINE THROUGH HERE, in one of two forms.
// LATER (PictureQueue, the product's: the Screenshot button, the shot verbs, the MCP tool): the view is handed over and
// drawn by the render loop beside the editor's own; on the tick it has converged, or reaches its bound, it is read and
// delivered. No frame is rendered inside the ask.
// NOW (takePicture): the frames are rendered inside the call. For a run that owns the render loop (a script run with the
// loop off: every test), and for a preview's or a thumbnail's two frames: their scenes gather no light and never wait.
// BOTH WAIT FOR THE VIEW's `converged` (ViewFrames::converged), at most its published bound.

/// The frames a picture waits at most: the view's published bound; while it is not known yet (the cards' reflectance is
/// not read), the old Photon's own.
inline unsigned pictureCap(const jahshaka::engine::ConvergedStatus &c) { return c.bound ? c.bound : 2000u; }

struct PictureRequest {
    jahshaka::engine::View  *view = nullptr;    ///< what is read back
    /// Draw until the view has converged. A scene's time is the steps its document's serial moved (ONE-FRAME-1) and
    /// nothing here steps a document: every frame advances 0.
    bool     untilConverged = false;
    bool     hdr = false;                       ///< the linear radiance too (View::readPixelsHdr)
};
struct Picture {
    bool                    ok = false;
    bool                    converged = true;  ///< false: it stopped at its bound, what stands is delivered
    jahshaka::engine::Image  rgba;
    jahshaka::engine::ImageF hdr;
    unsigned                frames = 0;        ///< the frames drawn for it
};
inline QImage pictureImage(const jahshaka::engine::Image &img)
{
    if (!img.width || !img.height || img.rgba.size() < size_t(img.width) * img.height * 4u) return QImage();
    QImage out(int(img.width), int(img.height), QImage::Format_RGBA8888);
    for (unsigned y = 0; y < img.height; ++y)
        std::memcpy(out.scanLine(int(y)), &img.rgba[size_t(y) * img.width * 4u], img.width * 4u);
    return out;
}
/// The readback, a request (U3 stage 4a): answered on the engine's side.
inline void readPicture(jahshaka::engine::Engine *engine, jahshaka::engine::View *view, bool hdr, Picture &pic)
{
    engine->request([&](jahshaka::engine::Engine &) {
        pic.ok = view->readPixels(pic.rgba);
        if (hdr) view->readPixelsHdr(pic.hdr);
    });
}
inline Picture takePicture(jahshaka::engine::Engine *engine, const PictureRequest &req)
{
    Picture pic;
    if (!engine || !req.view) return pic;
    if (req.untilConverged) {
        // (a view is published with the frame it was made in, before it has drawn: its first frame is drawn whatever that says)
        jahshaka::engine::ConvergedStatus c;
        do {
            // FRAMES NOBODY SAW: rendered outside the driver's tick; the monitor must not read them as driven.
            if (framemonitor::active())
                engine->submitFrame(jahshaka::engine::FrameInput::withCause(jahshaka::engine::FrameCause::Offscreen));
            engine->renderOneFrame();
            ++pic.frames;
            c = req.view->published().converged;
        } while (!c.converged && pic.frames < pictureCap(c));
        pic.converged = c.converged;
    }
    // Plus whatever the texture load-request counter still owes (THREADING_ADOPTION_SPEC.md P2 item 4).
    pic.frames += renderStableFrames(engine);
    readPicture(engine, req.view, req.hdr, pic);
    return pic;
}

/// THE PICTURES ASKED FOR AND NOT DELIVERED YET. One a process (EngineHost::pictures), polled after every driver tick.
class PictureQueue {
public:
    using Done = std::function<void(Picture &&)>;
    /// `view` is the queue's from here: enabled, drawn with every frame, destroyed before `done` is called.
    void ask(jahshaka::engine::Engine *engine, jahshaka::engine::View *view, bool hdr, Done done)
    {
        mAsked.push_back(Asked{ engine, view, hdr, 0ull, std::move(done) });
    }
    /// The pictures that are due are read and delivered.
    void poll()
    {
        for (size_t i = 0; i < mAsked.size();) {
            Asked &a = mAsked[i];
            Picture pic;
            const jahshaka::engine::PublishedEngineFrame &p = a.engine->published();
            const jahshaka::engine::ViewFrames *v = p.view(a.view->id());
            if (!v) { ++i; continue; }   // (its first frame is not closed yet)
            if (!a.first) a.first = p.frame;
            pic.frames = unsigned(p.frame - a.first) + 1u;
            const jahshaka::engine::ConvergedStatus c = v->converged;
            pic.converged = c.converged;
            // (two frames at least: a window-less target holds its picture after the second pass through the compositor)
            if (pic.frames < 2u || (!c.converged && pic.frames < pictureCap(c))) { ++i; continue; }
            readPicture(a.engine, a.view, a.hdr, pic);
            deliver(i, std::move(pic));
            i = 0;   // (`done` may have asked or ended others)
        }
    }
    /// THE SCENE GOES (null: the engine does): each of its pictures is answered with none.
    void end(jahshaka::engine::Scene *scene)
    {
        for (size_t i = 0; i < mAsked.size();) {
            if (scene && mAsked[i].view->scene() != scene) { ++i; continue; }
            deliver(i, Picture());
            i = 0;
        }
    }

private:
    struct Asked {
        jahshaka::engine::Engine *engine = nullptr;
        jahshaka::engine::View *view = nullptr;
        bool hdr = false;
        unsigned long long first = 0ull;   ///< the first published frame that drew it (0: none yet)
        Done done;
    };
    void deliver(size_t i, Picture &&pic)
    {
        Asked a = std::move(mAsked[i]);
        mAsked.erase(mAsked.begin() + long(i));
        a.engine->destroyView(a.view);
        if (a.done) a.done(std::move(pic));
    }
    std::vector<Asked> mAsked;
};

#endif   // STABLEOFFSCREENRENDER_H
