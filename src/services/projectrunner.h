/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef PROJECTRUNNER_H
#define PROJECTRUNNER_H

// ProjectRunner — THE OPEN, THE CREATE AND THE CLOSE OF A WORLD, AS A RUNNER
// (D10-SHELL-MODULES; the ProjectService's runner).
//
// A world arrives in STAGES — the cover and the teardown of the previous world,
// the document read (its model parses on a worker, OPEN-ASSIMP-1), the bind to
// the viewports and the panels, the panels' rebuild, the uploads behind the
// cover, the reveal — and leaves through one close. This class owns the ORDER,
// the slices (services/sceneopenrunner.h: one stage per event-loop turn, a
// frame at every boundary), the budgets, the prewarm and the drains that keep
// two worlds from interleaving through one set of slices. What only the window
// can do — bind a scene to its panels, switch its page, dress its toolbar —
// is the Host's, so the order is written once and the shell keeps only the
// stage bodies.
//
// ORDER MATTERS HERE (the viewport desktop-bleed defect, 2026-09-03; SHADER-SYSTEM-1
// 7.3). The document read, the session registrations, the bind and the uploads
// happen while the desktop page is still what the user sees; the page switches
// at the open's STEP START, and from the open's first line to THE REVEAL the
// viewport wears a BLACK cover — an overlay the ENGINE draws into the frame it
// was going to present anyway (irisgl/engine/src/OgreOverlayHud.cpp) — under ONE
// application-modal dialog. THE REVEAL (services/opendialog.h) is the step's
// end: the set landed, or the 5-s bound; the cover drops, the dialog closes and
// the Player plays.
//
// The synchronous open and the threaded one call exactly the same stages, in
// exactly the same order — that is what keeps `project.open()` and every
// headless script behaving as they always did.

#include <QObject>
#include <QPointer>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

#include "irisgl/irisglfwd.h"
#include "irisgl/import/meshprewarm.h"
#include "jahshaka/engine/Shaders.h"
#include "services/closeunsaved.h"
#include "services/opendialog.h"
#include "services/openreads.h"
#include "services/projectassets.h"
#include "services/scenetemplate.h"

class Database;
class EditorData;
class IEditorViewport;
class Project;
class ProjectArchiver;
class ProjectService;
class SceneOpenRunner;

class ProjectRunner : public QObject
{
    Q_OBJECT
public:
    /// THE WINDOW'S HALF of a world arriving and leaving (the shell implements it).
    class Host
    {
    public:
        virtual ~Host() = default;
        /// The previous world's teardown under the cover (the load-in-place path).
        virtual void teardownWorld() = 0;
        /// The world read from the project row, bound to the viewports and the
        /// panels that follow the scene; `editorData` is the scene's saved
        /// editor state (null for none), handed over: the editor viewport owns it.
        virtual void bindWorld(const iris::ScenePtr &scene, std::unique_ptr<EditorData> editorData,
                               bool playMode) = 0;
        /// A brand-new world (a create), bound the same way at the defaults.
        virtual void bindNewWorld(const iris::ScenePtr &scene) = 0;
        /// The new world of a create: the template's document.
        virtual iris::ScenePtr createWorld(SceneTemplate kind) = 0;
        /// The asset panel rebuilt for the world; `fresh` = a create's (its
        /// undo history starts empty and the title follows).
        virtual void buildPanels(bool fresh) = 0;
        /// The page switch (the Editor, or the Player begun but not playing) and
        /// the root selection, under the open's black cover: an interactive open's
        /// at its step's START (SHADER-SYSTEM-1 7.3), the blocking open's at its
        /// end. False when the editor's view could not be created (the window was
        /// sent back to the Desktop).
        virtual bool enterWorld(bool playMode) = 0;
        /// THE REVEAL (SHADER-SYSTEM-1 7.3): the open's dialog closes and, in the
        /// Player, the scene plays. After enterWorld; the cover is the viewport's
        /// (IEditorViewport::endSceneLoad).
        virtual void revealWorld() = 0;
        /// The first thing a close does, BEFORE the drain of an open in flight
        /// (the hover preview's borrowed material goes back first).
        virtual void prepareClose() = 0;
        /// The close's whole teardown, the open's drain already done.
        /// `reopenInPlace` = the first half of an open: the page stays. Unsaved
        /// changes are settled FIRST, by `unsaved` (services/closeunsaved.h): false
        /// = the close was refused (or cancelled) and the world is untouched,
        /// `whyOut` saying why.
        virtual bool closeWorld(bool reopenInPlace, CloseUnsaved unsaved, QString *whyOut) = 0;
        /// The open's blocking dialog: its bar (services/opendialog.h) and line.
        virtual void showOpenProgress(int percent, const QString &text) = 0;
        virtual void hideOpenProgress() = 0;
        /// A REFUSED OPEN (STUDIO-HYGIENE-1): the window lands on the Desktop and
        /// says `text` (a box for a person, a log line for a driven run).
        virtual void showOpenRefusal(const QString &text) = 0;
        /// The open world's force save (autosave), for an export of it. False when
        /// the save failed (the save door has told the user).
        virtual bool saveOpenWorld() = 0;
        /// The world that is bound to the window, or null.
        virtual iris::ScenePtr openWorld() const = 0;
    };

    ProjectRunner(Database *db, Project *project, ProjectService *projectService,
                  IEditorViewport *viewport, Host *host, QObject *parent = nullptr);
    ~ProjectRunner() override;

    // ---- the open ----------------------------------------------------------
    /// The BLOCKING open: returns with the world open, which is the contract
    /// `project.open()` and every headless script are written against. Its
    /// MODEL PARSES run on a worker while this thread pumps (OPEN-ASSIMP-1).
    void open(bool playMode);
    /// The RESPONSIVE open: the same worker parse, and the install run one
    /// slice per event-loop turn so the window keeps pumping. Returns at once.
    void openAsync(bool playMode);
    /// True while an asynchronous open (or create) is in flight.
    bool isOpening() const;
    /// WHY THE LAST OPEN WAS REFUSED, in the user's words — "" unless the most
    /// recent open (either route) was refused. THE ONE SENTENCE: the verb's
    /// error, the tile's and the import's box all carry it (refuseOpen).
    QString openRefusal() const { return mOpenRefusal; }
    /// Runs an in-flight threaded open TO COMPLETION before the caller does
    /// anything else, with the event loop pumped (user input excluded). A
    /// caller about to close the project and point it at another world MUST
    /// call this FIRST. True when nothing is (or is still) in flight.
    bool waitForOpen();
    /// The open's slice-boundary counters (lane OPEN-FRAMES-1, app.openStats).
    unsigned sliceBoundaries() const;
    unsigned sliceBoundaryFrames() const { return mSliceBoundaryFrames; }
    /// The open's dialog as it last showed (SHADER-SYSTEM-1 7.3, app.openStats).
    opendialog::State openDialog() const { return mDialog; }
    /// THE OPEN's BOUND in force, ms (opendialog::kBoundMs unless app.openBound set another: a development build's).
    long long openBoundMs() const { return mOpenClock.boundMs; }
    void setOpenBoundMs(long long ms) { mOpenClock.boundMs = ms; }

    // ---- the create ----------------------------------------------------------
    /// Creates the world of the project `guid` (a row createProjectShell has
    /// just made): closes the world that is open — its autosave lands in ITS
    /// OWN row — then points the current project at `guid` and runs the create.
    void create(const QString &guid, const QString &filename, const QString &projectPath,
                SceneTemplate kind);
    /// THE SAME CREATE, WITHOUT THE DRAIN (project.createAsync).
    void createAsync(const QString &guid, const QString &filename, const QString &projectPath,
                     SceneTemplate kind);

    // ---- the close -----------------------------------------------------------
    /// WHAT A CLOSE IS FOR (VIEW-REBUILD-1, 2026-09-21).
    ///
    /// `reopenInPlace` false is a close the user asked for: the world goes and
    /// the window lands on the Desktop, which is the only page left that means
    /// anything.
    ///
    /// `reopenInPlace` true is the FIRST HALF OF AN OPEN — every close-then-open
    /// caller (project.open, project.openAsync, a desktop tile, the
    /// import-and-open) tears the current world down through this same function
    /// before pointing the project at the next one. Measured on the rig
    /// (spikes/view-rebuild-1/): the space switch that ends a Desktop close hid
    /// the editor PAGE — a native X ancestor of the viewport's own window,
    /// because Qt gives every ancestor of a WA_NativeWindow widget a window of
    /// its own — so the viewport was UNVIEWABLE for 499-2,973 ms of an open in
    /// place, its rect walked five times as the docks came back, and nothing
    /// the engine drew (a cover, STALE-VIEW-1's background, the first frame of
    /// the new world) could reach a window that is not on screen. The user saw
    /// the app's watermark. The teardown is identical either way; only the page
    /// stays.
    ///
    /// An open in flight is drained first, then the host's teardown runs.
    bool close(bool reopenInPlace, CloseUnsaved unsaved, QString *whyOut = nullptr);

    // ---- the export ----------------------------------------------------------
    /// THE ONE EXPORT OF A PROJECT BY GUID (threaded, the window's archiver):
    /// what the tile's Export and `desktop.exportTile` both run. Reads the
    /// project's ROW; the current project, the open world and its autosave are
    /// untouched — except that exporting the project that IS open first saves
    /// it, so the archive carries what is on screen. False (and `why`) when an
    /// archive operation is already running or the project is unknown.
    bool startExport(const QString &guid, const QString &zipPath, QString *why = nullptr);
    /// The progress dialog's Cancel.
    void cancelExport();

    // ---- teardown ------------------------------------------------------------
    /// The window close's settle: finish within the budget, then abandon.
    void settle(int budgetMs);
    /// Step 2 of the shutdown order: abort, then join. False = did not stop.
    bool stop(int budgetMs);

signals:
    /// An export is under way (the shell puts its progress up).
    void exportStarted();
    void exportProgress(int percent, const QString &text);
    /// `ok` false with `error` when it failed; `canceled` when the user stopped it.
    void exportFinished(bool canceled, bool ok, const QString &error);

private:
    void startRunnerIfNeeded();
    void startOpenRun(bool playMode);
    /// The open's and the create's step slice turn (SHADER-SYSTEM-1 7.1; IEditorViewport::stepOpen): its first turn
    /// enters the world under the cover, its last is THE REVEAL (7.3: the set landed or the bound).
    std::function<bool()> openStepTurn(bool playMode);
    /// The dialog's bar: a slice's line (opendialog::slicePercent), a step turn's (the Materials batch). Nothing
    /// after the reveal: the dialog is closed.
    void showSliceProgress(int percent, const QString &text);
    void showStepProgress();
    /// A run's start: the dialog's state, its rows and the reveal reset.
    void resetDialog();
    void startCreateRun(const QString &guid, const QString &filename, const QString &projectPath,
                        SceneTemplate kind);
    void stageBegin();
    void stageRead(const iris::MeshPrewarmPtr &prewarm, const openreads::Reads &reads);
    void stageBind(bool playMode);
    /// The page switch under the cover (Host::enterWorld); false = the view could not be created.
    bool stageEnter(bool playMode);
    /// THE REVEAL: the cover drops (IEditorViewport::endSceneLoad), the dialog closes and the Player plays.
    void stageReveal();
    /// The run's last slice: the bake scope closes (after an entered world) and the ledger ends.
    void stageEnd();
    /// The session registration from the worker's rows (OPEN-PATH-1): begin takes the rows, each step
    /// builds entries until `budgetMs` has gone (-1 = all of them) and answers whether it is done.
    void stageRegistrationsBegin(const openreads::Reads &reads);
    bool stageRegistrationsStep(qint64 budgetMs);
    /// The blocking open's reads and bake reads, on workers while this thread pumps.
    iris::MeshPrewarmPtr prewarmModelsPumped(openreads::Reads &reads);
    /// THE REFUSAL, BEFORE stageBegin on both routes (so nothing the open owns is
    /// torn down): true when `reads` refuse the scene — the run abandoned, its
    /// ledger ended, openRefusal() set and the host told.
    bool refuseOpen(const openreads::Reads &reads);
    void runPumped(const std::function<void()> &work);

    Database *mDb = nullptr;
    Project *mProject = nullptr;
    ProjectService *mProjectService = nullptr;
    IEditorViewport *mViewport = nullptr;
    Host *mHost = nullptr;
    SceneOpenRunner *mRunner = nullptr;
    /// Counted here rather than in the runner because only the shell's
    /// viewport knows whether it drew.
    unsigned mSliceBoundaryFrames = 0;
    /// THE OPEN's DIALOG (7.3): what it shows, the caller's previous rows (buildProgressRows' prev), the bound's
    /// clock, whether the world was entered and whether it revealed.
    opendialog::State mDialog;
    std::vector<jahshaka::engine::BuildProgressRow> mDialogRows;
    opendialog::OpenClock mOpenClock;
    bool mEntered = false;
    bool mRevealed = false;
    QString mOpenRefusal;
    iris::ScenePtr mPendingScene;
    /// The session rows being registered and the next one (stageRegistrationsStep).
    QVector<ProjectAssets::SessionRow> mSessionRows;
    int mSessionAt = 0;
    std::unique_ptr<EditorData> mPendingEditorData;
    /// The THREADED project-archive export (STABILITY_PROGRAM_SPEC Lane 4).
    /// Created on first use; the shutdown order's step 2 cancels and joins it
    /// (ProjectArchiver::shutdownArchives).
    ProjectArchiver *mArchiver = nullptr;
    /// The archiver's export target: a Project naming the row being exported,
    /// never the live one (an export used to re-point the live project).
    std::unique_ptr<Project> mExportTarget;
};

#endif // PROJECTRUNNER_H
