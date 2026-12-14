/***************************************************************************
  tst_rawdata.cpp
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

#include <QtTest>

#include <cmath>
#include <random>

#include "rawdata.h"

namespace {

// a small file in the temporary folder; never anywhere else
QString write(const QTemporaryDir& dir, const QString& name, const QByteArray& content)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (file.open(QIODevice::WriteOnly))
        file.write(content);
    return path;
}

// a real raw data file of your own, read only: its path in the
// environment variable EDDY_GAMES_RAW_FILE, and the column to read in
// EDDY_GAMES_RAW_COLUMN (or else the first); skipped without them
const char* const REAL_FILE_VARIABLE = "EDDY_GAMES_RAW_FILE";
const char* const REAL_COLUMN_VARIABLE = "EDDY_GAMES_RAW_COLUMN";

} // namespace

class TestRawData : public QObject
{
    Q_OBJECT

private slots:
    void commaWithThreeHeaderLines();
    void tabsAndSemicolonsAndSpaces();
    void missingValues();
    void wholeColumn();
    void standardisedIsCentred();
    void plantedSpikesAreFound();
    void realFileReadOnly();
};

void TestRawData::commaWithThreeHeaderLines()
{
    QTemporaryDir dir;
    const QString path = write(dir, QStringLiteral("a.csv"),
        "U_[HS50-B],W_[HS50-B],STATUS\r\n"
        "[m+1_s-1],[m+1_s-1],[code]\r\n"
        "[HS50-B],[HS50-B],[IRGA]\r\n"
        "0.19,1.26,0\r\n"
        "-0.09,1.39,0\r\n"
        "0.01,1.40,0\r\n");
    const auto r = RawData::inspect(path);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(r.format.delimiter, ',');
    QCOMPARE(r.format.headerLines, 3);
    QCOMPARE(r.columns.size(), 3);
    QCOMPARE(r.columns.at(1).name, QStringLiteral("W_[HS50-B]"));
    QCOMPARE(r.columns.at(1).unit, QStringLiteral("[m+1_s-1]"));
    QCOMPARE(r.previewRows, 3);
    QVERIFY(qAbs(r.columns.at(1).max - 1.40) < 1e-6);
}

void TestRawData::tabsAndSemicolonsAndSpaces()
{
    QTemporaryDir dir;
    auto tab = RawData::inspect(write(dir, QStringLiteral("t.txt"), "a\tb\n1\t2\n3\t4\n"));
    QCOMPARE(tab.format.delimiter, '\t');
    QCOMPARE(tab.format.headerLines, 1);
    QCOMPARE(tab.columns.size(), 2);

    auto semi = RawData::inspect(write(dir, QStringLiteral("s.csv"), "x;y\n1;2\n3;4\n"));
    QCOMPARE(semi.format.delimiter, ';');

    // no header at all, numbers separated by runs of spaces
    auto spaces = RawData::inspect(write(dir, QStringLiteral("w.dat"), "  1.0   2.0  3\n4   5 6\n"));
    QCOMPARE(spaces.format.delimiter, char(0));
    QCOMPARE(spaces.format.headerLines, 0);
    QCOMPARE(spaces.columns.size(), 3);
    QCOMPARE(spaces.columns.first().name, QStringLiteral("Column 1"));
}

void TestRawData::missingValues()
{
    QVERIFY(RawData::isMissing("-9999"));
    QVERIFY(RawData::isMissing("-9999.0"));
    QVERIFY(RawData::isMissing("NaN"));
    QVERIFY(RawData::isMissing("NA"));
    QVERIFY(RawData::isMissing(""));
    double v = 0.0;
    QVERIFY(!RawData::isMissing(" 3.5 ", &v));
    QCOMPARE(v, 3.5);

    QTemporaryDir dir;
    auto r = RawData::inspect(write(dir, QStringLiteral("m.csv"), "a,b\n1,-9999\n2,NaN\n3,7\n4,8\n"));
    QCOMPARE(r.columns.size(), 2);
    QVERIFY(qAbs(r.columns.at(1).missingShare - 0.5) < 1e-9);
}

void TestRawData::wholeColumn()
{
    QTemporaryDir dir;
    QByteArray content = "time,w\nunit,m/s\n";
    for (int i = 0; i < 1000; ++i)
        content += QByteArray::number(i) + "," + (i == 500 ? QByteArray("-9999") : QByteArray::number(i * 0.5)) + "\n";
    const QString path = write(dir, QStringLiteral("long.csv"), content);
    const auto r = RawData::inspect(path, 10);
    std::vector<float> w;
    std::atomic<int> progress { 0 };
    QVERIFY(RawData::readColumn(path, r.format, 1, w, nullptr, &progress));
    QCOMPARE(int(w.size()), 1000);
    QCOMPARE(w.at(10), 5.0f);
    QVERIFY(std::isnan(w.at(500)));
    QCOMPARE(progress.load(), 1000);
}

void TestRawData::standardisedIsCentred()
{
    std::vector<float> v;
    for (int i = 0; i < 1001; ++i)
        v.push_back(10.0f + std::sin(i * 0.1f));
    v.push_back(std::numeric_limits<float>::quiet_NaN());
    v.push_back(1e6f);  // far out, clipped
    const auto z = RawData::standardised(v);
    std::vector<float> sorted;
    for (float x : z)
    {
        if (!std::isnan(x))
            sorted.push_back(x);
    }
    std::sort(sorted.begin(), sorted.end());
    QVERIFY(qAbs(sorted.at(sorted.size() / 2)) < 0.05f);
    QVERIFY(std::isnan(z.at(1001)));
    QCOMPARE(z.back(), 6.0f);
}

void TestRawData::plantedSpikesAreFound()
{
    // turbulence-like: a slow wander and random noise, and three spikes
    std::mt19937 random(42);
    std::normal_distribution<float> noise(0.0f, 0.2f);
    std::vector<float> v;
    for (int i = 0; i < 2000; ++i)
        v.push_back(std::sin(i * 0.01f) + noise(random));
    for (int at : { 300, 900, 1500 })
        v[size_t(at)] += 3.0f;
    const auto flags = RawData::spikes(v);
    QCOMPARE(int(flags.at(300)), 1);
    QCOMPARE(int(flags.at(900)), 1);
    QCOMPARE(int(flags.at(1500)), 1);
    int count = 0;
    for (auto f : flags)
        count += f;
    QCOMPARE(count, 3);
}

void TestRawData::realFileReadOnly()
{
    const QString path = qEnvironmentVariable(REAL_FILE_VARIABLE);
    if (path.isEmpty() || !QFileInfo::exists(path))
        QSKIP("no raw data file given in EDDY_GAMES_RAW_FILE");
    const QDateTime before = QFileInfo(path).lastModified();

    const auto r = RawData::inspect(path);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(!r.columns.isEmpty());
    const QString wanted = qEnvironmentVariable(REAL_COLUMN_VARIABLE);
    int column = wanted.isEmpty() ? r.columns.first().index : -1;
    for (const auto& c : r.columns)
    {
        if (c.name == wanted)
            column = c.index;
    }
    QVERIFY2(column >= 0, qPrintable(QStringLiteral("no numeric column named ") + wanted));
    std::vector<float> values;
    QVERIFY(RawData::readColumn(path, r.format, column, values));
    qInfo("%d values", int(values.size()));
    QVERIFY(!values.empty());
    // only ever read
    QCOMPARE(QFileInfo(path).lastModified(), before);
}

QTEST_GUILESS_MAIN(TestRawData)
#include "tst_rawdata.moc"
