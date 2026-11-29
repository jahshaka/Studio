#include "app/versionsplashscreen.h"
#include "app/gateprogress.h"
#include "ui/style/stylesheet.h"
#include "ui/style/themeroles.h"

#include <QProgressBar>

namespace {
/// WHERE THE STEP LINE AND ITS BAR GO: the free band of the splash's own picture (splashv3.png at its shown 900x506,
/// main.cpp), measured on that picture: its right panel's text column starts at x 560, its last paragraph line ends at
/// row 461, and its grey footer (rows 482-505) carries the copyright line at rows 489-497; the revision message
/// (showMessage, bottom left) sits on the left panel's art, which ends at x 532. So the line goes in the text column
/// between the paragraph and the footer, and the bar along the footer's top edge above the copyright: nothing overlaps.
constexpr int kColumnX = 560, kRightMargin = 14;
constexpr int kLineY = 462, kLineH = 18;
constexpr int kBarY = 483, kBarH = 4;
}   // namespace

VersionSplashScreen::VersionSplashScreen(const QPixmap &pixmap)
    : QSplashScreen{pixmap}
{
    version_label_ = new QLabel(this);

    version_label_->setText("");
    QFont font;
    font.setPointSize(20);
    version_label_->setFont(font);
    version_label_->setStyleSheet(StyleSheet::SplashVersionLabel());
    ThemeRoles::setTone(version_label_, ThemeRoles::Tone::Normal);

    // The startup shader-build line. Its own label rather than showMessage()
    // because showMessage is already taken by the revision string at the bottom
    // left, and a progress counter that erases the build identity every 100 ms
    // is worse than either alone.
    shader_label_ = new QLabel(this);
    shader_label_->setText("");
    QFont small;
    small.setPointSize(11);
    shader_label_->setFont(small);
    shader_label_->setStyleSheet(StyleSheet::SplashShaderLabel());
    ThemeRoles::setTone(shader_label_, ThemeRoles::Tone::Muted);
    shader_label_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    shader_label_->hide();

    // ...and its BAR, a thin one under it.
    shader_bar_ = new QProgressBar(this);
    shader_bar_->setTextVisible(false);
    shader_bar_->hide();
}

VersionSplashScreen::~VersionSplashScreen()
{

}

void VersionSplashScreen::updateVersion(const QString &version)
{
    version_label_->setGeometry(12, 5, width(), 48);

    version_label_->setText(version);

}

void VersionSplashScreen::placeStepLine()
{
    shader_label_->setGeometry(kColumnX, kLineY, width() - kRightMargin - kColumnX, kLineH);
    shader_bar_->setGeometry(kColumnX, kBarY, width() - kRightMargin - kColumnX, kBarH);
}

void VersionSplashScreen::showGateStep(int step, int steps, unsigned landed, unsigned requested, int bar)
{
    placeStepLine();
    const QString line = tr("Compiling shaders \u2014 step %1 of %2").arg(step).arg(steps);
    shader_label_->setText(requested > 0 ? line + tr(" \u2014 %1 of %2").arg(landed).arg(requested) : line);
    shader_label_->show();
    shader_label_->raise();
    shader_bar_->setRange(0, gateprogress::kScale);
    shader_bar_->setValue(bar);
    shader_bar_->show();
    shader_bar_->raise();
}

void VersionSplashScreen::showBusy(const QString &line)
{
    if (line.isEmpty()) { shader_label_->hide(); shader_bar_->hide(); return; }
    placeStepLine();   // where showGateStep says its step
    shader_label_->setText(line);
    shader_label_->show();
    shader_label_->raise();
    shader_bar_->setRange(0, 0);   // busy: one statement has no denominator
    shader_bar_->show();
    shader_bar_->raise();
}
