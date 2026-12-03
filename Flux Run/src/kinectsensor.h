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
#include <QStringList>

#include <optional>

#include "kinectskeleton.h"

class QTimer;

/// The original Kinect (Xbox 360 sensor, or Kinect for Windows v1), by
/// either of two ways, both loaded when the sensor is started rather than
/// linked, so the game builds with any compiler and runs without them:
///
/// - libfreenect with its skeleton tracker (freenect.dll, freenect_nui.dll
///   and libusb-1.0.dll beside the exe, the WinUSB driver from
///   freenect-driver-install, and Microsoft's body model fetched by it);
/// - or else the Kinect for Windows Runtime 1.8 (Kinect10.dll).
///
/// Either way it reports the player nearest the sensor about 30 times a
/// second, in the SDK's skeleton space. A sensor that is missing or
/// unplugged is looked for again every few seconds.
class KinectSensor : public QObject
{
    Q_OBJECT
public:
    enum class State { Off, Unavailable, NoModel, NoSensor, NoPlayer, Tracking };
    /// which way the sensor is read
    enum class Backend { None, Freenect, Runtime };
    /// what the tilt motor keeps in view (libfreenect only)
    enum class Framing { WholeBody, UpperBody };

    explicit KinectSensor(QObject* parent = nullptr);
    ~KinectSensor() override;

    /// libfreenect or the runtime is there, whether or not a sensor is plugged in
    static bool runtimeAvailable();

    void start();
    void stop();
    State state() const { return state_; }
    Backend backend() const { return backend_; }
    /// what is wrong, in a few words, when not tracking; may be empty
    QString detail() const { return detail_; }
    /// the motor's tilt in degrees, when known (libfreenect only)
    std::optional<qreal> tilt() const;
    /// how far the player's hips are from the Kinect, in metres, while tracking
    std::optional<qreal> distance() const;
    /// the Kinect tracks best from here to here, in metres
    static constexpr qreal NEAREST = 1.9;
    static constexpr qreal FARTHEST = 3.4;
    void setFraming(Framing framing);

    /// --kinect-check [SECONDS] and --kinect-record FILE [SECONDS] on the
    /// command line: track for a while, print what is seen (and write every
    /// skeleton to FILE), and give the exit code; nothing when neither is given
    static std::optional<int> commandLine(const QStringList& arguments, Framing framing);

signals:
    void stateChanged(KinectSensor::State state);
    void skeleton(const KinectSkeleton& skeleton);

private:
    struct Api;
    class Freenect;

    bool load();
    bool open();
    void close();
    void poll();
    void setState(State state, const QString& detail = QString());
    void deliver(KinectSkeleton skeleton, int generation);
    void pass(const KinectSkeleton& skeleton);
    void report(State state, const QString& detail, int generation);

    QLibrary library_;
    Api* api_;
    Freenect* freenect_;
    QTimer* timer_;
    QElapsedTimer clock_;
    State state_;
    Backend backend_ = Backend::None;
    QString detail_;
    Framing framing_ = Framing::WholeBody;
    int generation_ = 0;    // a start; what arrives from an earlier one is dropped
    KinectSkeletonFilter filter_;
    std::optional<qreal> distance_;
    bool open_;
    qreal retryAt_;     // seconds on clock_ for the next attempt to open
    qreal lastFrame_;   // seconds on clock_ of the last skeleton frame
};

#endif // KINECTSENSOR_H
