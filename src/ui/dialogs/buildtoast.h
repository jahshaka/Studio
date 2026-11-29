/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef JAH_BUILDTOAST_H
#define JAH_BUILDTOAST_H

// BuildToast - WHAT IS STILL BUILDING IN THE BACKGROUND, TOP LEFT, ONE BAR PER SET (SHADER-SYSTEM-1 7.4b-2; the
// owner's design, 2026-11-23: background builds show a top-left toast with a progress bar per shader set, Unreal's
// manner - the one exception to "toasts are fixable scene errors only").
//
// A Toast (the same frameless top-level, the same one placement function: Anchor::WindowTopLeft, just below the
// window's header and toolbar: the owner, 2026-11-29, it never covers the logo or a toolbar button) that never takes
// focus and never hides on a timer: it shows while app.buildProgress() has a row and hides at zero work. Its rows are
// the engine's one rule (jahshaka/engine/Shaders.h buildProgressRows, the verb's own) handed this toast's previous
// answer, read on the 4-Hz tick that was the toolbar indicator's (moved here, not added). A set's batches are ONE
// bar: their landed of their total, with the set's remaining (never 0 while its work is in flight).
// HELD while the open's blocking dialog is up (the dialog shows the open's progress); released in the same turn the
// dialog closes, so after the open's 5-s bound the toast takes over with no gap.
#include "ui/dialogs/toast.h"

#include "jahshaka/engine/Shaders.h"

#include <functional>
#include <vector>

class QProgressBar;

class BuildToast : public Toast
{
    Q_OBJECT

public:
    using Rows = std::vector<jahshaka::engine::BuildProgressRow>;
    /// The verb's answer (app.buildProgress) given this toast's previous one.
    using Source = std::function<Rows(const Rows &prev)>;

    /// One set's bar: its batches summed; `remaining` the set's (max of the rows' and of total - landed).
    struct Bar {
        QString  name;
        unsigned landed = 0, total = 0, remaining = 0;
        bool     done = true;
    };
    /// What a bar's widgets show, read back from them (app.buildToast).
    struct Shown {
        QString name, text;
        int     value = 0, maximum = 0;
    };

    /// `window` owns it and is the window it is anchored to (never the active window: at the bound the open's
    /// dialog closes in the same turn the toast shows).
    BuildToast(QWidget *window, Source source);

    /// The open's dialog is up (true) or has closed (false: one tick at once - the hand-over).
    void setHeld(bool held);
    bool held() const { return mHeld; }
    /// One tick, now (the timer's body).
    void refresh();

    /// One bar per set, in the rows' order.
    static std::vector<Bar> bars(const Rows &rows);
    /// The rows of the last tick, and the bars on screen.
    const Rows &rows() const { return mRows; }
    std::vector<Shown> shown() const;

private:
    void paint(const std::vector<Bar> &bars);

    Source mSource;
    Rows mRows;
    bool mHeld = false;
    QTimer mTick;
    struct BarWidgets {
        QString name;
        QLabel *label = nullptr;
        QProgressBar *bar = nullptr;
    };
    std::vector<BarWidgets> mBars;
};

#endif // JAH_BUILDTOAST_H
