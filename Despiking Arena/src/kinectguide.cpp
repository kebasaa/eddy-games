/***************************************************************************
  kinectguide.cpp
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

#include "kinectguide.h"

#include "gameaudio.h"
#include "kinectsensor.h"

#include <QApplication>
#include <QDateTime>
#include <QKeyEvent>
#include <QPainter>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {

const QColor BACKGROUND(18, 20, 26);
const QColor TEXT(232, 234, 238);
const QColor DIM(150, 156, 168);
const QColor AMBER(232, 163, 23);
const QColor GOOD(120, 210, 110);
const QColor DANGER(230, 70, 60);

const qreal IN_VIEW_S = 1.0;        // in view this long before a take starts
const qreal COUNTDOWN_S = 3.0;
const qreal LOST_S = 1.5;           // out of view this long and the take starts again
const qreal FIRST_CALL_S = 2.0;     // the first call, after the start of a take
const qreal AFTER_LAST_CALL_S = 2.0;
const qreal WELL_DONE_S = 2.0;
const qreal CUE_SHOWN_S = 1.0;
// a take starts only with the player this far from the Kinect
const qreal NEAREST_M = 2.0;
const qreal FARTHEST_M = 3.2;

// both games' sounds: each plays only the one it has
const QStringList TICK { QStringLiteral("countdown"), QStringLiteral("coin") };
const QStringList GO { QStringLiteral("go"), QStringLiteral("checkpoint") };
const QStringList CALL { QStringLiteral("shot"), QStringLiteral("jump") };
const QStringList DONE { QStringLiteral("round_won"), QStringLiteral("level_clear") };
const QStringList LOST { QStringLiteral("escape"), QStringLiteral("hurt") };

} // namespace

QList<KinectGuide::Step> KinectGuide::steps()
{
    return {
        { QStringLiteral("01-stand"), tr("Stand still"),
          tr("Stand still, facing the screen, with your arms by your sides."), QString(), 0, 0.0, 6.0, true },
        { QStringLiteral("02-run"), tr("Run on the spot"),
          tr("Run on the spot, knees up, as if running in the game."), QString(), 0, 0.0, 10.0, true },
        { QStringLiteral("03-run-left"), tr("Run on the spot, to your left"),
          tr("Take a big step to your left, then run on the spot there."), QString(), 0, 0.0, 10.0, true },
        { QStringLiteral("04-jump"), tr("Jump"),
          tr("Stand still. Each time you see JUMP!, jump once, then stand still again."),
          tr("JUMP!"), 6, 3.0, 0.0, true },
        { QStringLiteral("05-squat"), tr("Squat"),
          tr("Each time you see SQUAT!, squat down and stand up again."),
          tr("SQUAT!"), 5, 3.5, 0.0, true },
        { QStringLiteral("06-throw"), tr("Throw"),
          tr("Each time you see THROW!, throw overarm towards the screen, like a ball."),
          tr("THROW!"), 5, 3.0, 0.0, true },
        { QStringLiteral("07-hands-up"), tr("Both hands up"),
          tr("Each time you see HANDS UP!, raise both hands above your head, hold them there "
             "for two seconds, and put them down again."),
          tr("HANDS UP!"), 4, 4.5, 0.0, false },
        { QStringLiteral("08-point"), tr("Point"),
          tr("Point at the screen with the hand nearer to it, and move it slowly around: "
             "left, right, up and down."), QString(), 0, 0.0, 12.0, false },
        { QStringLiteral("09-flick"), tr("Point and flick"),
          tr("Point at the screen. Each time you see FLICK!, flick that hand up quickly, then point "
             "again."), tr("FLICK!"), 6, 3.0, 0.0, false },
        { QStringLiteral("10-both-up-fast"), tr("Both hands up, quickly"),
          tr("Each time you see BOTH UP!, throw both hands up above your head, and bring them down "
             "again."), tr("BOTH UP!"), 4, 3.0, 0.0, false },
    };
}

KinectGuide::KinectGuide(const QString &folder, QWidget *parent) :
    QWidget(parent),
    steps_(steps()),
    folder_(folder),
    sensor_(new KinectSensor(this)),
    timer_(new QTimer(this))
{
    setWindowTitle(tr("Kinect recording"));
    setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, BACKGROUND);
    setPalette(palette);
    setFocusPolicy(Qt::StrongFocus);

    folder_.mkpath(QStringLiteral("."));
    clock_.start();
    connect(sensor_, &KinectSensor::skeleton, this, &KinectGuide::onSkeleton);
    connect(sensor_, &KinectSensor::stateChanged, this, qOverload<>(&QWidget::update));
    sensor_->setFraming(KinectSensor::Framing::WholeBody);
    sensor_->start();

    timer_->setInterval(33);
    connect(timer_, &QTimer::timeout, this, &KinectGuide::tick);
    timer_->start();
    beginStep();
}

KinectGuide::~KinectGuide()
{
    if (phase_ == Phase::Recording)
        endTake(false);
    sensor_->stop();
}

std::optional<int> KinectGuide::commandLine(const QStringList &arguments)
{
    const int at = arguments.indexOf(QStringLiteral("--kinect-guide"));
    if (at < 0)
        return std::nullopt;
    QString folder = arguments.value(at + 1);
    if (folder.isEmpty() || folder.startsWith(QStringLiteral("--")))
        folder = QDir(QCoreApplication::applicationDirPath())
                     .filePath(QStringLiteral("kinect-recordings/%1")
                                   .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    KinectGuide guide(folder);
    guide.showFullScreen();
    QApplication::exec();
    std::fprintf(stdout, "%d of %d takes recorded in %s\n", guide.kept_, int(guide.steps_.size()),
                 qPrintable(QDir::toNativeSeparators(guide.folder_.absolutePath())));
    std::fflush(stdout);
    return guide.finished() ? 0 : 1;
}

bool KinectGuide::finished() const
{
    return kept_ == steps_.size();
}

qreal KinectGuide::stepSeconds(const Step &step) const
{
    if (step.cue.isEmpty())
        return step.seconds;
    return FIRST_CALL_S + (step.repeats - 1) * step.every + AFTER_LAST_CALL_S + 0.5 * step.every;
}

// someone is tracked now, with the feet too if the step needs them
bool KinectGuide::inView() const
{
    const qreal now = clock_.elapsed() / 1000.0;
    if (now - skeletonAt_ > 0.5)
        return false;
    if (phase_ == Phase::Waiting || phase_ == Phase::Countdown)
    {
        const qreal away = skeleton_.at(KinectSkeleton::HipCentre).z();
        if (!skeleton_.has(KinectSkeleton::HipCentre) || away < NEAREST_M || away > FARTHEST_M)
            return false;
    }
    if (step_ >= steps_.size() || !steps_.at(step_).feet)
        return true;
    return skeleton_.has(KinectSkeleton::FootLeft) && skeleton_.has(KinectSkeleton::FootRight);
}

void KinectGuide::sound(const QStringList &names)
{
    for (const QString& name : names)
        GameAudio::instance().play(name);
}

void KinectGuide::beginStep()
{
    phase_ = step_ < steps_.size() ? Phase::Waiting : Phase::Done;
    phaseStart_ = clock_.elapsed() / 1000.0;
    inViewSince_ = -1.0;
    lostSince_ = -1.0;
    if (phase_ == Phase::Done)
    {
        sound(DONE);
        message_.clear();
    }
    update();
}

void KinectGuide::beginRecording()
{
    const Step& step = steps_.at(step_);
    file_.setFileName(folder_.filePath(step.file + QStringLiteral(".csv")));
    if (!file_.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        message_ = tr("Cannot write %1").arg(QDir::toNativeSeparators(file_.fileName()));
        return;
    }
    csv_.setDevice(&file_);
    csv_ << "t";
    for (int j = 0; j < KinectSkeleton::JointCount; ++j)
        csv_ << ",x" << j << ",y" << j << ",z" << j << ",tracked" << j;
    csv_ << ",cue\n";
    phase_ = Phase::Recording;
    phaseStart_ = clock_.elapsed() / 1000.0;
    callsMade_ = 0;
    pendingCue_.clear();
    lostSince_ = -1.0;
    message_.clear();
    sound(GO);
}

// a take ends: kept and on to the next step, or thrown away to do again
void KinectGuide::endTake(bool keep)
{
    csv_.flush();
    csv_.setDevice(nullptr);
    file_.close();
    if (!keep)
    {
        file_.remove();
        return;
    }
    ++kept_;
    phase_ = Phase::WellDone;
    phaseStart_ = clock_.elapsed() / 1000.0;
    sound(DONE);
}

void KinectGuide::onSkeleton(const KinectSkeleton &skeleton)
{
    skeleton_ = skeleton;
    skeletonAt_ = clock_.elapsed() / 1000.0;
    if (phase_ != Phase::Recording || !file_.isOpen())
        return;
    csv_ << QString::number(skeletonAt_ - phaseStart_, 'f', 3);
    for (int j = 0; j < KinectSkeleton::JointCount; ++j)
    {
        const QVector3D& p = skeleton.joints[j];
        csv_ << ',' << QString::number(p.x(), 'f', 4) << ',' << QString::number(p.y(), 'f', 4) << ','
             << QString::number(p.z(), 'f', 4) << ',' << (skeleton.tracked[j] ? 1 : 0);
    }
    csv_ << ',' << pendingCue_ << '\n';
    pendingCue_.clear();
}

void KinectGuide::tick()
{
    const qreal now = clock_.elapsed() / 1000.0;
    const qreal inPhase = now - phaseStart_;
    const bool seen = inView();
    switch (phase_)
    {
        case Phase::Waiting:
            if (!seen)
            {
                inViewSince_ = -1.0;
                break;
            }
            if (inViewSince_ < 0.0)
                inViewSince_ = now;
            if (now - inViewSince_ >= IN_VIEW_S)
            {
                phase_ = Phase::Countdown;
                phaseStart_ = now;
                lastCount_ = 0;
            }
            break;

        case Phase::Countdown:
        {
            if (!seen)
            {
                phase_ = Phase::Waiting;
                phaseStart_ = now;
                inViewSince_ = -1.0;
                break;
            }
            const int count = static_cast<int>(std::ceil(COUNTDOWN_S - inPhase));
            if (count != lastCount_ && count > 0)
            {
                lastCount_ = count;
                sound(TICK);
            }
            if (inPhase >= COUNTDOWN_S)
                beginRecording();
            break;
        }

        case Phase::Recording:
        {
            const Step& step = steps_.at(step_);
            // out of view for a while: this take starts again
            if (!seen)
            {
                if (lostSince_ < 0.0)
                    lostSince_ = now;
                if (now - lostSince_ >= LOST_S)
                {
                    endTake(false);
                    sound(LOST);
                    message_ = step.feet ? tr("I lost you, or your feet. Let's do that one again.")
                                         : tr("I lost you. Let's do that one again.");
                    phase_ = Phase::Waiting;
                    phaseStart_ = now;
                    inViewSince_ = -1.0;
                }
                break;
            }
            lostSince_ = -1.0;
            if (!step.cue.isEmpty() && callsMade_ < step.repeats
                && inPhase >= FIRST_CALL_S + callsMade_ * step.every)
            {
                ++callsMade_;
                pendingCue_ = QStringLiteral("%1-%2").arg(step.file.mid(3)).arg(callsMade_);
                shownCueAt_ = now;
                sound(CALL);
            }
            if (inPhase >= stepSeconds(step))
                endTake(true);
            break;
        }

        case Phase::WellDone:
            if (inPhase >= WELL_DONE_S)
            {
                ++step_;
                beginStep();
            }
            break;

        case Phase::Done:
            break;
    }
    update();
}

void KinectGuide::keyPressEvent(QKeyEvent *event)
{
    switch (event->key())
    {
        case Qt::Key_Escape:
        case Qt::Key_Q:
            close();
            return;
        case Qt::Key_S:
            // skip this movement
            if (phase_ == Phase::Recording)
                endTake(false);
            if (phase_ != Phase::Done)
            {
                ++step_;
                beginStep();
            }
            return;
        default:
            QWidget::keyPressEvent(event);
    }
}

void KinectGuide::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal w = width();
    const qreal h = height();
    const qreal now = clock_.elapsed() / 1000.0;
    const qreal inPhase = now - phaseStart_;
    const qreal margin = 0.05 * h;
    const QRectF text(margin, margin, 0.58 * w - margin, h - 2 * margin);
    const QRectF figure(0.6 * w, margin, 0.4 * w - margin, h - 2 * margin);

    auto font = [this, h](qreal share, bool bold)
    {
        QFont f = this->font();
        f.setPixelSize(std::max(12, static_cast<int>(share * h)));
        f.setBold(bold);
        return f;
    };
    auto write = [&](qreal& y, const QString& line, qreal share, bool bold, const QColor& colour, qreal gap = 0.02)
    {
        p.setFont(font(share, bold));
        p.setPen(colour);
        const QRectF room(text.left(), y, text.width(), text.bottom() - y);
        const QRectF used = p.boundingRect(room, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, line);
        p.drawText(room, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, line);
        y = used.bottom() + gap * h;
    };

    qreal y = text.top();
    if (phase_ == Phase::Done)
    {
        write(y, tr("All done. Thank you!"), 0.08, true, GOOD);
        write(y, tr("%1 of %2 movements recorded, in").arg(kept_).arg(steps_.size()), 0.035, false, TEXT, 0.01);
        write(y, QDir::toNativeSeparators(folder_.absolutePath()), 0.03, false, AMBER);
        write(y, tr("Press Esc to close."), 0.035, false, DIM);
        paintFigure(p, figure);
        return;
    }

    const Step& step = steps_.at(step_);
    write(y, tr("Movement %1 of %2").arg(step_ + 1).arg(steps_.size()), 0.035, false, DIM, 0.01);
    write(y, step.title, 0.08, true, AMBER);
    write(y, step.instruction, 0.045, false, TEXT, 0.04);

    // what happens now, big
    QString big;
    QColor bigColour = TEXT;
    QString small;
    switch (phase_)
    {
        case Phase::Waiting:
            big = tr("Get ready");
            small = !message_.isEmpty() ? message_
                    : step.feet ? tr("Stand 2–3 m from the Kinect, with your whole body, feet included, in view.")
                                : tr("Stand 2–3 m from the Kinect, facing the screen.");
            if (now - skeletonAt_ < 0.5 && skeleton_.has(KinectSkeleton::HipCentre))
            {
                const qreal away = skeleton_.at(KinectSkeleton::HipCentre).z();
                if (away < NEAREST_M)
                    small = tr("You're %1 m away: step back about %2 m.").arg(away, 0, 'f', 1)
                                .arg(2.5 - away, 0, 'f', 1);
                else if (away > FARTHEST_M)
                    small = tr("You're %1 m away: come about %2 m closer.").arg(away, 0, 'f', 1)
                                .arg(away - 2.5, 0, 'f', 1);
            }
            bigColour = DIM;
            break;
        case Phase::Countdown:
            big = QString::number(std::max(1, static_cast<int>(std::ceil(COUNTDOWN_S - inPhase))));
            small = tr("Recording starts after the countdown.");
            break;
        case Phase::Recording:
            if (!step.cue.isEmpty() && now - shownCueAt_ < CUE_SHOWN_S)
            {
                big = step.cue;
                bigColour = GOOD;
            }
            else if (step.cue.isEmpty())
            {
                big = tr("Go!");
                bigColour = GOOD;
            }
            else
            {
                big = callsMade_ < step.repeats ? tr("Wait for it…") : tr("Stand still…");
                bigColour = DIM;
            }
            small = tr("Recording: %1 s left").arg(std::max(0, static_cast<int>(std::ceil(stepSeconds(step) - inPhase))));
            if (lostSince_ >= 0.0)
                small = tr("Step back into view!");
            break;
        case Phase::WellDone:
            big = tr("Well done!");
            bigColour = GOOD;
            small = step_ + 1 < steps_.size() ? tr("Next: %1").arg(steps_.at(step_ + 1).title) : QString();
            break;
        case Phase::Done:
            break;
    }
    write(y, big, 0.16, true, bigColour, 0.01);
    if (!small.isEmpty())
        write(y, small, 0.035, false, lostSince_ >= 0.0 ? DANGER : TEXT);

    // the progress of the take
    if (phase_ == Phase::Recording)
    {
        const qreal share = std::clamp(inPhase / stepSeconds(step), 0.0, 1.0);
        const QRectF bar(text.left(), text.bottom() - 0.04 * h, text.width(), 0.025 * h);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(50, 54, 64));
        p.drawRoundedRect(bar, 4, 4);
        p.setBrush(AMBER);
        p.drawRoundedRect(QRectF(bar.left(), bar.top(), share * bar.width(), bar.height()), 4, 4);
    }
    p.setFont(font(0.022, false));
    p.setPen(DIM);
    p.drawText(QRectF(text.left(), text.bottom() - 0.01 * h, text.width(), 0.03 * h), Qt::AlignLeft | Qt::AlignTop,
               tr("S skips this movement · Esc stops"));

    paintFigure(p, figure);
}

// what the Kinect sees of the player: a stick figure, as in a mirror
void KinectGuide::paintFigure(QPainter &p, const QRectF &box) const
{
    using J = KinectSkeleton::Joint;
    p.setPen(QPen(QColor(60, 64, 76), 2));
    p.setBrush(QColor(28, 30, 38));
    p.drawRoundedRect(box, 12, 12);

    const qreal now = clock_.elapsed() / 1000.0;
    const bool fresh = now - skeletonAt_ < 0.5;
    QString status;
    QColor statusColour = DIM;
    switch (sensor_->state())
    {
        case KinectSensor::State::Tracking:
        {
            const qreal away = skeleton_.at(KinectSkeleton::HipCentre).z();
            const bool right = away >= NEAREST_M && away <= FARTHEST_M;
            status = !fresh ? tr("Looking for you…")
                     : tr("I can see you, %1 m away%2").arg(away, 0, 'f', 1)
                           .arg(right ? QString() : tr(" (2–3 m works best)"));
            statusColour = !fresh ? DIM : right ? GOOD : AMBER;
            break;
        }
        case KinectSensor::State::NoPlayer:
            status = tr("Nobody in view");
            break;
        default:
            status = sensor_->detail().isEmpty() ? tr("Looking for the Kinect…") : sensor_->detail();
            statusColour = DANGER;
            break;
    }
    QFont f = font();
    f.setPixelSize(std::max(12, static_cast<int>(0.03 * height())));
    p.setFont(f);
    p.setPen(statusColour);
    p.drawText(box.adjusted(12, 0, -12, -12), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap, status);
    if (!fresh)
        return;

    // 2.4 m of height across the box, centred on the hips
    const qreal scale = 0.85 * box.height() / 2.4;
    const QVector3D hip = skeleton_.at(J::HipCentre);
    auto at = [&](J joint)
    {
        const QVector3D v = skeleton_.at(joint);
        return QPointF(box.center().x() + (v.x() - hip.x()) * scale,
                       box.center().y() - 0.05 * box.height() - (v.y() - hip.y()) * scale);
    };
    const std::pair<J, J> bones[] {
        { J::HipCentre, J::Spine }, { J::Spine, J::ShoulderCentre }, { J::ShoulderCentre, J::Head },
        { J::ShoulderCentre, J::ShoulderLeft }, { J::ShoulderLeft, J::ElbowLeft }, { J::ElbowLeft, J::WristLeft },
        { J::WristLeft, J::HandLeft }, { J::ShoulderCentre, J::ShoulderRight }, { J::ShoulderRight, J::ElbowRight },
        { J::ElbowRight, J::WristRight }, { J::WristRight, J::HandRight }, { J::HipCentre, J::HipLeft },
        { J::HipLeft, J::KneeLeft }, { J::KneeLeft, J::AnkleLeft }, { J::AnkleLeft, J::FootLeft },
        { J::HipCentre, J::HipRight }, { J::HipRight, J::KneeRight }, { J::KneeRight, J::AnkleRight },
        { J::AnkleRight, J::FootRight }
    };
    p.setPen(QPen(TEXT, std::max(3.0, 0.008 * height()), Qt::SolidLine, Qt::RoundCap));
    for (const auto& [a, b] : bones)
    {
        if (skeleton_.has(a) && skeleton_.has(b))
            p.drawLine(at(a), at(b));
    }
    if (skeleton_.has(J::Head))
    {
        p.setBrush(TEXT);
        const qreal r = 0.11 * scale;
        p.drawEllipse(at(J::Head), r, r);
    }
    // missing feet, plainly: the steps that need them wait for them
    if (!skeleton_.has(J::FootLeft) || !skeleton_.has(J::FootRight))
    {
        p.setPen(DANGER);
        p.drawText(box.adjusted(12, 12, -12, 0), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                   tr("Your feet are not in view"));
    }
}
