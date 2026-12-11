/***************************************************************************
  menuwindow.cpp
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

#include "menuwindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

#include "gamecard.h"
#include "gamelauncher.h"

MenuWindow::MenuWindow(QWidget *parent) :
    QWidget(parent),
    launcher_(new GameLauncher(this)),
    status_(new QLabel),
    exit_(new QPushButton(tr("Exit")))
{
    setWindowTitle(QStringLiteral("Eddy Games"));
    setWindowIcon(appIcon());

    auto title = new QLabel(QStringLiteral("Eddy Games"));
    title->setAlignment(Qt::AlignCenter);
    QFont big = title->font();
    big.setPointSizeF(2.6 * big.pointSizeF());
    big.setBold(true);
    title->setFont(big);
    auto pick = new QLabel(tr("Pick a game"));
    pick->setAlignment(Qt::AlignCenter);

    cards_ = {
        new GameCard(QStringLiteral("FluxRun"), QStringLiteral("Flux Run"),
                     tr("Run across a week of raw data to the flux tower, before the deadline."),
                     QStringLiteral(":/img/flux_run.png")),
        new GameCard(QStringLiteral("DespikingArena"), QStringLiteral("Despiking Arena"),
                     tr("Shoot the spike demons before they escape into your w′ series."),
                     QStringLiteral(":/img/despiking_arena.png"))
    };
    auto cardRow = new QHBoxLayout;
    cardRow->setSpacing(2 * fontMetrics().height());
    cardRow->addStretch(1);
    for (GameCard* card : std::as_const(cards_))
    {
        card->setMaximumWidth(34 * fontMetrics().height());
        cardRow->addWidget(card, 10, Qt::AlignTop);
        connect(card, &QAbstractButton::clicked, this, [this, card]() { play(card); });
    }
    cardRow->addStretch(1);

    // always as tall as a line, so nothing jumps when it says something
    status_->setAlignment(Qt::AlignCenter);
    status_->setMinimumHeight(fontMetrics().height());
    exit_->setProperty("commonButton2", true);
    connect(exit_, &QPushButton::clicked, this, &QWidget::close);
    auto exitRow = new QHBoxLayout;
    exitRow->addStretch(1);
    exitRow->addWidget(exit_);
    exitRow->addStretch(1);
    auto keys = new QLabel(tr("← → to choose, Enter to play · F11 window or full screen · Ctrl+Q exits"));
    keys->setObjectName(QStringLiteral("footer"));
    keys->setAlignment(Qt::AlignCenter);

    auto layout = new QVBoxLayout(this);
    layout->setSpacing(fontMetrics().height());
    layout->addStretch(2);
    layout->addWidget(title);
    layout->addWidget(pick);
    layout->addLayout(cardRow);
    layout->addWidget(status_);
    layout->addLayout(exitRow);
    layout->addWidget(keys);
    layout->addStretch(3);

    //> Not Esc: it closes a game, and pressed once too often it would close
    //> the menu behind it too.
    auto quit = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this);
    quit->setAutoRepeat(false);
    connect(quit, &QShortcut::activated, this, &QWidget::close);
    auto fullScreen = new QShortcut(QKeySequence(Qt::Key_F11), this);
    fullScreen->setAutoRepeat(false);
    connect(fullScreen, &QShortcut::activated, this, &MenuWindow::toggleFullScreen);

    connect(launcher_, &GameLauncher::started, this, &MenuWindow::gameStarted);
    connect(launcher_, &GameLauncher::finished, this, &MenuWindow::gameFinished);
    cards_.first()->setFocus();
}

QIcon MenuWindow::appIcon()
{
    QIcon icon;
    for (int scale : { 1, 2, 4, 8 })
    {
        QPixmap pixmap(32 * scale, 32 * scale);
        pixmap.fill(Qt::transparent);
        QPainter p(&pixmap);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(scale, scale);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(24, 26, 32));
        p.drawRoundedRect(QRectF(0, 0, 32, 32), 5, 5);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(120, 220, 100), 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(QPolygonF { { 4, 21 }, { 7, 17 }, { 10, 23 }, { 13, 19 }, { 16, 22 } });
        p.drawPolyline(QPolygonF { { 16, 22 }, { 22, 20 }, { 25, 24 }, { 28, 18 } });
        p.setPen(QPen(QColor(230, 60, 50), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(18.5, 21), QPointF(18.5, 9));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(230, 60, 50));
        p.drawEllipse(QPointF(18.5, 8), 3.4, 3.4);
        p.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

void MenuWindow::play(GameCard *card)
{
    if (launcher_->isRunning())
        return;
    const QString exe = GameLauncher::find(card->name());
    if (exe.isEmpty())
    {
        status_->setText(tr("%1 was not found: the folder %2 belongs beside this menu.")
                             .arg(card->text(), card->name()));
        return;
    }
    playing_ = card;
    setCardsEnabled(false);
    status_->setText(tr("Starting %1…").arg(card->text()));
    launcher_->start(exe);
}

void MenuWindow::gameStarted()
{
    status_->setText(tr("%1 is running. Close it to come back here.").arg(playing_->text()));
}

void MenuWindow::gameFinished(bool ok)
{
    if (exitAfterGame_)
    {
        QApplication::quit();
        return;
    }
    setCardsEnabled(true);
    status_->setText(ok ? QString() : tr("%1 stopped unexpectedly.").arg(playing_->text()));
    // back in front, as it was, with the same game chosen
    if (isMinimized())
        setWindowState(windowState() & ~Qt::WindowMinimized);
    raise();
    activateWindow();
    playing_->setFocus(Qt::OtherFocusReason);
    playing_ = nullptr;
}

void MenuWindow::setCardsEnabled(bool enabled)
{
    for (GameCard* card : std::as_const(cards_))
        card->setEnabled(enabled);
}

void MenuWindow::toggleFullScreen()
{
    if (isFullScreen())
        showMaximized();
    else
        showFullScreen();
}

void MenuWindow::closeEvent(QCloseEvent *event)
{
    // a game being played is left alone: the menu goes now, and the program
    // with the game
    if (launcher_->isRunning())
    {
        exitAfterGame_ = true;
        event->ignore();
        hide();
        return;
    }
    QWidget::closeEvent(event);
}

// Enter presses what has the focus, as Space does
void MenuWindow::keyPressEvent(QKeyEvent *event)
{
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && !event->isAutoRepeat())
    {
        if (auto button = qobject_cast<QAbstractButton*>(focusWidget()))
        {
            button->click();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}
