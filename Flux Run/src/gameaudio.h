/***************************************************************************
  gameaudio.h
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

#ifndef GAMEAUDIO_H
#define GAMEAUDIO_H

#include <QHash>
#include <QString>
#include <QStringList>

#include <memory>

/// The game's sound, through miniaudio: one music track from assets/, and
/// short effects from assets/sfx/<name>.wav that may overlap. Without an
/// audio device, or before init(), every call quietly does nothing.
class GameAudio
{
public:
    static GameAudio& instance();

    /// opens the audio device and finds the files under assetsDir
    bool init(const QString& assetsDir);
    void shutdown();
    bool available() const;

    /// the first .mp3 in the assets folder, looped
    void startMusic();
    void pauseMusic();
    void resumeMusic();
    /// fades out, and starts from the beginning next time
    void stopMusic();

    /// an effect; pitch 1 is as recorded
    void play(const QString& name, float pitch = 1.0f);
    /// an effect looped until switched off, such as a motor hum
    void setLoop(const QString& name, bool on);

    void setMusicVolume(float volume);
    void setEffectsVolume(float volume);
    float musicVolume() const { return musicVolume_; }
    float effectsVolume() const { return effectsVolume_; }
    void setMuted(bool muted);
    bool muted() const { return muted_; }

    /// loads the music and every effect, for --audio-check; the problems found
    QStringList check();

private:
    GameAudio();
    ~GameAudio();
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;

    struct Engine;
    struct Effect;
    Effect* effect(const QString& name);

    std::unique_ptr<Engine> engine_;
    QString assetsDir_;
    QString musicFile_;
    QHash<QString, Effect*> effects_;
    float musicVolume_;
    float effectsVolume_;
    bool muted_;
};

#endif // GAMEAUDIO_H
