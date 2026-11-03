/***************************************************************************
  tst_tilt.cpp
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

#include "tilt.h"

namespace {

const QRectF PLOT(0, 0, 720, 268);

bool near(const QPointF& a, const QPointF& b)
{
    return QLineF(a, b).length() < 1e-6;
}

} // namespace

class TestTilt : public QObject
{
    Q_OBJECT

private slots:
    void levelChangesNothing();
    void clickLandsWhereDrawn();
    void middleStaysPut();
    void turnsTheRightWay();
};

void TestTilt::levelChangesNothing()
{
    const QPointF click(123.0, 45.0);
    QVERIFY(near(untilt(PLOT, 0.0, click), click));
}

void TestTilt::clickLandsWhereDrawn()
{
    // something drawn at p on the tilted plot shows at T(p); a click there
    // must come back to p
    for (qreal degrees : { -10.0, -5.0, 7.5, 10.0 })
    {
        for (const QPointF& p : { QPointF(10, 10), QPointF(700, 30), QPointF(360, 250) })
        {
            const QPointF onScreen = tiltTransform(PLOT, degrees).map(p);
            QVERIFY(near(untilt(PLOT, degrees, onScreen), p));
        }
    }
}

void TestTilt::middleStaysPut()
{
    QVERIFY(near(tiltTransform(PLOT, 8.0).map(PLOT.center()), PLOT.center()));
}

void TestTilt::turnsTheRightWay()
{
    // Qt's y points down, so a positive angle turns clockwise on screen: the
    // right-hand end of the plot goes down
    const QPointF right(PLOT.right(), PLOT.center().y());
    QVERIFY(tiltTransform(PLOT, 8.0).map(right).y() > right.y());
}

QTEST_APPLESS_MAIN(TestTilt)
#include "tst_tilt.moc"
