/***************************************************************************
  scoreboard.h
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

#ifndef SCOREBOARD_H
#define SCOREBOARD_H

#include <QDateTime>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

/// The players and their scores, kept in one JSON file. Each run is one
/// entry with an id, so a run that is continued later updates its own
/// entry rather than adding another; the board shows each player once,
/// with their best. Names are trimmed, at most 20 characters, and the same
/// whatever their case.
class ScoreBoard
{
public:
    struct Entry
    {
        QString id;
        QString name;
        int score = 0;
        QString detail;     // what the game wants shown beside the score
        QDateTime when;
    };

    struct Player
    {
        QString name;
        QDateTime lastPlayed;
        QJsonObject data;   // the game's own: the chosen runner, a run to continue
    };

    static const int MAX_NAME = 20;
    static const int MAX_ENTRIES = 200;

    explicit ScoreBoard(const QString& filePath);

    /// where a game keeps its files: beside the exe if it may write there,
    /// otherwise in the user's application data
    static QString dataDir(const QString& game);
    static QString normalise(const QString& name);

    QString filePath() const { return path_; }
    bool load();
    bool save() const;

    /// most recently played first
    QStringList playerNames() const;
    /// the player of that name, if there is one
    const Player* player(const QString& name) const;
    /// the player of that name, made if new, played now
    Player& touch(const QString& name);

    /// a new run's entry; its id
    QString add(const QString& name, int score, const QString& detail);
    /// a run's entry raised to a new score; false if there is none
    bool update(const QString& id, int score, const QString& detail);
    /// the best first, each player once, with their best run
    QList<Entry> top(int count) const;
    /// where the player whose run this is stands on that board: 1 for the
    /// best; 0 for no such run
    int rank(const QString& id) const;
    /// the best run of the player whose run this is, which may be this one;
    /// an empty id for no such run
    Entry best(const QString& id) const;

private:
    int find(const QString& name) const;
    QList<Entry> bests() const;
    void sortAndTrim();

    QString path_;
    QList<Player> players_;
    QList<Entry> entries_;
};

#endif // SCOREBOARD_H
