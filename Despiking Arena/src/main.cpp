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
#include <QFile>
#include <QPalette>
#include <QScreen>
#include <QStyleFactory>

#include <algorithm>

#include "despikingarenawindow.h"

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

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Despiking Arena"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setPalette(darkPalette());
    scaleFont(app);

    QFile style(QStringLiteral(":/style.qss"));
    if (style.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(style.readAll()));

    DespikingArenaWindow window;
    // --kinect: straight into Kinect controls, for a hands-free setup
    if (QCoreApplication::arguments().contains(QStringLiteral("--kinect")))
        window.useKinect();
    window.showFullScreen();
    return app.exec();
}
