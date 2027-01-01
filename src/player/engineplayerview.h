#ifndef ENGINEPLAYERVIEW_H
#define ENGINEPLAYERVIEW_H

// EnginePlayerView — the player page's view on the engine (plan step 11).
//
// An EngineViewWidget wrapping an EnginePlayerScene: the engine renders into
// this widget's native window from the player's own engine Scene, which mirrors
// the same document the editor viewport shows. Input goes to PlayBack exactly as
// PlayerView forwards it. Syncs on EngineRenderDriver::beforeFrame and renders
// only while the page is shown (View::setEnabled). Never includes Ogre or GL.
#include <memory>
#include <QPointer>
#include "player/iplayerhost.h"
#include "viewport/engineviewwidget.h"
#include "irisgl/irisglfwd.h"
#include "jahshaka/engine/Engine.h"

class EngineRenderDriver;
class EnginePlayerScene;
class IEditorViewport;

class EnginePlayerView : public EngineViewWidget, public IPlayerHost
{
    Q_OBJECT
public:
    EnginePlayerView(const std::shared_ptr<jahshaka::engine::Engine> &engine,
                     EngineRenderDriver *driver, QWidget *parent = nullptr);
    ~EnginePlayerView() override;

    QWidget *asWidget() { return this; }
    void setScene(iris::ScenePtr scene);
    /// The page is being entered: bind this view to the EDITOR'S engine scene
    /// (the one scene, lane PLAYER-1), remember the camera, take the editor's
    /// viewpoint and start drawing.
    ///
    /// FALSE MEANS NOTHING HAPPENED (SMOKE-FIX-1): there is no view, or the
    /// editor's scene could not be had, so the player is left exactly as it was
    /// and `why` says which — a page that cannot draw refuses instead of
    /// showing an enabled View with no scene, which presents nothing at all and
    /// leaves the previous page's pixels on the screen.
    bool start(QString *why = nullptr);
    void end();

    // ---- IPlayerHost (verb-coverage audit F1) ----------------------------
    bool isScenePlaying() override;
    const PlayBack *playBack() const override;
    void playScene() override;
    void stopScene() override;
    bool isPlayerActive() const override { return mActive; }
    QImage takePlayerScreenshot(int width, int height, int grade) override;
    void requestPlayerScreenshot(int width, int height, int grade, std::function<void(const QImage &)> done) override;
    QVariantMap playerCameraReport() const override;
    bool stepPlayerFrames(int n, float dt) override;
    bool canBeginPlayerVr(QString *why) const override;
    bool beginPlayerVr(const QVariantMap &options, QString *error) override;
    void endPlayerVr() override;
    /// The Player's VR session must end BEFORE the engine scene it is bound
    /// to is destroyed (a project close or an open-in-place): the shell calls
    /// this ahead of removeScene(). A no-op when no session is running.
    void endVrForSceneClose();
    bool isPlayerVrActive() const override;
    QVariantMap playerVrReport() const override;
    bool movePlayerVr(const flystep::Keys &keys, float seconds) override;
    bool recenterPlayerVr() override;

    EnginePlayerScene *playerScene() const { return mScene.get(); }

protected:
    /// EngineViewWidget: the View dies one line after this — the scene must
    /// forget it while the pointer is still valid (same fix as the previews).
    void viewAboutToBeDestroyed() override;

public:

    /// The editor viewport, when one exists (the play camera is the editor
    /// camera and PlayBack falls back to the shared document through it).
    /// Wired by the shell; null in headless runs. Was UiManager::sceneViewWidget.
    void setEditorViewport(IEditorViewport *viewport);
    /// Hands the EDITOR'S engine Scene and SceneMirror to the player scene
    /// (lane PLAYER-1: there is one of each). Idempotent, cheap, and called at
    /// every edge that can precede a frame — the viewport may not have built
    /// them yet when this view is wired up.
    ///
    /// `buildIfMissing` asks the viewport to BUILD that scene if nothing has
    /// yet (IEditorViewport::ensureEngineScene) — true only on the edges that
    /// mean this page is really being used (shown, entered, screenshotted,
    /// stepped, worn), never at wiring time and never per frame. See the
    /// definition for why that distinction is load-bearing.
    void adoptEditorScene(bool buildIfMissing = false);

    /// Steps the player and pushes document -> engine. Called before every frame.
    void syncFrame();

protected:
    void showEvent(QShowEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void keyReleaseEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    /// Withholds the bound gameplay keys from the window shortcuts while the
    /// player page is playing (AVATAR_LOCOMOTION_SPEC §8.3). NEW in Stage 1 —
    /// this class had no event() override before.
    bool event(QEvent *) override;

private:
    /// The editor viewport's camera, when there is one: the play camera is the
    /// editor camera (legacy rule), and the editor and player share the document.
    iris::CameraNodePtr editorCamera() const;
    /// The camera the EDITOR VIEW renders through — the explorer, or the scene
    /// camera it is piloting (PLAYER-SPAWN-1 rule 1; see the definition).
    iris::CameraNodePtr editorViewCamera() const;

    std::shared_ptr<jahshaka::engine::Engine> mEngine;
    /// A QPointer: the render driver dies before the widget tree at quit
    /// (EngineHost::shutdown step 4, widgets step 5) and this is read during
    /// teardown — see enginesceneviewport.h for the abort it caused.
    QPointer<EngineRenderDriver> mDriver;
    std::unique_ptr<EnginePlayerScene> mScene;
    IEditorViewport *mEditorViewport = nullptr;
    iris::ScenePtr mDocument;
    bool mActive = false;
};

#endif // ENGINEPLAYERVIEW_H
