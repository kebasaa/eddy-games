/***************************************************************************
  main.cpp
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

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QPalette>
#include <QScreen>
#include <QStyleFactory>
#include <QTimer>

#include <algorithm>
#include <cstdio>

#include "despikingarenawindow.h"
#include "gameaudio.h"
#include "settingsdialog.h"
#include "updater.h"

// the version, from the build (CMake's GAME_VERSION); the games started at 1.0.0
#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif

namespace {

// a dark Fusion palette, so the menu sits well next to the arena's black plot
QPalette darkPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(24, 26, 32));
    palette.setColor(QPalette::WindowText, QColor(225, 228, 232));
    palette.setColor(QPalette::Base, QColor(18, 20, 24));
    palette.setColor(QPalette::AlternateBase, QColor(32, 34, 40));
    palette.setColor(QPalette::Text, QColor(225, 228, 232));
    palette.setColor(QPalette::Button, QColor(40, 44, 52));
    palette.setColor(QPalette::ButtonText, QColor(225, 228, 232));
    palette.setColor(QPalette::Highlight, QColor(41, 134, 245));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    palette.setColor(QPalette::ToolTipBase, QColor(40, 44, 52));
    palette.setColor(QPalette::ToolTipText, QColor(225, 228, 232));
    palette.setColor(QPalette::Link, QColor(103, 194, 238));
    return palette;
}

// the menu text grows with the screen; the game scales itself
void scaleFont(QApplication& app)
{
    const QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const qreal factor = std::max(1.0, screen->size().height() / 720.0);
    QFont font = app.font();
    font.setPointSizeF(font.pointSizeF() * factor);
    app.setFont(font);
}

// the music and the effects: beside the exe in the portable folder and on
// Windows, in the app bundle's Resources on macOS, under share/ on Linux
QString assetsDir()
{
    const QDir exe(QCoreApplication::applicationDirPath());
    for (const QString& candidate : { QStringLiteral("assets"),
                                      QStringLiteral("../Resources/assets"),
                                      QStringLiteral("../share/despikingarena/assets") })
    {
        if (QFileInfo(exe.filePath(candidate)).isDir())
            return QDir::cleanPath(exe.filePath(candidate));
    }
    return exe.filePath(QStringLiteral("assets"));
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Despiking Arena"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/app.png")));
    QApplication::setPalette(darkPalette());
    scaleFont(app);

    GameAudio& audio = GameAudio::instance();
    audio.init(assetsDir());

    // --audio-check: load every sound, report what failed and quit
    if (QCoreApplication::arguments().contains(QStringLiteral("--audio-check")))
    {
        const QStringList problems = audio.check();
        for (const QString& problem : problems)
            std::fprintf(stdout, "%s\n", qPrintable(problem));
        std::fprintf(stdout, "audio check: %s\n", problems.isEmpty() ? "ok" : "problems found");
        std::fflush(stdout);
        audio.shutdown();
        return problems.isEmpty() ? 0 : 1;
    }

    // the volumes and the data file chosen last time
    SettingsDialog::applySaved(QStringLiteral("Despiking Arena"));

    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));

    DespikingArenaWindow window;
    window.showFullScreen();

    // a newer release, offered once the menu is up
    if (SettingsDialog::checksForUpdates(QStringLiteral("Despiking Arena")))
    {
        auto updater = new Updater(QStringLiteral("Despiking Arena"), QStringLiteral("DespikingArena"), &window);
        QTimer::singleShot(1500, updater, &Updater::check);
    }
    const int code = app.exec();
    audio.shutdown();
    return code;
}
