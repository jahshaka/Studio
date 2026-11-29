/**************************************************************************
This file is part of JahshakaVR, VR Authoring Toolkit
http://www.jahshaka.com
Copyright (c) 2016-2026 EXEDOS LLC (www.exedos.com)

This is free software: you may copy, redistribute
and/or modify it under the terms of the MIT License

For more information see the LICENSE file
*************************************************************************/

#include "ui/dialogs/buildtoast.h"

#include <QProgressBar>

#include <algorithm>

namespace {
/// The tick: the toolbar indicator's 4 Hz, moved here (a read of the last published frame).
constexpr int kTickMs = 250;
}

BuildToast::BuildToast(QWidget *window, Source source) : Toast(window), mSource(std::move(source))
{
	setObjectName(QStringLiteral("BuildToast"));
	caption->setText(tr("Building in the background"));
	info->hide();
	setAnchor(Anchor::WindowTopLeft);
	if (!mSource) return;
	mTick.setInterval(kTickMs);
	connect(&mTick, &QTimer::timeout, this, &BuildToast::refresh);
	mTick.start();
}

void BuildToast::setHeld(bool held)
{
	if (mHeld == held) return;
	mHeld = held;
	refresh();
}

std::vector<BuildToast::Bar> BuildToast::bars(const Rows &rows)
{
	std::vector<Bar> out;
	for (const jahshaka::engine::BuildProgressRow &r : rows) {
		const QString name = QString::fromStdString(r.name);
		auto it = std::find_if(out.begin(), out.end(), [&](const Bar &b) { return b.name == name; });
		if (it == out.end()) {
			out.push_back(Bar{ name });
			it = out.end() - 1;
		}
		it->landed += r.landed;
		it->total += r.total;
		// the set's remaining: each row's is max(its total - landed, the set's inFlight), so the larger of the rows'
		// and of the summed total - landed is the never-zero rule over the set's batches together
		it->remaining = std::max({ it->remaining, r.remaining, it->total - std::min(it->landed, it->total) });
		it->done = it->done && r.done();
	}
	return out;
}

void BuildToast::refresh()
{
	mRows = mSource ? mSource(mRows) : Rows();
	const std::vector<Bar> b = bars(mRows);
	QWidget *owner = ownerWindow();
	// HIDDEN AT ZERO WORK, while the open's dialog speaks, and while its window is not on screen (the startup gate's
	// splash, a minimised window): a top-level stays on top of whatever is there
	if (b.empty() || mHeld || !owner || !owner->isVisible() || owner->isMinimized()) {
		if (isVisible()) hide();
		return;
	}
	paint(b);
	if (!isVisible()) show();
}

void BuildToast::paint(const std::vector<Bar> &bars)
{
	bool same = bars.size() == mBars.size();
	for (size_t i = 0; same && i < bars.size(); ++i) same = bars[i].name == mBars[i].name;
	if (!same) {
		// THE SETS CHANGED: the rows are rebuilt (retired ones deleteLater), never from showEvent
		for (BarWidgets &w : mBars) {
			for (QWidget *old : { static_cast<QWidget *>(w.label), static_cast<QWidget *>(w.bar) }) {
				toastLayout->removeWidget(old);
				old->hide();
				old->deleteLater();
			}
		}
		mBars.clear();
		for (const Bar &b : bars) {
			BarWidgets w{ b.name, new QLabel(this), new QProgressBar(this) };
			w.bar->setTextVisible(false);
			w.bar->setMinimumWidth(w.label->fontMetrics().averageCharWidth() * 32);
			toastLayout->addWidget(w.label);
			toastLayout->addWidget(w.bar);
			mBars.push_back(w);
		}
	}
	for (size_t i = 0; i < bars.size(); ++i) {
		const Bar &b = bars[i];
		BarWidgets &w = mBars[i];
		w.label->setText(b.done ? tr("%1 — done").arg(b.name) : tr("%1 — %2 left").arg(b.name).arg(b.remaining));
		w.bar->setRange(0, int(b.total));   // 0 of 0: the busy bar, work in flight before its batch counts it
		w.bar->setValue(int(b.landed));
	}
	if (!same) {
		adjustSize();
		if (isVisible()) reposition();
	}
}

std::vector<BuildToast::Shown> BuildToast::shown() const
{
	std::vector<Shown> out;
	for (const BarWidgets &w : mBars) out.push_back(Shown{ w.name, w.label->text(), w.bar->value(), w.bar->maximum() });
	return out;
}
