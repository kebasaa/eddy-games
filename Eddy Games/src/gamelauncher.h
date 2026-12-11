/***************************************************************************
  gamelauncher.h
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

#ifndef GAMELAUNCHER_H
#define GAMELAUNCHER_H

#include <QObject>
#include <QString>

class QProcess;

/// Runs the games, one at a time, each as a program of its own. A game is
/// started with --from-menu, so it knows that quitting it leads back here.
class GameLauncher : public QObject
{
    Q_OBJECT
public:
    explicit GameLauncher(QObject* parent = nullptr);

    /// where a game is, given the name of its exe without ".exe": in a folder
    /// of that name beside the menu (the portable folder), or in its own
    /// portable folder next to the menu's; empty if it is in neither
    static QString find(const QString& name);

    bool isRunning() const;
    /// starts a game, unless one is running; started() or finished() follows
    void start(const QString& exe);

signals:
    void started();
    /// the game is gone; ok is false if it could not start or crashed
    void finished(bool ok);

private:
    QProcess* process_;
};

#endif // GAMELAUNCHER_H
