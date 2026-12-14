/***************************************************************************
  playerpicker.h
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

#ifndef PLAYERPICKER_H
#define PLAYERPICKER_H

#include <QStringList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;

/// Who is playing: a name typed into a large field, or, beside it, one of
/// those who played before picked from a list, which fills the field in.
/// A name typed that is already on the list is shown picked there too.
class PlayerPicker : public QWidget
{
    Q_OBJECT
public:
    explicit PlayerPicker(QWidget* parent = nullptr);

    /// those who played before, the most recent first; the name typed stays
    void setPlayers(const QStringList& names);
    QStringList players() const;

    /// the name as it stands in the field
    QString name() const;
    void setName(const QString& name);

signals:
    void nameChanged(const QString& name);
    /// Enter in the name field
    void submitted();

private:
    void showPicked();

    QLineEdit* name_;
    QLabel* or_;
    QComboBox* previous_;
};

#endif // PLAYERPICKER_H
