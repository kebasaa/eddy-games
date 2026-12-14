/***************************************************************************
  despikingarenawindow.h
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

#ifndef DESPIKINGARENAWINDOW_H
#define DESPIKINGARENAWINDOW_H

#include <QIcon>
#include <QWidget>

#include "scoreboard.h"

class DespikeArena;
class FakeLoading;
class HowToBox;
class PlayerPicker;
class QComboBox;
class QLabel;
class ScoreBox;
class QProgressBar;
class QPushButton;
class QStackedWidget;

/// The standalone Despiking Arena: EddyFlow's Doom easter egg as a
/// full-screen window, in two pages. The menu holds the intro and its
/// Launch button, the fake loading and the rank after a round; the arena
/// fills the screen while a round runs. F11 switches to a window and back,
/// Ctrl+Q quits; P or Esc pauses a round, and Q or Esc ends a paused one;
/// Esc on the intro quits.
class DespikingArenaWindow : public QWidget
{
    Q_OBJECT
public:
    explicit DespikingArenaWindow(QWidget* parent = nullptr);

    /// a spike demon rising out of a w' series, with an ammo spike below
    static QIcon appIcon();

protected:
    void changeEvent(QEvent* event) override;

private:
    void launch();
    void startGame();
    void showGameResult(int score, int despiked, int escaped, int validRemoved,
                        int shots, int gapsSealed, int gapsLost, int rotations, bool died);
    void reset();
    bool atIntro() const;
    void toggleFullScreen();
    void escape();
    void togglePause();
    void endPaused();

    /// the "How to play" box
    void showHowTo();

    QString playerName() const;
    void choosePlayer(const QString& name);
    void openSettings();
    void showDataLine();

    QStackedWidget* stack_;
    QWidget* menu_;
    FakeLoading* loading_;
    QPushButton* launchButton_;
    QProgressBar* bar_;
    QLabel* status_;
    DespikeArena* arena_;
    QWidget* result_;
    QLabel* rank_;
    QLabel* stats_;
    QLabel* tag_;

    HowToBox* controlsText_;

    ScoreBoard board_;
    PlayerPicker* player_;
    ScoreBox* scores_;
    QLabel* dataLine_;
};

#endif // DESPIKINGARENAWINDOW_H
