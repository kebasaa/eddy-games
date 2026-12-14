/***************************************************************************
  settingsdialog.h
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

#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>

#include "rawdata.h"

class QCheckBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSettings;
class QSlider;
class QTableWidget;
class QTimer;

/// Picking one numeric column of a raw data file, with a look at the
/// first rows of the selected one.
class ColumnPicker : public QDialog
{
    Q_OBJECT
public:
    ColumnPicker(const QString& path, const RawData::Inspection& inspection, QWidget* parent = nullptr);

    /// the chosen column, an index into the inspection's columns
    int chosen() const;

private:
    class Preview;

    const RawData::Inspection& inspection_;
    QTableWidget* table_;
    Preview* preview_;
};

/// The settings: the sound's volumes, and - advanced - which data the game
/// plays on. Kept in settings.ini beside the scores; a data file is only
/// ever read, and only its path is kept.
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    SettingsDialog(const QString& game, QWidget* parent = nullptr);
    ~SettingsDialog() override;

    /// at start: the saved volumes, and the saved data file loaded again
    static void applySaved(const QString& game);
    /// whether the game looks for a newer release when it starts (yes,
    /// unless the player said no)
    static bool checksForUpdates(const QString& game);

private:
    void loadFile();
    void useBuiltIn();
    void dataChanged();
    void showProgress();

    QSettings* settings_;
    QSlider* music_;
    QSlider* effects_;
    QCheckBox* mute_;
    QCheckBox* updates_;
    QLabel* data_;
    QPushButton* builtIn_;
    QProgressBar* progress_;
    QTimer* poll_;
};

#endif // SETTINGSDIALOG_H
