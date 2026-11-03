/***************************************************************************
  gameaudio.cpp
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

#include "gameaudio.h"

#include <QDir>
#include <QFileInfo>

#include <algorithm>
#include <array>
#include <string>
#include <utility>

#include "miniaudio.h"

namespace {

// copies of each effect that can play at once; a fifth shot restarts the oldest
const int VOICES = 4;
const ma_uint32 MUSIC_FADE_MS = 600;

std::wstring widePath(const QString& path)
{
    return QDir::toNativeSeparators(path).toStdWString();
}

} // namespace

struct GameAudio::Engine
{
    ma_engine engine;
    ma_sound_group musicGroup;
    ma_sound_group effectsGroup;
    ma_sound music;
    bool hasMusic = false;
};

struct GameAudio::Effect
{
    std::array<ma_sound, VOICES> voices {};
    int count = 0;      // voices that loaded
    int next = 0;       // the voice to take when all are busy
    bool looping = false;
};

GameAudio& GameAudio::instance()
{
    static GameAudio audio;
    return audio;
}

GameAudio::GameAudio() :
    musicVolume_(0.6f),
    effectsVolume_(0.9f),
    muted_(false)
{
}

GameAudio::~GameAudio()
{
    shutdown();
}

bool GameAudio::init(const QString &assetsDir)
{
    if (engine_)
        return true;
    assetsDir_ = assetsDir;

    auto engine = std::make_unique<Engine>();
    if (ma_engine_init(nullptr, &engine->engine) != MA_SUCCESS)
        return false;
    ma_sound_group_init(&engine->engine, 0, nullptr, &engine->musicGroup);
    ma_sound_group_init(&engine->engine, 0, nullptr, &engine->effectsGroup);
    engine_ = std::move(engine);

    const QStringList tracks = QDir(assetsDir_).entryList({ QStringLiteral("*.mp3") }, QDir::Files,
                                                          QDir::Name);
    if (!tracks.isEmpty())
        musicFile_ = QDir(assetsDir_).filePath(tracks.first());

    setMusicVolume(musicVolume_);
    setEffectsVolume(effectsVolume_);
    setMuted(muted_);
    return true;
}

void GameAudio::shutdown()
{
    if (!engine_)
        return;
    for (Effect* effect : std::as_const(effects_))
    {
        if (!effect)
            continue;
        for (int i = 0; i < effect->count; ++i)
            ma_sound_uninit(&effect->voices[i]);
        delete effect;
    }
    effects_.clear();
    if (engine_->hasMusic)
        ma_sound_uninit(&engine_->music);
    ma_sound_group_uninit(&engine_->effectsGroup);
    ma_sound_group_uninit(&engine_->musicGroup);
    ma_engine_uninit(&engine_->engine);
    engine_.reset();
}

bool GameAudio::available() const
{
    return engine_ != nullptr;
}

void GameAudio::startMusic()
{
    if (!engine_ || musicFile_.isEmpty())
        return;
    if (!engine_->hasMusic)
    {
        // streamed: a few megabytes of mp3 are not decoded up front
        if (ma_sound_init_from_file_w(&engine_->engine, widePath(musicFile_).c_str(),
                                      MA_SOUND_FLAG_STREAM, &engine_->musicGroup, nullptr,
                                      &engine_->music) != MA_SUCCESS)
        {
            musicFile_.clear();
            return;
        }
        ma_sound_set_looping(&engine_->music, MA_TRUE);
        engine_->hasMusic = true;
    }
    ma_sound_seek_to_pcm_frame(&engine_->music, 0);
    ma_sound_set_fade_in_milliseconds(&engine_->music, 0.0f, 1.0f, MUSIC_FADE_MS);
    ma_sound_start(&engine_->music);
}

void GameAudio::pauseMusic()
{
    if (engine_ && engine_->hasMusic)
        ma_sound_stop(&engine_->music);
}

void GameAudio::resumeMusic()
{
    if (engine_ && engine_->hasMusic)
    {
        ma_sound_set_fade_in_milliseconds(&engine_->music, -1.0f, 1.0f, 0);
        ma_sound_start(&engine_->music);
    }
}

void GameAudio::stopMusic()
{
    if (engine_ && engine_->hasMusic)
        ma_sound_stop_with_fade_in_milliseconds(&engine_->music, MUSIC_FADE_MS);
}

GameAudio::Effect* GameAudio::effect(const QString &name)
{
    if (!engine_)
        return nullptr;
    auto found = effects_.constFind(name);
    if (found != effects_.cend())
        return found.value();

    // decoded on first use, then kept; a missing file is remembered as such
    Effect* effect = nullptr;
    const QString path = QDir(assetsDir_).filePath(QStringLiteral("sfx/%1.wav").arg(name));
    if (QFileInfo::exists(path))
    {
        effect = new Effect;
        const std::wstring file = widePath(path);
        for (int i = 0; i < VOICES; ++i)
        {
            if (ma_sound_init_from_file_w(&engine_->engine, file.c_str(), MA_SOUND_FLAG_DECODE,
                                          &engine_->effectsGroup, nullptr, &effect->voices[i])
                != MA_SUCCESS)
                break;
            ++effect->count;
        }
        if (effect->count == 0)
        {
            delete effect;
            effect = nullptr;
        }
    }
    effects_.insert(name, effect);
    return effect;
}

void GameAudio::play(const QString &name, float pitch)
{
    Effect* e = effect(name);
    if (!e)
        return;
    int voice = -1;
    for (int i = 0; i < e->count; ++i)
    {
        if (!ma_sound_is_playing(&e->voices[i]))
        {
            voice = i;
            break;
        }
    }
    if (voice < 0)
    {
        voice = e->next;
        e->next = (e->next + 1) % e->count;
    }
    ma_sound& sound = e->voices[voice];
    ma_sound_stop(&sound);
    ma_sound_seek_to_pcm_frame(&sound, 0);
    ma_sound_set_pitch(&sound, pitch);
    ma_sound_set_looping(&sound, MA_FALSE);
    ma_sound_start(&sound);
}

void GameAudio::setLoop(const QString &name, bool on)
{
    Effect* e = effect(name);
    if (!e || e->looping == on)
        return;
    e->looping = on;
    ma_sound& sound = e->voices[0];
    if (on)
    {
        ma_sound_set_looping(&sound, MA_TRUE);
        ma_sound_set_pitch(&sound, 1.0f);
        ma_sound_start(&sound);
    }
    else
    {
        ma_sound_stop(&sound);
        ma_sound_set_looping(&sound, MA_FALSE);
    }
}

void GameAudio::setMusicVolume(float volume)
{
    musicVolume_ = std::clamp(volume, 0.0f, 1.0f);
    if (engine_)
        ma_sound_group_set_volume(&engine_->musicGroup, musicVolume_);
}

void GameAudio::setEffectsVolume(float volume)
{
    effectsVolume_ = std::clamp(volume, 0.0f, 1.0f);
    if (engine_)
        ma_sound_group_set_volume(&engine_->effectsGroup, effectsVolume_);
}

void GameAudio::setMuted(bool muted)
{
    muted_ = muted;
    if (engine_)
        ma_engine_set_volume(&engine_->engine, muted ? 0.0f : 1.0f);
}

QStringList GameAudio::check()
{
    QStringList problems;
    if (!engine_)
        return { QStringLiteral("no audio device") };
    if (musicFile_.isEmpty())
        problems << QStringLiteral("no .mp3 in %1").arg(assetsDir_);
    else
    {
        ma_decoder decoder;
        if (ma_decoder_init_file_w(widePath(musicFile_).c_str(), nullptr, &decoder) != MA_SUCCESS)
            problems << QStringLiteral("cannot decode %1").arg(musicFile_);
        else
            ma_decoder_uninit(&decoder);
    }
    const QStringList files = QDir(QDir(assetsDir_).filePath(QStringLiteral("sfx")))
                                  .entryList({ QStringLiteral("*.wav") }, QDir::Files, QDir::Name);
    if (files.isEmpty())
        problems << QStringLiteral("no effects in %1/sfx").arg(assetsDir_);
    for (const QString& file : files)
    {
        if (!effect(QFileInfo(file).completeBaseName()))
            problems << QStringLiteral("cannot load %1").arg(file);
    }
    return problems;
}
