/***************************************************************************
  rawdata.cpp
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

#include "rawdata.h"

#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <limits>

namespace RawData {

namespace {

const float NaN = std::numeric_limits<float>::quiet_NaN();
const int SNIFF_LINES = 60;
const int MAX_HEADER_LINES = 20;

QByteArray trimmed(const QByteArray& field)
{
    QByteArray f = field.trimmed();
    if (f.size() >= 2 && (f.front() == '"' || f.front() == '\'') && f.back() == f.front())
        f = f.mid(1, f.size() - 2).trimmed();
    return f;
}

QList<QByteArray> split(const QByteArray& line, char delimiter)
{
    if (delimiter != 0)
        return line.split(delimiter);
    QList<QByteArray> fields;
    for (const QByteArray& f : line.simplified().split(' '))
    {
        if (!f.isEmpty())
            fields.append(f);
    }
    return fields;
}

QByteArray stripEnd(QByteArray line)
{
    while (!line.isEmpty() && (line.back() == '\n' || line.back() == '\r'))
        line.chop(1);
    return line;
}

// a line of numbers: most of its fields are numbers or stand for missing ones
bool isDataLine(const QList<QByteArray>& fields)
{
    int numbers = 0;
    int filled = 0;
    for (const QByteArray& raw : fields)
    {
        const QByteArray f = trimmed(raw);
        if (f.isEmpty())
            continue;
        ++filled;
        bool ok = false;
        f.toDouble(&ok);
        const QByteArray lower = f.toLower();
        if (ok || lower == "nan" || lower == "na")
            ++numbers;
    }
    return filled > 0 && numbers >= 0.8 * filled;
}

} // namespace

bool isMissing(const QByteArray &field, double *value)
{
    const QByteArray f = trimmed(field);
    bool ok = false;
    const double v = f.toDouble(&ok);
    if (!ok || !std::isfinite(v) || (v <= -9998.5 && v >= -9999.5))
        return true;
    if (value)
        *value = v;
    return false;
}

Inspection inspect(const QString &path, int previewRows)
{
    Inspection result;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        result.error = file.errorString();
        return result;
    }

    QList<QByteArray> lines;
    while (!file.atEnd() && lines.size() < SNIFF_LINES)
    {
        const QByteArray line = stripEnd(file.readLine());
        if (!line.trimmed().isEmpty())
            lines.append(line);
    }
    if (lines.isEmpty())
    {
        result.error = QStringLiteral("the file is empty");
        return result;
    }

    // the delimiter that splits the later lines into the most, equal fields
    Format& format = result.format;
    int bestFields = 1;
    format.delimiter = 0;
    const QList<QByteArray> tail = lines.mid(std::max(0, int(lines.size()) - 20));
    for (char candidate : { ',', ';', '\t' })
    {
        int fields = -1;
        bool same = true;
        for (const QByteArray& line : tail)
        {
            const int n = static_cast<int>(line.count(candidate)) + 1;
            if (fields < 0)
                fields = n;
            else if (n != fields)
                same = false;
        }
        if (same && fields > bestFields)
        {
            bestFields = fields;
            format.delimiter = candidate;
        }
    }

    // the header: the lines before the first one of numbers
    format.headerLines = 0;
    while (format.headerLines < std::min(int(lines.size()), MAX_HEADER_LINES)
           && !isDataLine(split(lines.at(format.headerLines), format.delimiter)))
        ++format.headerLines;
    if (format.headerLines >= lines.size())
    {
        result.error = QStringLiteral("no rows of numbers were found");
        return result;
    }

    const int columnCount = static_cast<int>(split(lines.at(format.headerLines), format.delimiter).size());
    auto headerFields = [&](int line)
    {
        QStringList out;
        if (line < format.headerLines)
        {
            for (const QByteArray& f : split(lines.at(line), format.delimiter))
                out.append(QString::fromUtf8(trimmed(f)));
        }
        while (out.size() < columnCount)
            out.append(QString());
        return out.mid(0, columnCount);
    };
    format.names = headerFields(0);
    for (int i = 0; i < columnCount; ++i)
    {
        if (format.names.at(i).isEmpty())
            format.names[i] = QStringLiteral("Column %1").arg(i + 1);
    }
    if (format.headerLines >= 2)
        format.units = headerFields(1);

    // the first rows, every column at once
    file.seek(0);
    for (int i = 0; i < format.headerLines; )
    {
        if (file.atEnd())
            break;
        if (!file.readLine().trimmed().isEmpty())
            ++i;
    }
    std::vector<std::vector<float>> values(columnCount);
    while (!file.atEnd() && result.previewRows < previewRows)
    {
        const QByteArray line = stripEnd(file.readLine());
        if (line.trimmed().isEmpty())
            continue;
        const QList<QByteArray> fields = split(line, format.delimiter);
        for (int c = 0; c < columnCount; ++c)
        {
            double v = 0.0;
            values[c].push_back(c < fields.size() && !isMissing(fields.at(c), &v) ? float(v) : NaN);
        }
        ++result.previewRows;
    }

    for (int c = 0; c < columnCount; ++c)
    {
        Column column;
        column.index = c;
        column.name = format.names.value(c);
        column.unit = format.units.value(c);
        int finite = 0;
        double sum = 0.0;
        column.min = std::numeric_limits<double>::max();
        column.max = std::numeric_limits<double>::lowest();
        for (float v : values[c])
        {
            if (std::isnan(v))
                continue;
            ++finite;
            sum += v;
            column.min = std::min(column.min, double(v));
            column.max = std::max(column.max, double(v));
        }
        // a column of numbers: at least half of its rows have one
        if (result.previewRows == 0 || finite < 0.5 * result.previewRows)
            continue;
        column.mean = sum / finite;
        column.missingShare = 1.0 - double(finite) / result.previewRows;
        column.preview = std::move(values[c]);
        result.columns.append(column);
    }
    if (result.columns.isEmpty())
        result.error = QStringLiteral("no column holds numbers");
    return result;
}

bool readColumn(const QString &path, const Format &format, int column, std::vector<float> &out,
                QString *error, std::atomic<int> *progress, const std::atomic<bool> *cancel)
{
    out.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error)
            *error = file.errorString();
        return false;
    }
    const qint64 size = std::max<qint64>(file.size(), 1);
    out.reserve(static_cast<size_t>(size / 64));

    int header = 0;
    qint64 lineCount = 0;
    while (!file.atEnd())
    {
        const QByteArray line = stripEnd(file.readLine());
        if (line.trimmed().isEmpty())
            continue;
        if (header < format.headerLines)
        {
            ++header;
            continue;
        }

        // just the one field: up to its delimiter, not the whole line split
        QByteArray field;
        if (format.delimiter != 0)
        {
            int start = 0;
            for (int i = 0; i < column && start >= 0; ++i)
            {
                start = static_cast<int>(line.indexOf(format.delimiter, start));
                if (start >= 0)
                    ++start;
            }
            if (start >= 0)
            {
                const int end = static_cast<int>(line.indexOf(format.delimiter, start));
                field = line.mid(start, end < 0 ? -1 : end - start);
            }
        }
        else
        {
            const QList<QByteArray> fields = split(line, 0);
            if (column < fields.size())
                field = fields.at(column);
        }
        double v = 0.0;
        out.push_back(!field.isNull() && !isMissing(field, &v) ? float(v) : NaN);

        if ((++lineCount & 0x3fff) == 0)
        {
            if (progress)
                progress->store(static_cast<int>(1000 * file.pos() / size));
            if (cancel && cancel->load())
            {
                out.clear();
                if (error)
                    *error = QStringLiteral("cancelled");
                return false;
            }
        }
    }
    if (progress)
        progress->store(1000);
    if (out.empty() && error)
        *error = QStringLiteral("no rows of numbers were found");
    return !out.empty();
}

namespace {

// the median of the finite values; NaN if there are none
float median(std::vector<float> v)
{
    v.erase(std::remove_if(v.begin(), v.end(), [](float x) { return std::isnan(x); }), v.end());
    if (v.empty())
        return NaN;
    const auto middle = v.begin() + v.size() / 2;
    std::nth_element(v.begin(), middle, v.end());
    return *middle;
}

} // namespace

std::vector<float> standardised(const std::vector<float> &values, float limit)
{
    const float centre = median(values);
    std::vector<float> deviation;
    deviation.reserve(values.size());
    for (float v : values)
        deviation.push_back(std::isnan(v) ? NaN : std::abs(v - centre));
    float scale = 1.4826f * median(deviation);
    if (!(scale > 0.0f))
    {
        // a column that barely moves: its plain standard deviation, or 1
        double sum = 0.0, sum2 = 0.0;
        int n = 0;
        for (float v : values)
        {
            if (std::isnan(v))
                continue;
            sum += v;
            sum2 += double(v) * v;
            ++n;
        }
        const double var = n > 1 ? (sum2 - sum * sum / n) / (n - 1) : 0.0;
        scale = var > 0.0 ? float(std::sqrt(var)) : 1.0f;
    }

    std::vector<float> out;
    out.reserve(values.size());
    for (float v : values)
        out.push_back(std::isnan(v) ? NaN : std::clamp((v - centre) / scale, -limit, limit));
    return out;
}

std::vector<std::uint8_t> spikes(const std::vector<float> &values, int window, double threshold)
{
    const int n = static_cast<int>(values.size());
    const int half = std::max(window / 2, 1);
    std::vector<float> residual(values.size(), NaN);
    std::vector<float> around;
    around.reserve(size_t(2 * half + 1));
    for (int i = 0; i < n; ++i)
    {
        if (std::isnan(values[size_t(i)]))
            continue;
        around.clear();
        for (int j = std::max(i - half, 0); j <= std::min(i + half, n - 1); ++j)
        {
            if (!std::isnan(values[size_t(j)]))
                around.push_back(values[size_t(j)]);
        }
        const auto middle = around.begin() + around.size() / 2;
        std::nth_element(around.begin(), middle, around.end());
        residual[size_t(i)] = values[size_t(i)] - *middle;
    }

    std::vector<float> spread;
    spread.reserve(residual.size());
    for (float r : residual)
        spread.push_back(std::isnan(r) ? NaN : std::abs(r));
    const float scale = 1.4826f * median(spread);

    std::vector<std::uint8_t> flags(values.size(), 0);
    if (!(scale > 0.0f))
        return flags;
    for (size_t i = 0; i < residual.size(); ++i)
        flags[i] = !std::isnan(residual[i]) && std::abs(residual[i]) > threshold * scale ? 1 : 0;
    return flags;
}

} // namespace RawData
