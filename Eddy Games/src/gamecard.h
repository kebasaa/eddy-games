/***************************************************************************
  gamecard.h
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

#ifndef GAMECARD_H
#define GAMECARD_H

#include <QAbstractButton>
#include <QPixmap>

/// A game to pick: a button with its picture, its name and a line on it,
/// framed in amber while the mouse or the keyboard is on it.
class GameCard : public QAbstractButton
{
    Q_OBJECT
public:
    /// name is the game's exe, without ".exe"
    GameCard(const QString& name, const QString& title, const QString& line,
             const QString& picture, QWidget* parent = nullptr);

    QString name() const { return name_; }

    QSize sizeHint() const override;
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QFont titleFont() const;
    int textHeight(int width) const;
    int margin() const;

    QString name_;
    QString line_;
    QPixmap picture_;
};

#endif // GAMECARD_H
