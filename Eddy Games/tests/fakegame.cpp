/***************************************************************************
  fakegame.cpp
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

// Stands in for a game in tst_menu: writes down how it was started, waits
// until told to go by a file, and ends with the code in that file.

#include <QCoreApplication>
#include <QFile>
#include <QThread>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QString here = QCoreApplication::applicationDirPath();
    QFile started(here + QStringLiteral("/started.txt"));
    if (started.open(QIODevice::WriteOnly))
        started.write(QCoreApplication::arguments().mid(1).join(QLatin1Char(' ')).toUtf8());
    started.close();

    QFile end(here + QStringLiteral("/end.txt"));
    for (int i = 0; i < 400 && !end.exists(); ++i)
        QThread::msleep(25);
    QThread::msleep(50);
    return end.open(QIODevice::ReadOnly) ? end.readAll().toInt() : 99;
}
