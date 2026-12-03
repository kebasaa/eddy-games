/***************************************************************************
  kinectguide.h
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

#ifndef KINECTGUIDE_H
#define KINECTGUIDE_H

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QList>
#include <QTextStream>
#include <QWidget>

#include <optional>

#include "kinectskeleton.h"

class KinectSensor;
class QTimer;

/// A guided recording, to tune the Kinect gestures on real movement. Full
/// screen and readable from a few metres, it takes the player through each
/// movement the games use, one take at a time: it waits until they are in
/// view, counts down, and for movements made a few times calls each one
/// ("JUMP!") with a sound. It shows what the Kinect sees as a stick figure,
/// and starts a take again if it loses the player. Each take goes to its own
/// CSV file: the time from the start of the take, the 20 joints, and the
/// moment of each call.
class KinectGuide : public QWidget
{
    Q_OBJECT
public:
    explicit KinectGuide(const QString& folder, QWidget* parent = nullptr);
    ~KinectGuide() override;

    /// --kinect-guide [FOLDER]: the guide, full screen, until it is done or
    /// Esc; the takes go to FOLDER, by default a new folder in
    /// kinect-recordings beside the exe. Nothing when not asked for.
    static std::optional<int> commandLine(const QStringList& arguments);

    bool finished() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    struct Step
    {
        QString file;           // the take's file, without .csv
        QString title;
        QString instruction;
        QString cue;            // called for each repetition; empty: one long take
        int repeats;
        qreal every;            // seconds between calls
        qreal seconds;          // a take without calls
        bool feet;              // the feet must be in view
    };
    enum class Phase { Waiting, Countdown, Recording, WellDone, Done };

    static QList<Step> steps();
    qreal stepSeconds(const Step& step) const;
    bool inView() const;
    void tick();
    void beginStep();
    void beginRecording();
    void endTake(bool keep);
    void onSkeleton(const KinectSkeleton& skeleton);
    void sound(const QStringList& names);
    void paintFigure(QPainter& p, const QRectF& box) const;

    QList<Step> steps_;
    QDir folder_;
    KinectSensor* sensor_;
    QTimer* timer_;
    QElapsedTimer clock_;
    int step_ = 0;
    Phase phase_ = Phase::Waiting;
    qreal phaseStart_ = 0.0;    // seconds on clock_
    qreal inViewSince_ = -1.0;
    qreal lostSince_ = -1.0;
    int callsMade_ = 0;
    QString pendingCue_;        // written with the next skeleton
    qreal shownCueAt_ = -10.0;
    QString message_;           // a word to the player, such as why a take restarts
    int lastCount_ = 0;
    KinectSkeleton skeleton_;
    qreal skeletonAt_ = -10.0;
    QFile file_;
    QTextStream csv_;
    int kept_ = 0;
};

#endif // KINECTGUIDE_H
