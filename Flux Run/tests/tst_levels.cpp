/***************************************************************************
  tst_levels.cpp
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

#include "fluxrunner.h"

// Builds many levels at each level number, the way the game does, and
// checks that each one passes the game's own clearability check and that
// the amount of trouble keeps rising with the level.
class TestLevels : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void everyLevelBuilds();
    void everySiteBuilds();
    void troubleKeepsRising();
    void lessHelpLater();

private:
    struct Stats
    {
        qreal trouble = 0.0;    // pits, needles and foes, per 100 half-hours
        qreal help = 0.0;       // hats, filters and coffees in the loggers
        int failures = 0;       // builds that never passed the check
    };

    Stats build(int level, int count, int site = -1);

    static const int LEVELS = 20;
    static const int BUILDS = 30;
    QList<Stats> stats_;
};

TestLevels::Stats TestLevels::build(int level, int count, int site)
{
    FluxRunner runner;
    runner.setSiteChoice(site);
    Stats stats;
    for (int i = 0; i < count; ++i)
    {
        // startLevel, without its fallback to the previous level's spec
        runner.level_ = level;
        runner.spec_ = FluxRunner::specFor(level);
        runner.drawSetting();
        if (site >= 0 && runner.site_ != site)
        {
            ++stats.failures;
            continue;
        }
        bool built = false;
        for (int attempt = 0; attempt < 20 && !built; ++attempt)
            built = runner.generateLevel(true) && runner.verifyLevel();
        if (!built)
        {
            ++stats.failures;
            continue;
        }
        runner.buildSamples();
        runner.placeThings();

        int pits = 0;
        int needles = 0;
        for (int c = 0; c < runner.bars_.size(); ++c)
        {
            const bool startsGap = runner.bars_.at(c).gap && (c == 0 || !runner.bars_.at(c - 1).gap);
            const bool startsSpike = runner.bars_.at(c).spike && (c == 0 || !runner.bars_.at(c - 1).spike);
            pits += startsGap ? 1 : 0;
            needles += startsSpike ? 1 : 0;
        }
        const qreal per100 = 100.0 / std::max(runner.dataSlots_, 1);
        stats.trouble += (pits + needles + runner.foes_.size()) * per100;
        for (const auto& block : runner.blocks_)
            stats.help += block.item == FluxRunner::Item::Coin ? 0 : 1;
    }
    const int built = std::max(count - stats.failures, 1);
    stats.trouble /= built;
    stats.help /= built;
    return stats;
}

void TestLevels::initTestCase()
{
    for (int level = 1; level <= LEVELS; ++level)
        stats_.append(build(level, BUILDS));
    for (int level = 1; level <= LEVELS; ++level)
    {
        const Stats& s = stats_.at(level - 1);
        qInfo("level %2d: trouble %5.1f per 100 half-hours, help %4.2f, failed builds %d/%d",
              level, s.trouble, s.help, s.failures, BUILDS);
    }
}

void TestLevels::everyLevelBuilds()
{
    // the game falls back to the previous level's spec after twenty tries;
    // that should be rare, never the rule
    for (int level = 1; level <= LEVELS; ++level)
    {
        const int failures = stats_.at(level - 1).failures;
        QVERIFY2(failures <= BUILDS / 10,
                 qPrintable(QStringLiteral("level %1 failed %2 of %3 builds")
                                .arg(level).arg(failures).arg(BUILDS)));
    }
}

void TestLevels::everySiteBuilds()
{
    // a player who picks one site gets that site, early on and late
    for (int site = 0; site < FluxRunner::siteCount(); ++site)
    {
        for (const int level : { 1, 8, 16 })
        {
            const int failures = build(level, 10, site).failures;
            QVERIFY2(failures <= 1, qPrintable(QStringLiteral("%1, level %2: %3 of 10 builds failed")
                                                   .arg(FluxRunner::siteName(site)).arg(level).arg(failures)));
        }
    }
}

void TestLevels::troubleKeepsRising()
{
    // each is an average of thirty random levels, so neighbours wobble;
    // over three levels at a time the trouble must not fall
    auto smoothed = [this](int level)
    {
        const int from = std::max(level - 1, 1);
        const int to = std::min(level + 1, LEVELS);
        qreal sum = 0.0;
        for (int l = from; l <= to; ++l)
            sum += stats_.at(l - 1).trouble;
        return sum / (to - from + 1);
    };
    for (int level = 2; level <= LEVELS; ++level)
    {
        QVERIFY2(smoothed(level) >= 0.92 * smoothed(level - 1),
                 qPrintable(QStringLiteral("around level %1 the trouble falls: %2 after %3")
                                .arg(level).arg(smoothed(level)).arg(smoothed(level - 1))));
    }
    // and the second ramp really adds some
    QVERIFY(stats_.at(15).trouble >= 1.15 * stats_.at(5).trouble);
}

void TestLevels::lessHelpLater()
{
    // a handful of power-ups a level is a small, noisy count: five levels
    // around the end of the first ramp against five near the second's end
    auto help = [this](int from, int to)
    {
        qreal sum = 0.0;
        for (int l = from; l <= to; ++l)
            sum += stats_.at(l - 1).help;
        return sum / (to - from + 1);
    };
    QVERIFY2(help(14, 18) < help(4, 8),
             qPrintable(QStringLiteral("help at levels 14-18: %1, at 4-8: %2").arg(help(14, 18)).arg(help(4, 8))));
}

QTEST_MAIN(TestLevels)
#include "tst_levels.moc"
