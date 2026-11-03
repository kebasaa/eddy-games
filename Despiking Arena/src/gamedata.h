/***************************************************************************
  gamedata.h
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

#ifndef GAMEDATA_H
#define GAMEDATA_H

#include <QObject>
#include <QString>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

#include "rawdata.h"

/// The data a game plays on: the built-in, simulated kind, or one column
/// of the player's own raw data file, robust-standardised, with its spikes
/// and missing stretches marked. The file is only ever read.
class GameData : public QObject
{
    Q_OBJECT
public:
    static GameData& instance();

    /// playing on a file's column rather than the built-in data
    bool active() const { return !values_.empty(); }
    /// "file · column [unit]", or empty for the built-in data
    QString label() const;
    QString fileName() const { return fileName_; }
    QString column() const { return column_; }
    QString unit() const { return unit_; }
    QString path() const { return path_; }

    /// standardised values; NaN where missing
    const std::vector<float>& values() const { return values_; }
    const std::vector<std::uint8_t>& spikes() const { return spikes_; }
    /// a random place to start reading length values from
    int randomStart(int length) const;

    /// reads the column in the background; changed() when it is ready
    void load(const QString& path, const RawData::Format& format, int column,
              const QString& columnName, const QString& unit);
    bool loading() const { return loading_; }
    /// 0..1000 while loading
    int progress() const { return progress_.load(); }
    void cancel();
    /// back to the built-in data
    void clear();

signals:
    void changed();
    void failed(const QString& error);

private:
    GameData() = default;

    QString path_;
    QString fileName_;
    QString column_;
    QString unit_;
    std::vector<float> values_;
    std::vector<std::uint8_t> spikes_;
    bool loading_ = false;
    std::atomic<int> progress_ { 0 };
    std::shared_ptr<std::atomic<bool>> cancel_;
};

#endif // GAMEDATA_H
