/***************************************************************************
  kinectsensor.cpp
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

#include "kinectsensor.h"

#include <QTimer>

#include <limits>

namespace {

//> The few types of the Kinect for Windows SDK 1.8 (NuiApi.h, NuiSensor.h,
//> NuiSkeleton.h) the skeleton stream needs, declared here because the
//> SDK's headers only build with MSVC. The layouts must match the SDK's
//> exactly; the sizes are pinned below.

#ifdef _WIN32
#define NUIAPI __stdcall
#else
#define NUIAPI
#endif

using HRESULT = qint32;
using DWORD = quint32;
using HANDLE = void*;

struct Vector4
{
    float x, y, z, w;
};

const int NUI_SKELETON_COUNT = 6;
const int NUI_SKELETON_POSITION_COUNT = 20;

// NUI_SKELETON_TRACKING_STATE and NUI_SKELETON_POSITION_TRACKING_STATE
const qint32 NUI_SKELETON_TRACKED = 2;
const qint32 NUI_SKELETON_POSITION_NOT_TRACKED = 0;

struct NUI_SKELETON_DATA
{
    qint32 eTrackingState;
    DWORD dwTrackingID;
    DWORD dwEnrollmentIndex;
    DWORD dwUserIndex;
    Vector4 Position;
    Vector4 SkeletonPositions[NUI_SKELETON_POSITION_COUNT];
    qint32 eSkeletonPositionTrackingState[NUI_SKELETON_POSITION_COUNT];
    DWORD dwQualityFlags;
};

struct NUI_SKELETON_FRAME
{
    qint64 liTimeStamp;     // LARGE_INTEGER
    DWORD dwFrameNumber;
    DWORD dwFlags;
    Vector4 vFloorClipPlane;
    Vector4 vNormalToGravity;
    NUI_SKELETON_DATA SkeletonData[NUI_SKELETON_COUNT];
};

struct NUI_TRANSFORM_SMOOTH_PARAMETERS
{
    float fSmoothing;
    float fCorrection;
    float fPrediction;
    float fJitterRadius;
    float fMaxDeviationRadius;
};

static_assert(sizeof(Vector4) == 16, "Vector4 must match the Kinect SDK");
static_assert(sizeof(NUI_SKELETON_DATA) == 436, "NUI_SKELETON_DATA must match the Kinect SDK");
static_assert(sizeof(NUI_SKELETON_FRAME) == 2664, "NUI_SKELETON_FRAME must match the Kinect SDK");
static_assert(sizeof(NUI_TRANSFORM_SMOOTH_PARAMETERS) == 20,
              "NUI_TRANSFORM_SMOOTH_PARAMETERS must match the Kinect SDK");
static_assert(KinectSkeleton::JointCount == NUI_SKELETON_POSITION_COUNT,
              "the joints must be the SDK's");

const DWORD NUI_INITIALIZE_FLAG_USES_SKELETON = 0x00000008;

using NuiInitializeFn = HRESULT (NUIAPI *)(DWORD dwFlags);
using NuiShutdownFn = void (NUIAPI *)();
using NuiSkeletonTrackingEnableFn = HRESULT (NUIAPI *)(HANDLE hNextFrameEvent, DWORD dwFlags);
using NuiSkeletonGetNextFrameFn = HRESULT (NUIAPI *)(DWORD dwMillisecondsToWait,
                                                     NUI_SKELETON_FRAME* pSkeletonFrame);
using NuiTransformSmoothFn = HRESULT (NUIAPI *)(NUI_SKELETON_FRAME* pSkeletonFrame,
                                                const NUI_TRANSFORM_SMOOTH_PARAMETERS* pParams);

bool succeeded(HRESULT hr)
{
    return hr >= 0;
}

const char* const LIBRARY_NAME = "Kinect10";
const int POLL_MS = 33;
const qreal RETRY_S = 3.0;
// with a sensor attached, frames keep coming even with nobody in view; this
// long without one means it has gone
const qreal SILENCE_S = 2.0;

// moderate smoothing: steady enough to aim with, quick enough to jump with
const NUI_TRANSFORM_SMOOTH_PARAMETERS SMOOTHING { 0.5f, 0.5f, 0.5f, 0.05f, 0.04f };

} // namespace

struct KinectSensor::Api
{
    NuiInitializeFn initialize = nullptr;
    NuiShutdownFn shutdown = nullptr;
    NuiSkeletonTrackingEnableFn trackingEnable = nullptr;
    NuiSkeletonGetNextFrameFn nextFrame = nullptr;
    NuiTransformSmoothFn smooth = nullptr;
};

KinectSensor::KinectSensor(QObject *parent) :
    QObject(parent),
    library_(QString::fromLatin1(LIBRARY_NAME)),
    api_(new Api),
    timer_(new QTimer(this)),
    state_(State::Off),
    open_(false),
    retryAt_(0.0),
    lastFrame_(0.0)
{
    timer_->setInterval(POLL_MS);
    connect(timer_, &QTimer::timeout, this, &KinectSensor::poll);
    clock_.start();
}

KinectSensor::~KinectSensor()
{
    stop();
    delete api_;
}

bool KinectSensor::runtimeAvailable()
{
    static const bool available = []()
    {
        QLibrary library(QString::fromLatin1(LIBRARY_NAME));
        const bool ok = library.load() && library.resolve("NuiInitialize")
                        && library.resolve("NuiSkeletonGetNextFrame");
        library.unload();
        return ok;
    }();
    return available;
}

void KinectSensor::start()
{
    if (state_ != State::Off)
        return;
    if (!load())
    {
        setState(State::Unavailable);
        return;
    }
    setState(State::NoSensor);
    retryAt_ = 0.0;
    timer_->start();
    poll();
}

void KinectSensor::stop()
{
    timer_->stop();
    close();
    setState(State::Off);
}

bool KinectSensor::load()
{
    if (api_->initialize)
        return true;
    if (!library_.load())
        return false;

    api_->initialize = reinterpret_cast<NuiInitializeFn>(library_.resolve("NuiInitialize"));
    api_->shutdown = reinterpret_cast<NuiShutdownFn>(library_.resolve("NuiShutdown"));
    api_->trackingEnable = reinterpret_cast<NuiSkeletonTrackingEnableFn>(
        library_.resolve("NuiSkeletonTrackingEnable"));
    api_->nextFrame = reinterpret_cast<NuiSkeletonGetNextFrameFn>(
        library_.resolve("NuiSkeletonGetNextFrame"));
    api_->smooth = reinterpret_cast<NuiTransformSmoothFn>(library_.resolve("NuiTransformSmooth"));

    if (!api_->initialize || !api_->shutdown || !api_->trackingEnable || !api_->nextFrame)
    {
        *api_ = Api();
        library_.unload();
        return false;
    }
    return true;
}

bool KinectSensor::open()
{
    if (!succeeded(api_->initialize(NUI_INITIALIZE_FLAG_USES_SKELETON)))
        return false;
    // default tracking: standing players, the two nearest tracked fully
    if (!succeeded(api_->trackingEnable(nullptr, 0)))
    {
        api_->shutdown();
        return false;
    }
    open_ = true;
    lastFrame_ = clock_.elapsed() / 1000.0;
    return true;
}

void KinectSensor::close()
{
    if (open_)
        api_->shutdown();
    open_ = false;
}

void KinectSensor::poll()
{
    const qreal now = clock_.elapsed() / 1000.0;

    if (!open_)
    {
        if (now < retryAt_)
            return;
        retryAt_ = now + RETRY_S;
        if (!open())
        {
            setState(State::NoSensor);
            return;
        }
        setState(State::NoPlayer);
    }

    // S_OK only: E_NUI_FRAME_NO_DATA and the rest mean no new frame
    NUI_SKELETON_FRAME frame {};
    if (api_->nextFrame(0, &frame) != 0)
    {
        // no new frame yet; a long silence means the sensor was unplugged
        if (now - lastFrame_ > SILENCE_S)
        {
            close();
            retryAt_ = now + RETRY_S;
            setState(State::NoSensor);
        }
        return;
    }
    lastFrame_ = now;
    if (api_->smooth)
        api_->smooth(&frame, &SMOOTHING);

    // the tracked player nearest the sensor
    int nearest = -1;
    float nearestZ = std::numeric_limits<float>::max();
    for (int i = 0; i < NUI_SKELETON_COUNT; ++i)
    {
        const auto& data = frame.SkeletonData[i];
        if (data.eTrackingState == NUI_SKELETON_TRACKED && data.Position.z < nearestZ)
        {
            nearest = i;
            nearestZ = data.Position.z;
        }
    }
    if (nearest < 0)
    {
        setState(State::NoPlayer);
        return;
    }

    const auto& data = frame.SkeletonData[nearest];
    KinectSkeleton skeleton;
    skeleton.time = now;
    for (int j = 0; j < KinectSkeleton::JointCount; ++j)
    {
        const Vector4& v = data.SkeletonPositions[j];
        skeleton.joints[j] = QVector3D(v.x, v.y, v.z);
        skeleton.tracked[j] = data.eSkeletonPositionTrackingState[j]
                              != NUI_SKELETON_POSITION_NOT_TRACKED;
    }
    setState(State::Tracking);
    emit this->skeleton(skeleton);
}

void KinectSensor::setState(State state)
{
    if (state_ == state)
        return;
    state_ = state;
    emit stateChanged(state);
}
