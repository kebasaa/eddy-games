/***************************************************************************
  kinectsensor.h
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

#ifndef KINECTSENSOR_H
#define KINECTSENSOR_H

#include <QElapsedTimer>
#include <QLibrary>
#include <QObject>

#include "kinectskeleton.h"

class QTimer;

/// The original Kinect (Xbox 360 sensor, or Kinect for Windows v1) through
/// the Kinect for Windows Runtime 1.8. Kinect10.dll is loaded when the
/// sensor is started, not linked, so the game builds with any compiler and
/// runs without the runtime; the Kinect is then simply unavailable.
///
/// While started, it polls the skeleton stream about 30 times a second and
/// reports the player nearest the sensor. A sensor that is missing or
/// unplugged is looked for again every few seconds.
class KinectSensor : public QObject
{
    Q_OBJECT
public:
    enum class State { Off, Unavailable, NoSensor, NoPlayer, Tracking };

    explicit KinectSensor(QObject* parent = nullptr);
    ~KinectSensor() override;

    /// the runtime is installed, whether or not a sensor is plugged in
    static bool runtimeAvailable();

    void start();
    void stop();
    State state() const { return state_; }

signals:
    void stateChanged(KinectSensor::State state);
    void skeleton(const KinectSkeleton& skeleton);

private:
    struct Api;

    bool load();
    bool open();
    void close();
    void poll();
    void setState(State state);

    QLibrary library_;
    Api* api_;
    QTimer* timer_;
    QElapsedTimer clock_;
    State state_;
    bool open_;
    qreal retryAt_;     // seconds on clock_ for the next attempt to open
    qreal lastFrame_;   // seconds on clock_ of the last skeleton frame
};

#endif // KINECTSENSOR_H
