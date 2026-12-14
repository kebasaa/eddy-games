/***************************************************************************
  howtobox.h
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

#ifndef HOWTOBOX_H
#define HOWTOBOX_H

#include <QFrame>
#include <QList>
#include <QPixmap>

class QGridLayout;

/// The "How to play" box on the menus: a title, the goal, then one line
/// per action (what to do on the right), and a footer with the keys that
/// always work. Rows with a picture of the thing go two to a line, the
/// picture on the left of its words. Its look comes from the style sheet
/// (QFrame#howTo).
class HowToBox : public QFrame
{
    Q_OBJECT
public:
    struct Row
    {
        QString action;
        QString how;
        QPixmap icon {};    // the thing as the game draws it, or none
    };

    /// how tall the pictures on the left are drawn, in pixels
    int iconSize() const;

    explicit HowToBox(QWidget* parent = nullptr);

    void setContent(const QString& title, const QString& goal, const QList<Row>& rows,
                    const QString& footer);

private:
    QGridLayout* grid_;
};

#endif // HOWTOBOX_H
