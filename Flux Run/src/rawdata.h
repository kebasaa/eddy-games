/***************************************************************************
  rawdata.h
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

#ifndef RAWDATA_H
#define RAWDATA_H

#include <QList>
#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <vector>

/// ASCII raw data files - eddy covariance exports and the like - read for
/// the games to play on. A file is only ever opened for reading.
namespace RawData {

/// How a file is laid out, found by looking at its start.
struct Format
{
    char delimiter = ',';       // 0 for runs of spaces or tabs
    int headerLines = 0;        // lines before the first row of numbers
    QStringList names;          // one per column
    QStringList units;          // one per column, or empty
};

/// A column with numbers in it, and what the first rows say about it.
struct Column
{
    int index = 0;
    QString name;
    QString unit;
    double missingShare = 0.0;  // of the preview rows
    double min = 0.0;
    double mean = 0.0;
    double max = 0.0;
    std::vector<float> preview; // NaN where missing
};

struct Inspection
{
    Format format;
    QList<Column> columns;      // the numeric ones only
    int previewRows = 0;
    QString error;              // empty if the file could be read
};

/// The file's layout and its numeric columns, from its first rows.
Inspection inspect(const QString& path, int previewRows = 5000);

/// One whole column; NaN for missing values (-9999, NaN, NA, empty).
/// progress, if given, goes from 0 to 1000; cancel, if set, stops early.
bool readColumn(const QString& path, const Format& format, int column, std::vector<float>& out,
                QString* error = nullptr, std::atomic<int>* progress = nullptr,
                const std::atomic<bool>* cancel = nullptr);

/// (x - median) / (1.4826 MAD), clipped to +-limit; NaN stays NaN.
std::vector<float> standardised(const std::vector<float>& values, float limit = 6.0f);

/// Samples further than threshold robust standard deviations from the
/// moving median of window samples around them.
std::vector<std::uint8_t> spikes(const std::vector<float>& values, int window = 41,
                                 double threshold = 5.0);

/// a value that stands for missing data, or one that does not parse
bool isMissing(const QByteArray& field, double* value = nullptr);

} // namespace RawData

#endif // RAWDATA_H
