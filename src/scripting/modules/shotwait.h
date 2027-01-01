#ifndef SCRIPTING_SHOTWAIT_H
#define SCRIPTING_SHOTWAIT_H

// THE SHOT VERBS' ONE WAIT. A screenshot is a request the render loop answers later (IEditorViewport::requestScreenshot);
// a verb has to return the picture, so it waits ON THE EVENT LOOP: the loop goes on ticking, the editor goes on drawing.
// A RUN THAT OWNS THE RENDER LOOP (ScriptRun::Off, every `--script` run and every test) has no ticks to wait for: there
// the frames are rendered inside the call, as that run's every other frame is.

#include "bridge/enginehost.h"
#include "viewport/enginerenderdriver.h"

#include <QEventLoop>
#include <QImage>
#include <QPointer>
#include <functional>
#include <memory>

namespace scriptmod {

/// `now` renders the picture inside the call; `later` asks the render loop for it.
inline QImage shotPicture(const std::function<QImage()> &now,
                          const std::function<void(std::function<void(const QImage &)>)> &later)
{
    const EngineRenderDriver *driver = EngineHost::instance().driver();
    if (!driver || driver->scriptRun() == EngineRenderDriver::ScriptRun::Off) return now();
    // (shared: an application quit ends the wait first, and the world's close answers the request after it)
    struct Answer { bool in = false; QImage image; QPointer<QEventLoop> loop; };
    const auto answer = std::make_shared<Answer>();
    QEventLoop loop;
    answer->loop = &loop;
    later([answer](const QImage &image) {
        answer->in = true;
        answer->image = image;
        if (answer->loop) answer->loop->quit();
    });
    if (!answer->in) loop.exec();
    return answer->image;
}

}   // namespace scriptmod

#endif   // SCRIPTING_SHOTWAIT_H
