/***************************************************************************
  menuwindow.h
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

#ifndef MENUWINDOW_H
#define MENUWINDOW_H

#include <QIcon>
#include <QList>
#include <QWidget>

class GameCard;
class GameLauncher;
class QLabel;
class QPushButton;

/// The menu to pick a game from, full-screen. It stays behind the game while
/// one is played, and is back in front once the game is closed. Exit, or
/// Ctrl+Q, leaves it all; F11 switches to a window and back.
class MenuWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MenuWindow(QWidget* parent = nullptr);

    /// a run of data, with a spike in it
    static QIcon appIcon();

protected:
    void closeEvent(QCloseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void play(GameCard* card);
    void gameStarted();
    void gameFinished(bool ok);
    void setCardsEnabled(bool enabled);
    void toggleFullScreen();

    GameLauncher* launcher_;
    QList<GameCard*> cards_;
    GameCard* playing_ = nullptr;
    QLabel* status_;
    QPushButton* exit_;
    bool exitAfterGame_ = false;
};

#endif // MENUWINDOW_H
