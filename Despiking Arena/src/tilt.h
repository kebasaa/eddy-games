/***************************************************************************
  tilt.h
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

#ifndef TILT_H
#define TILT_H

#include <QRectF>
#include <QTransform>

/// The tilted sonic: the plot turned by degrees around its middle. It maps
/// the plot onto the screen; its inverse takes a click on the screen back
/// to where it lands on the plot.
inline QTransform tiltTransform(const QRectF& plot, qreal degrees)
{
    QTransform t;
    t.translate(plot.center().x(), plot.center().y());
    t.rotate(degrees);
    t.translate(-plot.center().x(), -plot.center().y());
    return t;
}

/// a point on the screen, on the tilted plot
inline QPointF untilt(const QRectF& plot, qreal degrees, const QPointF& screen)
{
    return tiltTransform(plot, degrees).inverted().map(screen);
}

#endif // TILT_H
