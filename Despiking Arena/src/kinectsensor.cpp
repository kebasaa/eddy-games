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

// libfreenect's header brings in winsock.h, and with it windows.h
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include "kinectsensor.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QTextStream>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <thread>
#include <type_traits>
#include <vector>

// libfreenect's C interface, from third_party/libfreenect: only its types
// and function signatures are used, the functions are looked up at run time
#include "libfreenect.h"
#include "libfreenect_nui.h"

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
static_assert(KinectSkeleton::JointCount == FREENECT_NUI_BODY_JOINTS,
              "libfreenect's body joints must be the SDK's");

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

//> libfreenect, looked up once: freenect.dll (which brings libusb-1.0.dll)
//> and its skeleton tracker freenect_nui.dll, beside the exe. Both are C
//> libraries, so it does not matter which compiler built them.
struct FreenectApi
{
    QLibrary core { QStringLiteral("freenect") };
    QLibrary nui { QStringLiteral("freenect_nui") };
    bool loaded = false;

    decltype(&freenect_init) init = nullptr;
    decltype(&freenect_shutdown) shutdown = nullptr;
    decltype(&freenect_set_log_level) setLogLevel = nullptr;
    decltype(&freenect_select_subdevices) selectSubdevices = nullptr;
    decltype(&freenect_num_devices) numDevices = nullptr;
    decltype(&freenect_open_device) openDevice = nullptr;
    decltype(&freenect_close_device) closeDevice = nullptr;
    decltype(&freenect_set_user) setUser = nullptr;
    decltype(&freenect_get_user) getUser = nullptr;
    decltype(&freenect_set_depth_callback) setDepthCallback = nullptr;
    decltype(&freenect_find_depth_mode) findDepthMode = nullptr;
    decltype(&freenect_set_depth_mode) setDepthMode = nullptr;
    decltype(&freenect_set_depth_range) setDepthRange = nullptr;
    decltype(&freenect_start_depth) startDepth = nullptr;
    decltype(&freenect_stop_depth) stopDepth = nullptr;
    decltype(&freenect_process_events_timeout) processEvents = nullptr;
    decltype(&freenect_update_tilt_state) updateTiltState = nullptr;
    decltype(&freenect_get_tilt_state) getTiltState = nullptr;
    decltype(&freenect_get_tilt_degs) getTiltDegs = nullptr;
    decltype(&freenect_set_tilt_degs) setTiltDegs = nullptr;
    decltype(&freenect_set_led) setLed = nullptr;

    decltype(&freenect_nui_create) nuiCreate = nullptr;
    decltype(&freenect_nui_destroy) nuiDestroy = nullptr;
    decltype(&freenect_nui_reset) nuiReset = nullptr;
    decltype(&freenect_nui_process) nuiProcess = nullptr;
    decltype(&freenect_nui_suggest_tilt) suggestTilt = nullptr;
    decltype(&freenect_nui_tilt_changed) tiltChanged = nullptr;
    decltype(&freenect_nui_smoother_create) smootherCreate = nullptr;
    decltype(&freenect_nui_smoother_destroy) smootherDestroy = nullptr;
    decltype(&freenect_nui_smooth) smooth = nullptr;

    FreenectApi()
    {
        if (!core.load() || !nui.load())
            return;
        auto get = [](QLibrary& library, auto& function, const char* name)
        {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(library.resolve(name));
            return function != nullptr;
        };
        loaded = get(core, init, "freenect_init") && get(core, shutdown, "freenect_shutdown")
                 && get(core, setLogLevel, "freenect_set_log_level")
                 && get(core, selectSubdevices, "freenect_select_subdevices")
                 && get(core, numDevices, "freenect_num_devices")
                 && get(core, openDevice, "freenect_open_device")
                 && get(core, closeDevice, "freenect_close_device")
                 && get(core, setUser, "freenect_set_user") && get(core, getUser, "freenect_get_user")
                 && get(core, setDepthCallback, "freenect_set_depth_callback")
                 && get(core, findDepthMode, "freenect_find_depth_mode")
                 && get(core, setDepthMode, "freenect_set_depth_mode")
                 && get(core, setDepthRange, "freenect_set_depth_range")
                 && get(core, startDepth, "freenect_start_depth") && get(core, stopDepth, "freenect_stop_depth")
                 && get(core, processEvents, "freenect_process_events_timeout")
                 && get(core, updateTiltState, "freenect_update_tilt_state")
                 && get(core, getTiltState, "freenect_get_tilt_state")
                 && get(core, getTiltDegs, "freenect_get_tilt_degs")
                 && get(core, setTiltDegs, "freenect_set_tilt_degs") && get(core, setLed, "freenect_set_led")
                 && get(nui, nuiCreate, "freenect_nui_create") && get(nui, nuiDestroy, "freenect_nui_destroy")
                 && get(nui, nuiReset, "freenect_nui_reset") && get(nui, nuiProcess, "freenect_nui_process")
                 && get(nui, suggestTilt, "freenect_nui_suggest_tilt")
                 && get(nui, tiltChanged, "freenect_nui_tilt_changed")
                 && get(nui, smootherCreate, "freenect_nui_smoother_create")
                 && get(nui, smootherDestroy, "freenect_nui_smoother_destroy")
                 && get(nui, smooth, "freenect_nui_smooth");
    }
};

FreenectApi& freenectApi()
{
    static FreenectApi api;
    return api;
}

const int DEPTH_WIDTH = 640;
const int DEPTH_HEIGHT = 480;
// the motor's range, and the smallest move worth making
const double TILT_LIMIT = 27.0;
const double TILT_STEP = 2.0;

} // namespace

struct KinectSensor::Api
{
    NuiInitializeFn initialize = nullptr;
    NuiShutdownFn shutdown = nullptr;
    NuiSkeletonTrackingEnableFn trackingEnable = nullptr;
    NuiSkeletonGetNextFrameFn nextFrame = nullptr;
    NuiTransformSmoothFn smooth = nullptr;
};

//> The libfreenect way, on a thread of its own: open the Kinect, stream
//> 640x480 depth in millimetres, track it with freenect_nui and smooth it
//> as the SDK does, and hand the nearest tracked player to the sensor on
//> the main thread. It keeps the player framed with the tilt motor, and
//> when the Kinect is missing or goes, it tries again every few seconds.
class KinectSensor::Freenect
{
public:
    explicit Freenect(KinectSensor* sensor) :
        sensor_(sensor),
        depth_(size_t(DEPTH_WIDTH) * DEPTH_HEIGHT)
    {
    }

    ~Freenect()
    {
        stop();
    }

    void start(int generation)
    {
        stop();
        running_ = true;
        thread_ = std::thread([this, generation]() { run(generation); });
    }

    void stop()
    {
        running_ = false;
        if (thread_.joinable())
            thread_.join();
    }

    std::atomic<int> framing { 0 };
    std::atomic<double> tilt { std::nan("") };

private:
    static void onDepth(freenect_device* dev, void* depth, uint32_t timestamp)
    {
        auto* self = static_cast<Freenect*>(freenectApi().getUser(dev));
        const auto* from = static_cast<const uint16_t*>(depth);
        std::copy(from, from + self->depth_.size(), self->depth_.begin());
        self->timestamp_ = timestamp;
        self->fresh_ = true;
    }

    // on the main thread: a state, or a skeleton, unless the sensor has
    // been stopped or started again since
    void report(State state, const QString& detail, int generation)
    {
        QMetaObject::invokeMethod(sensor_, [sensor = sensor_, state, detail, generation]()
        {
            sensor->report(state, detail, generation);
        }, Qt::QueuedConnection);
    }

    void deliver(const KinectSkeleton& skeleton, int generation)
    {
        QMetaObject::invokeMethod(sensor_, [sensor = sensor_, skeleton, generation]()
        {
            sensor->deliver(skeleton, generation);
        }, Qt::QueuedConnection);
    }

    // a pause that ends early when stopped
    void wait(int milliseconds)
    {
        for (int waited = 0; waited < milliseconds && running_; waited += 50)
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    void run(int generation)
    {
        const FreenectApi& f = freenectApi();
        freenect_nui* nui = f.nuiCreate(nullptr, 0);
        if (!nui)
        {
            report(State::NoModel, tr("the body model is missing: fetch it with "
                                      "freenect-driver-install --fetch-nui-models"), generation);
            while (running_)
                wait(200);
            return;
        }
        freenect_nui_smoother* smoother = f.smootherCreate();
        const freenect_nui_smoothing smoothing = FREENECT_NUI_SMOOTHING_DEFAULT;

        while (running_)
        {
            freenect_context* context = nullptr;
            freenect_device* device = nullptr;
            if (f.init(&context, nullptr) >= 0)
            {
                f.setLogLevel(context, FREENECT_LOG_FATAL);
                f.selectSubdevices(context, static_cast<freenect_device_flags>(FREENECT_DEVICE_CAMERA
                                                                               | FREENECT_DEVICE_MOTOR));
                if (f.numDevices(context) < 1 || f.openDevice(context, &device, 0) < 0)
                    device = nullptr;
            }
            if (!device)
            {
                if (context)
                    f.shutdown(context);
                report(State::NoSensor, tr("no Kinect found: is it plugged in, on its power adapter, with "
                                           "its driver installed (freenect-driver-install)?"), generation);
                wait(3000);
                continue;
            }

            f.setUser(device, this);
            f.setDepthMode(device, f.findDepthMode(FREENECT_RESOLUTION_MEDIUM, FREENECT_DEPTH_MM));
            f.setDepthRange(device, FREENECT_DEPTH_RANGE_FULL);
            f.setDepthCallback(device, &Freenect::onDepth);
            fresh_ = false;
            if (f.startDepth(device) < 0)
            {
                f.closeDevice(device);
                f.shutdown(context);
                report(State::NoSensor, tr("the Kinect's depth camera would not start"), generation);
                wait(3000);
                continue;
            }
            f.nuiReset(nui);
            f.setLed(device, LED_GREEN);
            report(State::NoPlayer, QString(), generation);

            auto lastFrame = std::chrono::steady_clock::now();
            auto lastTilt = lastFrame - std::chrono::seconds(2);
            bool someone = false;
            bool silent = false;
            while (running_)
            {
                timeval timeout { 0, 50000 };
                if (f.processEvents(context, &timeout) < 0)
                    break;
                const auto now = std::chrono::steady_clock::now();
                if (now - lastTilt > std::chrono::seconds(1) && f.updateTiltState(device) >= 0)
                {
                    // while the motor moves, the reading can be far outside its range
                    const double degrees = f.getTiltDegs(f.getTiltState(device));
                    if (std::abs(degrees) <= TILT_LIMIT + 4.0)
                        tilt = degrees;
                    lastTilt = now;
                }
                if (!fresh_)
                {
                    // plugged in, but no images: mostly the power, or the USB port
                    if (!silent && now - lastFrame > std::chrono::seconds(3))
                    {
                        silent = true;
                        report(State::NoSensor, tr("the Kinect sends no depth images: check its power "
                                                   "adapter, and try a USB port directly on the computer"),
                               generation);
                    }
                    continue;
                }
                fresh_ = false;
                lastFrame = now;
                if (silent)
                {
                    silent = false;
                    someone = true;     // so that the next frame reports again
                }

                freenect_nui_frame frame {};
                if (f.nuiProcess(nui, depth_.data(), timestamp_, &frame) < 0)
                    continue;
                f.smooth(smoother, &frame, &smoothing);

                // the tracked player nearest the sensor
                const freenect_nui_skeleton* nearest = nullptr;
                for (const auto& user : frame.users)
                {
                    if (user.state == FREENECT_NUI_USER_TRACKED
                        && (!nearest || user.position.z < nearest->position.z))
                        nearest = &user;
                }
                if (!nearest)
                {
                    if (someone)
                        report(State::NoPlayer, QString(), generation);
                    someone = false;
                }
                else
                {
                    someone = true;
                    KinectSkeleton skeleton;
                    for (int j = 0; j < KinectSkeleton::JointCount; ++j)
                    {
                        const freenect_nui_point& p = nearest->joints[j];
                        skeleton.joints[j] = QVector3D(p.x, p.y, p.z);
                        skeleton.tracked[j] = nearest->joint_state[j] != FREENECT_NUI_JOINT_NOT_TRACKED;
                    }
                    deliver(skeleton, generation);
                }

                // the player kept in view with the motor, as the game needs
                const float change = f.suggestTilt(nui, static_cast<freenect_nui_framing>(framing.load()));
                if (change != 0.0f && f.updateTiltState(device) >= 0)
                {
                    const double from = f.getTiltDegs(f.getTiltState(device));
                    if (std::abs(from) > TILT_LIMIT + 4.0)
                        continue;       // still moving from the last time
                    const double to = std::clamp(from + change, -TILT_LIMIT, TILT_LIMIT);
                    if (std::abs(to - from) >= TILT_STEP && f.setTiltDegs(device, to) >= 0)
                        f.tiltChanged(nui, static_cast<float>(to - from));
                }
            }

            f.setLed(device, LED_BLINK_GREEN);
            f.stopDepth(device);
            f.closeDevice(device);
            f.shutdown(context);
            tilt = std::nan("");
            if (running_)
            {
                report(State::NoSensor, tr("the Kinect was disconnected"), generation);
                wait(3000);
            }
        }
        f.smootherDestroy(smoother);
        f.nuiDestroy(nui);
    }

    static QString tr(const char* text)
    {
        return QCoreApplication::translate("KinectSensor", text);
    }

    KinectSensor* sensor_;
    std::thread thread_;
    std::atomic<bool> running_ { false };
    // filled by the depth callback, which runs on this thread inside processEvents
    std::vector<uint16_t> depth_;
    uint32_t timestamp_ = 0;
    bool fresh_ = false;
};

KinectSensor::KinectSensor(QObject *parent) :
    QObject(parent),
    library_(QString::fromLatin1(LIBRARY_NAME)),
    api_(new Api),
    freenect_(new Freenect(this)),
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
    delete freenect_;
    delete api_;
}

bool KinectSensor::runtimeAvailable()
{
    static const bool available = []()
    {
        if (freenectApi().loaded)
            return true;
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
    ++generation_;
    if (freenectApi().loaded)
    {
        backend_ = Backend::Freenect;
        setState(State::NoSensor, tr("looking for the Kinect…"));
        freenect_->framing = framing_ == Framing::UpperBody ? FREENECT_NUI_FRAME_UPPER_BODY
                                                            : FREENECT_NUI_FRAME_BODY;
        freenect_->start(generation_);
        return;
    }
    if (!load())
    {
        backend_ = Backend::None;
        setState(State::Unavailable, tr("neither libfreenect nor the Kinect for Windows Runtime was found"));
        return;
    }
    backend_ = Backend::Runtime;
    setState(State::NoSensor, tr("looking for the Kinect…"));
    retryAt_ = 0.0;
    timer_->start();
    poll();
}

void KinectSensor::stop()
{
    ++generation_;
    freenect_->stop();
    timer_->stop();
    close();
    setState(State::Off);
}

std::optional<qreal> KinectSensor::distance() const
{
    return state_ == State::Tracking ? distance_ : std::nullopt;
}

std::optional<qreal> KinectSensor::tilt() const
{
    const double degrees = freenect_->tilt.load();
    if (backend_ != Backend::Freenect || std::isnan(degrees))
        return std::nullopt;
    return degrees;
}

void KinectSensor::setFraming(Framing framing)
{
    framing_ = framing;
    freenect_->framing = framing == Framing::UpperBody ? FREENECT_NUI_FRAME_UPPER_BODY
                                                       : FREENECT_NUI_FRAME_BODY;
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
            setState(State::NoSensor, tr("looking for the Kinect…"));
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
            setState(State::NoSensor, tr("looking for the Kinect…"));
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
    pass(skeleton);
}

// every skeleton, either way, through the glitch filter to the game
void KinectSensor::pass(const KinectSkeleton &skeleton)
{
    if (state_ != State::Tracking)
        filter_.reset();
    setState(State::Tracking);
    const std::optional<KinectSkeleton> kept = filter_.filter(skeleton);
    if (!kept)
        return;
    if (kept->has(KinectSkeleton::HipCentre))
        distance_ = kept->at(KinectSkeleton::HipCentre).z();
    emit this->skeleton(*kept);
}

void KinectSensor::setState(State state, const QString& detail)
{
    if (state_ == state && detail_ == detail)
        return;
    state_ = state;
    detail_ = detail;
    emit stateChanged(state);
}

// from the libfreenect thread
void KinectSensor::report(State state, const QString &detail, int generation)
{
    if (generation == generation_ && state_ != State::Off)
        setState(state, detail);
}

void KinectSensor::deliver(KinectSkeleton skeleton, int generation)
{
    if (generation != generation_ || state_ == State::Off)
        return;
    skeleton.time = clock_.elapsed() / 1000.0;
    pass(skeleton);
}

//> --kinect-check and --kinect-record: the sensor alone, without a window.
//> Once a second it prints what it sees of the nearest player (where the
//> head, hands, hips and feet are, in metres, and whether the feet are in
//> view) and the motor's tilt; --kinect-record also writes every skeleton
//> to a CSV file, to tune the gestures on. The exit code is 0 when somebody
//> was tracked.
std::optional<int> KinectSensor::commandLine(const QStringList &arguments, Framing framing)
{
    const int checkAt = arguments.indexOf(QStringLiteral("--kinect-check"));
    const int recordAt = arguments.indexOf(QStringLiteral("--kinect-record"));
    if (checkAt < 0 && recordAt < 0)
        return std::nullopt;

    QString path;
    int seconds = 20;
    int secondsAt = checkAt + 1;
    if (recordAt >= 0)
    {
        path = arguments.value(recordAt + 1);
        seconds = 30;
        secondsAt = recordAt + 2;
        if (path.isEmpty() || path.startsWith(QStringLiteral("--")))
        {
            std::fprintf(stdout, "usage: --kinect-record FILE [SECONDS]\n");
            return 2;
        }
    }
    bool number = false;
    const int given = arguments.value(secondsAt).toInt(&number);
    if (number && given > 0)
        seconds = given;

    QFile file(path);
    QTextStream csv(&file);
    if (!path.isEmpty())
    {
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            std::fprintf(stdout, "cannot write %s\n", qPrintable(path));
            return 2;
        }
        csv << "t";
        for (int j = 0; j < KinectSkeleton::JointCount; ++j)
            csv << ",x" << j << ",y" << j << ",z" << j << ",tracked" << j;
        csv << "\n";
    }

    auto names = [](State state)
    {
        switch (state)
        {
            case State::Off: return "off";
            case State::Unavailable: return "unavailable";
            case State::NoModel: return "no body model";
            case State::NoSensor: return "no sensor";
            case State::NoPlayer: return "nobody in view";
            case State::Tracking: return "tracking";
        }
        return "?";
    };
    auto point = [](const KinectSkeleton& s, int joint)
    {
        if (!s.tracked[joint])
            return QStringLiteral("      -       ");
        const QVector3D& p = s.joints[joint];
        return QStringLiteral("(%1 %2 %3)").arg(p.x(), 5, 'f', 2).arg(p.y(), 5, 'f', 2).arg(p.z(), 4, 'f', 2);
    };

    KinectSensor sensor;
    sensor.setFraming(framing);
    KinectSkeleton last;
    bool fresh = false;
    int frames = 0, trackedSeconds = 0, feetSeconds = 0;
    QObject::connect(&sensor, &KinectSensor::skeleton, [&](const KinectSkeleton& s)
    {
        last = s;
        fresh = true;
        ++frames;
        if (file.isOpen())
        {
            csv << QString::number(s.time, 'f', 3);
            for (int j = 0; j < KinectSkeleton::JointCount; ++j)
            {
                const QVector3D& p = s.joints[j];
                csv << ',' << QString::number(p.x(), 'f', 4) << ',' << QString::number(p.y(), 'f', 4)
                    << ',' << QString::number(p.z(), 'f', 4) << ',' << (s.tracked[j] ? 1 : 0);
            }
            csv << "\n";
        }
    });

    sensor.start();
    std::fprintf(stdout, "Kinect check for %d s%s%s: stand 2-3 m in front of the Kinect\n", seconds,
                 path.isEmpty() ? "" : ", recording to ", qPrintable(path));
    std::fprintf(stdout, "way: %s\n", sensor.backend() == Backend::Freenect ? "libfreenect"
                                    : sensor.backend() == Backend::Runtime  ? "Kinect for Windows Runtime"
                                                                           : "none");
    std::fflush(stdout);

    QEventLoop loop;
    int second = 0;
    QTimer tick;
    tick.setInterval(1000);
    QObject::connect(&tick, &QTimer::timeout, [&]()
    {
        ++second;
        const auto tilt = sensor.tilt();
        const QString tiltText = tilt ? QStringLiteral("%1").arg(*tilt, 0, 'f', 0) : QStringLiteral("?");
        if (fresh && sensor.state() == State::Tracking)
        {
            using J = KinectSkeleton::Joint;
            const bool feet = last.tracked[J::FootLeft] && last.tracked[J::FootRight];
            ++trackedSeconds;
            feetSeconds += feet ? 1 : 0;
            std::fprintf(stdout, "%3d s  tilt %s  head %s  hands %s %s  hips %s  feet %s %s%s\n", second,
                         qPrintable(tiltText), qPrintable(point(last, J::Head)),
                         qPrintable(point(last, J::HandLeft)), qPrintable(point(last, J::HandRight)),
                         qPrintable(point(last, J::HipCentre)), qPrintable(point(last, J::FootLeft)),
                         qPrintable(point(last, J::FootRight)), feet ? "" : "  (feet not in view)");
        }
        else
        {
            const QString detail = sensor.detail();
            std::fprintf(stdout, "%3d s  tilt %s  %s%s%s\n", second, qPrintable(tiltText), names(sensor.state()),
                         detail.isEmpty() ? "" : ": ", qPrintable(detail));
        }
        std::fflush(stdout);
        fresh = false;
        const bool hopeless = sensor.state() == State::Unavailable || sensor.state() == State::NoModel;
        if (second >= seconds || hopeless)
            loop.quit();
    });
    tick.start();
    loop.exec();
    sensor.stop();

    std::fprintf(stdout, "tracked in %d of %d s, with the feet in view in %d; %d skeletons%s%s\n",
                 trackedSeconds, second, feetSeconds, frames, path.isEmpty() ? "" : " written to ",
                 qPrintable(path));
    std::fflush(stdout);
    return trackedSeconds > 0 ? 0 : 1;
}
