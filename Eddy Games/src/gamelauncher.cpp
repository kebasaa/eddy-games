/***************************************************************************
  gamelauncher.cpp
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

#include "gamelauncher.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>

GameLauncher::GameLauncher(QObject *parent) :
    QObject(parent),
    process_(new QProcess(this))
{
    // nobody reads what a game prints
    process_->setStandardOutputFile(QProcess::nullDevice());
    process_->setStandardErrorFile(QProcess::nullDevice());

    connect(process_, &QProcess::started, this, &GameLauncher::started);
    connect(process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status)
    {
        emit finished(status == QProcess::NormalExit && code == 0);
    });
    // finished() does not come after a failed start
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error)
    {
        if (error == QProcess::FailedToStart)
            emit finished(false);
    });
}

QString GameLauncher::find(const QString &name)
{
    const QDir here(QCoreApplication::applicationDirPath());
    for (const QString& folder : { QStringLiteral("%1"), QStringLiteral("../%1-portable") })
    {
        const QFileInfo exe(here.filePath(folder.arg(name) + QStringLiteral("/%1.exe").arg(name)));
        if (exe.isFile())
            return exe.canonicalFilePath();
    }
    return QString();
}

bool GameLauncher::isRunning() const
{
    return process_->state() != QProcess::NotRunning;
}

void GameLauncher::start(const QString &exe)
{
    if (isRunning())
        return;
    process_->setWorkingDirectory(QFileInfo(exe).absolutePath());
    process_->start(exe, { QStringLiteral("--from-menu") });
}
