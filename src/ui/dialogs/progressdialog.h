/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#ifndef PROGRESSDIALOG_H
#define PROGRESSDIALOG_H

#include <QDialog>

namespace Ui {
    class ProgressDialog;
}

class ProgressDialog : public QDialog
{
    Q_OBJECT

public:
    ProgressDialog(QWidget *parent = nullptr);
    ~ProgressDialog();

    /// True after the user pressed Cancel (or Esc) — the accessor the import
    /// pipeline's ImportProgressFn contract was missing. Sticky until
    /// resetCancel().
    bool wasCanceled() const { return mCanceled; }

public slots:
    void setLabelText(const QString&);
    /// The secondary, dimmer line under the title ("Extracting textures (3/12)…").
    void setStageText(const QString&);
    void setRange(int, int);
    void setValue(int);
	void setValueAndText(int value, QString text);
    void reset();
    /// Clear the cancel latch and restore the Cancel button for a new run.
    void resetCancel();
    /// Show/hide the Cancel button (rows that cannot cancel hide it).
    void setCancelVisible(bool visible);

    /// Legacy SYNCHRONOUS flows only (scene open, graph load): repaint by
    /// pumping the event loop from the setters, the way this dialog always
    /// did when its callers blocked the UI thread.
    ///
    /// OFF by default, and it must stay off for the threaded import: a pump
    /// from inside AssetImportService::commit re-enters the loop, delivers
    /// the batch's finished() signal, and the handler's deleteLater destroys
    /// the ImportBatchRunner underneath the running commit — which then
    /// emits on freed memory (exit-time SIGSEGV while quitting mid-import).
    void setPumpsEventLoop(bool pumps) { mPumps = pumps; }

    /// THE OPEN's ONE BLOCKING DIALOG (SHADER-SYSTEM-1 7.3): true makes it APPLICATION-MODAL, centred on its
    /// window, and shows it; false gives the other flows (the import) their non-modal dialog back. The modality is
    /// set while the dialog is HIDDEN (Qt applies a window's modality when it is shown). Never exec().
    void setOpenModal(bool modal);

signals:
    /// The user asked to cancel (button or Esc). Emitted once per latch.
    void canceled();

protected:
    /// Esc lands here on a QDialog — treat it as Cancel, never a silent close.
    void reject() override;
    /// Belt-and-braces against the page-switch native-window desync: Qt can
    /// believe this dialog hidden while its X window stays mapped (the ghost
    /// dialog on the desktop). Force the native window down on every hide.
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
private:
    /// Unconditionally tear down the native window (see .cpp).
    void dropNativeWindow();
public:

private:
    Ui::ProgressDialog *ui;
    bool mCanceled = false;
    bool mPumps = false;   // see setPumpsEventLoop
};

#endif // PROGRESSDIALOG_H
