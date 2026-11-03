/***************************************************************************
  scorebox.h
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

#ifndef SCOREBOX_H
#define SCOREBOX_H

#include <QFrame>

#include "scoreboard.h"

class QGridLayout;

/// The Top 10 on the menus: rank, name, score and the game's detail, with
/// one run picked out. Its look comes from the style sheet (QFrame#howTo).
class ScoreBox : public QFrame
{
    Q_OBJECT
public:
    explicit ScoreBox(QWidget* parent = nullptr);

    void setEntries(const QList<ScoreBoard::Entry>& entries, const QString& highlight = QString());

private:
    QGridLayout* grid_;
};

#endif // SCOREBOX_H
