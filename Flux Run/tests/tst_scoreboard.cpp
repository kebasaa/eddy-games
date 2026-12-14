/***************************************************************************
  tst_scoreboard.cpp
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

#include "scoreboard.h"

class TestScoreBoard : public QObject
{
    Q_OBJECT

private slots:
    void namesAreTidiedAndMatchedIgnoringCase();
    void bestFirstAndTopTen();
    void aContinuedRunUpdatesItsOwnEntry();
    void eachPlayerOnceWithTheirBest();
    void savedAndLoadedAgain();
    void mostRecentPlayerFirst();
};

void TestScoreBoard::namesAreTidiedAndMatchedIgnoringCase()
{
    QCOMPARE(ScoreBoard::normalise(QStringLiteral("  Ant   Lion ")), QStringLiteral("Ant Lion"));
    QCOMPARE(ScoreBoard::normalise(QString(30, QLatin1Char('x'))).size(), ScoreBoard::MAX_NAME);

    QTemporaryDir dir;
    ScoreBoard board(dir.filePath(QStringLiteral("scores.json")));
    board.touch(QStringLiteral("Ant")).data[QStringLiteral("figure")] = 2;
    QVERIFY(board.player(QStringLiteral("ant")) != nullptr);
    QCOMPARE(board.player(QStringLiteral("ANT "))->data.value(QStringLiteral("figure")).toInt(), 2);
    board.touch(QStringLiteral("ant"));
    QCOMPARE(board.playerNames(), QStringList { QStringLiteral("Ant") });
}

void TestScoreBoard::bestFirstAndTopTen()
{
    QTemporaryDir dir;
    ScoreBoard board(dir.filePath(QStringLiteral("scores.json")));
    QStringList ids;
    for (int i = 0; i < 15; ++i)
        ids << board.add(QStringLiteral("P%1").arg(i), i * 100, QString());
    const auto top = board.top(10);
    QCOMPARE(top.size(), 10);
    QCOMPARE(top.first().score, 1400);
    QCOMPARE(top.last().score, 500);
    QCOMPARE(board.rank(ids.last()), 1);
    QCOMPARE(board.rank(ids.first()), 15);
    QCOMPARE(board.rank(QStringLiteral("no such run")), 0);
}

void TestScoreBoard::aContinuedRunUpdatesItsOwnEntry()
{
    QTemporaryDir dir;
    ScoreBoard board(dir.filePath(QStringLiteral("scores.json")));
    const QString run = board.add(QStringLiteral("Ant"), 1200, QStringLiteral("level 3"));
    board.add(QStringLiteral("Boar"), 2000, QStringLiteral("level 4"));
    QVERIFY(board.update(run, 3500, QStringLiteral("level 6")));
    QCOMPARE(board.top(10).size(), 2);
    QCOMPARE(board.top(1).first().name, QStringLiteral("Ant"));
    QCOMPARE(board.top(1).first().detail, QStringLiteral("level 6"));
    QVERIFY(!board.update(QStringLiteral("gone"), 1, QString()));
}

void TestScoreBoard::eachPlayerOnceWithTheirBest()
{
    QTemporaryDir dir;
    ScoreBoard board(dir.filePath(QStringLiteral("scores.json")));
    board.touch(QStringLiteral("Ant"));
    const QString first = board.add(QStringLiteral("Ant"), 1200, QStringLiteral("level 3"));
    const QString boar = board.add(QStringLiteral("Boar"), 2000, QStringLiteral("level 4"));
    const QString best = board.add(QStringLiteral("ant"), 3000, QStringLiteral("level 6"));
    const QString worse = board.add(QStringLiteral("ANT"), 500, QStringLiteral("level 1"));

    const auto top = board.top(10);
    QCOMPARE(top.size(), 2);
    QCOMPARE(top.at(0).id, best);
    QCOMPARE(top.at(0).score, 3000);
    QCOMPARE(top.at(1).id, boar);

    // every run of hers points at her place on the board, and at her best
    QCOMPARE(board.rank(first), 1);
    QCOMPARE(board.rank(worse), 1);
    QCOMPARE(board.rank(boar), 2);
    QCOMPARE(board.best(worse).id, best);
    QCOMPARE(board.best(best).id, best);
    QVERIFY(board.best(QStringLiteral("no such run")).id.isEmpty());

    // a continued run that overtakes her best becomes it
    QVERIFY(board.update(first, 4000, QStringLiteral("level 8")));
    QCOMPARE(board.top(10).size(), 2);
    QCOMPARE(board.top(1).first().id, first);
}

void TestScoreBoard::savedAndLoadedAgain()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("scores.json"));
    QString run;
    {
        ScoreBoard board(path);
        board.touch(QStringLiteral("Ant")).data[QStringLiteral("resume")]
            = QJsonObject { { QStringLiteral("level"), 4 } };
        run = board.add(QStringLiteral("Ant"), 777, QStringLiteral("level 4"));
        QVERIFY(board.save());
    }
    ScoreBoard again(path);
    QVERIFY(again.load());
    QCOMPARE(again.rank(run), 1);
    QCOMPARE(again.top(1).first().score, 777);
    QCOMPARE(again.player(QStringLiteral("ant"))->data.value(QStringLiteral("resume")).toObject()
                 .value(QStringLiteral("level")).toInt(), 4);
}

void TestScoreBoard::mostRecentPlayerFirst()
{
    QTemporaryDir dir;
    ScoreBoard board(dir.filePath(QStringLiteral("scores.json")));
    board.touch(QStringLiteral("First"));
    QTest::qWait(20);
    board.touch(QStringLiteral("Second"));
    QCOMPARE(board.playerNames().first(), QStringLiteral("Second"));
    QTest::qWait(20);
    board.touch(QStringLiteral("first"));
    QCOMPARE(board.playerNames().first(), QStringLiteral("First"));
}

QTEST_GUILESS_MAIN(TestScoreBoard)
#include "tst_scoreboard.moc"
