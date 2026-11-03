/***************************************************************************
  fluxrunwindow.cpp
  -------------------
  Copyright © 2026,      ETH Zurich, Jonathan Muller

  This file is part of EddyFlow®.

  EddyFlow (TM) is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version. You should have received a copy
  of the GNU General Public License along with EddyFlow (R). If not,
  see <http://www.gnu.org/licenses/>.

  EddyFlow® is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
****************************************************************************/

#include "fluxrunwindow.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QShortcut>
#include <QVBoxLayout>

#include <array>
#include <utility>

#include "fluxrunner.h"
#include "gameaudio.h"

namespace {

// the palette and frame of the EddyFlow view-toolbar icons (img/view_toolbar)
const QColor ICON_GREY(102, 102, 102);
const QColor ICON_GREEN(118, 189, 29);
const QSize ICON_SIZE(42, 40);
const QRectF ICON_FRAME(5.5, 8.5, 31, 24);

// the EasterEggPage's tab icon (eastereggpage.cpp), at 2x detail
QPixmap paintRunnerIcon(int scale)
{
    QPixmap pixmap(ICON_SIZE * scale);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(scale, scale);

    p.setPen(QPen(ICON_GREY, 1.0));
    p.setBrush(Qt::white);
    p.drawRect(ICON_FRAME);

    const qreal bottom = ICON_FRAME.bottom();
    p.setPen(Qt::NoPen);
    p.setBrush(ICON_GREEN);
    const std::array<std::pair<qreal, qreal>, 6> bars { {
        { 7.0, 6.0 }, { 11.0, 8.0 }, { 15.0, 7.0 }, { 23.0, 9.0 }, { 27.0, 12.0 }, { 31.0, 8.0 }
    } };
    for (const auto& bar : bars)
        p.drawRect(QRectF(bar.first, bottom - bar.second, 3.5, bar.second));

    // the jump's arc and the tower it ends at
    p.setPen(QPen(ICON_GREY, 0.5, Qt::DashLine));
    p.setBrush(Qt::NoBrush);
    QPainterPath arc;
    arc.moveTo(16.5, bottom - 8.0);
    arc.quadTo(21.0, 8.5, 25.0, bottom - 10.0);
    p.drawPath(arc);
    p.setPen(QPen(ICON_GREY, 0.6));
    p.drawLine(QPointF(35.0, bottom - 8.0), QPointF(35.0, 13.0));
    p.setPen(Qt::NoPen);
    p.setBrush(ICON_GREEN);
    p.drawPolygon(QPolygonF { { 35.0, 13.0 }, { 32.2, 14.2 }, { 35.0, 15.4 } });

    p.setPen(QPen(ICON_GREY, 1.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(ICON_GREY);
    p.drawEllipse(QPointF(21.0, 14.5), 1.8, 1.8);
    p.drawLine(QPointF(21.0, 16.5), QPointF(21.0, 21.0));
    p.drawLine(QPointF(21.0, 21.0), QPointF(19.0, 23.5));
    p.drawLine(QPointF(21.0, 21.0), QPointF(23.5, 22.5));
    p.drawLine(QPointF(21.0, 17.5), QPointF(18.5, 16.5));
    p.drawLine(QPointF(21.0, 17.5), QPointF(23.5, 16.0));
    return pixmap;
}

} // namespace

FluxRunWindow::FluxRunWindow(QWidget *parent) :
    QWidget(parent),
    panel_(new FluxRunnerPanel)
{
    setWindowTitle(QStringLiteral("Super Flux Run"));
    setWindowIcon(appIcon());

    connect(panel_, &FluxRunnerPanel::quitRequested, this, &QWidget::close);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(panel_);

    //> The game takes Esc for pause while a run is on (its ShortcutOverride),
    //> so this one only fires on the menu.
    auto fullScreen = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(fullScreen, &QShortcut::activated, this, &FluxRunWindow::toggleFullScreen);
    auto quit = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this);
    connect(quit, &QShortcut::activated, this, &QWidget::close);
    auto esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, &FluxRunWindow::escape);
    auto mute = new QShortcut(QKeySequence(Qt::Key_M), this);
    connect(mute, &QShortcut::activated, this, []()
    {
        GameAudio::instance().setMuted(!GameAudio::instance().muted());
    });
}

QIcon FluxRunWindow::appIcon()
{
    QIcon icon;
    for (int scale : { 1, 2, 4, 6 })
        icon.addPixmap(paintRunnerIcon(scale));
    return icon;
}

void FluxRunWindow::useKinect()
{
    panel_->useKinect();
}

void FluxRunWindow::toggleFullScreen()
{
    if (isFullScreen())
        showMaximized();
    else
        showFullScreen();
}

void FluxRunWindow::escape()
{
    if (panel_->atIntro())
        close();
    else
        panel_->reset();
}
