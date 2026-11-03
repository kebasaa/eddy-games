/***************************************************************************
  fluxrunwindow.h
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

#ifndef FLUXRUNWINDOW_H
#define FLUXRUNWINDOW_H

#include <QIcon>
#include <QWidget>

class FluxRunnerPanel;

/// The standalone Flux Run: the game's panel as a full-screen window.
/// F11 switches to a window and back, Ctrl+Q quits, and Esc goes back to
/// the intro, or quits from there.
class FluxRunWindow : public QWidget
{
    Q_OBJECT
public:
    explicit FluxRunWindow(QWidget* parent = nullptr);

    /// the runner jumping a gap in a bar chart of fluxes
    static QIcon appIcon();

    /// play with the Kinect rather than the keyboard, if its runtime is there
    void useKinect();

private:
    void toggleFullScreen();
    void escape();

    FluxRunnerPanel* panel_;
};

#endif // FLUXRUNWINDOW_H
