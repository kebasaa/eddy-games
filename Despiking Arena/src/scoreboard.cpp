/***************************************************************************
  scoreboard.cpp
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

#include "scoreboard.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

ScoreBoard::ScoreBoard(const QString &filePath) :
    path_(filePath)
{
}

QString ScoreBoard::dataDir(const QString &game)
{
    // beside the exe, so the scores travel with the portable folder; an
    // installed game (Windows' installer leaves its uninstaller beside the
    // exe; a macOS app bundle; /usr on Linux) or a folder that cannot be
    // written to sends them to the user's own, where updates leave them be
    const QString beside = QCoreApplication::applicationDirPath();
    const bool installed = QFileInfo::exists(QDir(beside).filePath(QStringLiteral("unins000.exe")))
                           || beside.contains(QStringLiteral(".app/Contents/MacOS"))
                           || beside.startsWith(QStringLiteral("/usr/"));
    QFile probe(QDir(beside).filePath(QStringLiteral(".write-test")));
    if (!installed && probe.open(QIODevice::WriteOnly))
    {
        probe.close();
        probe.remove();
        return beside;
    }
    const QString own = QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
                            .filePath(QStringLiteral("eddy-games/") + game);
    QDir().mkpath(own);
    return own;
}

QString ScoreBoard::normalise(const QString &name)
{
    return name.simplified().left(MAX_NAME).trimmed();
}

bool ScoreBoard::load()
{
    players_.clear();
    entries_.clear();
    QFile file(path_);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();

    for (const QJsonValue& value : root.value(QStringLiteral("players")).toArray())
    {
        const QJsonObject o = value.toObject();
        const QString name = normalise(o.value(QStringLiteral("name")).toString());
        if (name.isEmpty() || find(name) >= 0)
            continue;
        players_.append({ name,
                          QDateTime::fromString(o.value(QStringLiteral("lastPlayed")).toString(),
                                                Qt::ISODate),
                          o.value(QStringLiteral("data")).toObject() });
    }
    for (const QJsonValue& value : root.value(QStringLiteral("entries")).toArray())
    {
        const QJsonObject o = value.toObject();
        Entry e;
        e.id = o.value(QStringLiteral("id")).toString();
        e.name = normalise(o.value(QStringLiteral("name")).toString());
        e.score = o.value(QStringLiteral("score")).toInt();
        e.detail = o.value(QStringLiteral("detail")).toString();
        e.when = QDateTime::fromString(o.value(QStringLiteral("when")).toString(), Qt::ISODate);
        if (!e.id.isEmpty() && !e.name.isEmpty())
            entries_.append(e);
    }
    sortAndTrim();
    return true;
}

bool ScoreBoard::save() const
{
    QJsonArray players;
    for (const Player& p : players_)
    {
        players.append(QJsonObject { { QStringLiteral("name"), p.name },
                                     { QStringLiteral("lastPlayed"), p.lastPlayed.toString(Qt::ISODate) },
                                     { QStringLiteral("data"), p.data } });
    }
    QJsonArray entries;
    for (const Entry& e : entries_)
    {
        entries.append(QJsonObject { { QStringLiteral("id"), e.id },
                                     { QStringLiteral("name"), e.name },
                                     { QStringLiteral("score"), e.score },
                                     { QStringLiteral("detail"), e.detail },
                                     { QStringLiteral("when"), e.when.toString(Qt::ISODate) } });
    }
    const QJsonObject root { { QStringLiteral("players"), players },
                             { QStringLiteral("entries"), entries } };

    // written whole and then swapped in, so a crash never leaves half a file
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QSaveFile file(path_);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

int ScoreBoard::find(const QString &name) const
{
    const QString wanted = normalise(name);
    for (int i = 0; i < players_.size(); ++i)
    {
        if (players_.at(i).name.compare(wanted, Qt::CaseInsensitive) == 0)
            return i;
    }
    return -1;
}

QStringList ScoreBoard::playerNames() const
{
    QList<Player> sorted = players_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Player& a, const Player& b)
    {
        return a.lastPlayed > b.lastPlayed;
    });
    QStringList names;
    for (const Player& p : sorted)
        names.append(p.name);
    return names;
}

const ScoreBoard::Player* ScoreBoard::player(const QString &name) const
{
    const int i = find(name);
    return i >= 0 ? &players_.at(i) : nullptr;
}

ScoreBoard::Player& ScoreBoard::touch(const QString &name)
{
    int i = find(name);
    if (i < 0)
    {
        players_.append({ normalise(name), QDateTime(), QJsonObject() });
        i = players_.size() - 1;
    }
    players_[i].lastPlayed = QDateTime::currentDateTimeUtc();
    return players_[i];
}

QString ScoreBoard::add(const QString &name, int score, const QString &detail)
{
    // the name as the player first wrote it, whatever its case now
    const int i = find(name);
    Entry e;
    e.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    e.name = i >= 0 ? players_.at(i).name : normalise(name);
    e.score = score;
    e.detail = detail;
    e.when = QDateTime::currentDateTimeUtc();
    entries_.append(e);
    sortAndTrim();
    return e.id;
}

bool ScoreBoard::update(const QString &id, int score, const QString &detail)
{
    for (Entry& e : entries_)
    {
        if (e.id == id)
        {
            e.score = score;
            e.detail = detail;
            e.when = QDateTime::currentDateTimeUtc();
            sortAndTrim();
            return true;
        }
    }
    return false;
}

// each player's best run, the best first: the entries are kept in that
// order, so a player's first is their best
QList<ScoreBoard::Entry> ScoreBoard::bests() const
{
    QList<Entry> out;
    QSet<QString> seen;
    for (const Entry& e : entries_)
    {
        const QString key = e.name.toCaseFolded();
        if (seen.contains(key))
            continue;
        seen.insert(key);
        out.append(e);
    }
    return out;
}

QList<ScoreBoard::Entry> ScoreBoard::top(int count) const
{
    return bests().mid(0, std::max(count, 0));
}

ScoreBoard::Entry ScoreBoard::best(const QString &id) const
{
    const auto run = std::find_if(entries_.cbegin(), entries_.cend(),
                                  [&id](const Entry& e) { return e.id == id; });
    if (run == entries_.cend())
        return Entry();
    const QString key = run->name.toCaseFolded();
    for (const Entry& e : entries_)
    {
        if (e.name.toCaseFolded() == key)
            return e;
    }
    return Entry();
}

int ScoreBoard::rank(const QString &id) const
{
    const QString bestId = best(id).id;
    if (bestId.isEmpty())
        return 0;
    const QList<Entry> board = bests();
    for (int i = 0; i < board.size(); ++i)
    {
        if (board.at(i).id == bestId)
            return i + 1;
    }
    return 0;
}

void ScoreBoard::sortAndTrim()
{
    // the higher score first; on a tie, whoever got there first
    std::stable_sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b)
    {
        if (a.score != b.score)
            return a.score > b.score;
        return a.when < b.when;
    });
    // the weakest runs go once there are too many, but never anybody's best
    QList<Entry> kept;
    QSet<QString> seen;
    for (const Entry& e : std::as_const(entries_))
    {
        const QString key = e.name.toCaseFolded();
        const bool theirBest = !seen.contains(key);
        seen.insert(key);
        if (theirBest || kept.size() < MAX_ENTRIES)
            kept.append(e);
    }
    entries_ = kept;
}
