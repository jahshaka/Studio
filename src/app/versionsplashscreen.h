#ifndef VERSIONSPLASHSCREEN_H
#define VERSIONSPLASHSCREEN_H

#include <QSplashScreen>
#include <QLabel>

class QProgressBar;

class VersionSplashScreen : public QSplashScreen
{
    Q_OBJECT
public:
    explicit VersionSplashScreen(const QPixmap &pixmap = QPixmap());
    ~VersionSplashScreen();

    void updateVersion(const QString& version);

    /// The startup shader build, shown on the splash while it runs
    /// (SHADER_CACHE_SPEC — owner decision 2026-09-04: shader compilation at
    /// startup happens behind the launch screen, never behind the live UI).
    /// Shown as a BAR and the line "Preparing shaders — N of M", the whole
    /// gate's landed of requested ("Preparing shaders…" before its first
    /// request; the owner's wording, 2026-11-29; SHADER-SYSTEM-1 7.2;
    /// SHADER-WARM-2, the owner: "a dialog with a progress bar so the user knows
    /// what's happening"). `bar` is the gate's bar (app/gateprogress.h, of
    /// gateprogress::kScale). The line is hidden again by showBusy(QString()).
    void showGateProgress(unsigned landed, unsigned requested, int bar);
    /// A one-time step the startup waits on, said in plain words on the same line, its BAR a busy bar (the
    /// library's index build: LARGE-LIBRARY-1). An empty line hides them again.
    void showBusy(const QString &line);

signals:

private:
    /// The step line and its bar in the splash picture's free band (the .cpp's kColumnX..: nothing overlaps its text).
    void placeStepLine();

    QLabel* version_label_ = nullptr;
    QLabel* shader_label_ = nullptr;
    QProgressBar* shader_bar_ = nullptr;
};

#endif // VERSIONSPLASHSCREEN_H
