#!/usr/bin/env python3
"""Synthesises the games' sound effects: short 8-bit style WAVs (44.1 kHz,
16-bit mono) into "Flux Run/assets/sfx" and "Despiking Arena/assets/sfx".

Standard library only, and deterministic (a fixed seed), so running it again
gives the same files. To use your own sound instead, replace a WAV with
another of the same name; the games pick up whatever is there.

    python tools/make_sfx.py
"""

import math
import os
import random
import struct
import wave

RATE = 44100
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

random.seed(42)


# ---------------------------------------------------------------- building blocks

def silence(seconds):
    return [0.0] * int(RATE * seconds)


def envelope(n, attack=0.005, release=0.05, sustain=1.0):
    """Linear attack, flat sustain, linear release, in samples."""
    a = max(1, int(RATE * attack))
    r = max(1, int(RATE * release))
    out = []
    for i in range(n):
        if i < a:
            out.append(i / a)
        elif i > n - r:
            out.append(max(0.0, (n - i) / r) * sustain)
        else:
            out.append(sustain)
    return out


def tone(f0, f1, seconds, wave_kind="square", volume=0.5, attack=0.005, release=0.05,
         vibrato=0.0, vibrato_rate=6.0, duty=0.5):
    """A tone gliding from f0 to f1 Hz (exponentially), with an envelope."""
    n = int(RATE * seconds)
    env = envelope(n, attack, release)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / max(n - 1, 1)
        f = f0 * (f1 / f0) ** t if f0 > 0 and f1 > 0 else f0 + (f1 - f0) * t
        if vibrato:
            f *= 1.0 + vibrato * math.sin(2 * math.pi * vibrato_rate * i / RATE)
        phase = (phase + f / RATE) % 1.0
        if wave_kind == "square":
            v = 1.0 if phase < duty else -1.0
        elif wave_kind == "triangle":
            v = 4.0 * abs(phase - 0.5) - 1.0
        elif wave_kind == "saw":
            v = 2.0 * phase - 1.0
        else:
            v = math.sin(2 * math.pi * phase)
        out.append(v * env[i] * volume)
    return out


def noise(seconds, volume=0.5, attack=0.002, release=0.1, lowpass=0.0, f_from=None, f_to=None):
    """White noise, optionally smoothed (lowpass 0..1, more is duller); with
    f_from/f_to the smoothing sweeps, which sounds like a whoosh."""
    n = int(RATE * seconds)
    env = envelope(n, attack, release)
    out = []
    y = 0.0
    for i in range(n):
        k = lowpass
        if f_from is not None:
            t = i / max(n - 1, 1)
            k = f_from + (f_to - f_from) * t
        y = k * y + (1 - k) * random.uniform(-1, 1)
        out.append(y * env[i] * volume * (1 + 2 * k))
    return out


def notes(sequence, wave_kind="square", volume=0.45, gap=0.0, release=0.04):
    """A run of (frequency, seconds) notes."""
    out = []
    for f, d in sequence:
        out += tone(f, f, d, wave_kind, volume, release=release)
        out += silence(gap)
    return out


def mix(*parts):
    n = max(len(p) for p in parts)
    return [sum(p[i] for p in parts if i < len(p)) for i in range(n)]


def then(*parts):
    out = []
    for p in parts:
        out += p
    return out


def save(folder, name, samples):
    os.makedirs(folder, exist_ok=True)
    peak = max(1e-9, max(abs(s) for s in samples))
    gain = min(1.0, 0.9 / peak)
    frames = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s * gain)) * 32767))
                      for s in samples)
    with wave.open(os.path.join(folder, name + ".wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(frames)


# notes
C5, D5, E5, F5, G5, A5, B5 = 523.25, 587.33, 659.25, 698.46, 783.99, 880.0, 987.77
C6, E6, G6 = 1046.5, 1318.5, 1568.0
C4, E4, G4, A4, B4 = 261.63, 329.63, 392.0, 440.0, 493.88


# ---------------------------------------------------------------- Despiking Arena

def arena():
    return {
        "shot": mix(noise(0.16, 0.7, release=0.14, lowpass=0.2),
                    tone(190, 55, 0.16, "square", 0.5, release=0.12)),
        # a bright two-note chime; the game raises its pitch through a streak
        "kill": notes([(B5, 0.05), (E6, 0.12)], "square", 0.4),
        "crack": mix(noise(0.07, 0.6, release=0.06),
                     tone(2400, 1800, 0.09, "triangle", 0.4)),
        "empty": tone(130, 110, 0.05, "square", 0.35, release=0.03),
        "star_hit": tone(420, 140, 0.4, "saw", 0.4, vibrato=0.04, release=0.15),
        "reload": notes([(A5, 0.04), (C6, 0.04), (E6, 0.07)], "square", 0.35),
        "powerup": notes([(C5, 0.06), (E5, 0.06), (G5, 0.06), (C6, 0.14)], "square", 0.4),
        "seal_tick": tone(700, 760, 0.05, "triangle", 0.4, release=0.03),
        "seal_done": notes([(G5, 0.06), (B5, 0.06), (D5 * 2, 0.06), (G6, 0.18)], "triangle", 0.5),
        "escape": mix(tone(230, 100, 0.3, "square", 0.45, release=0.15),
                      noise(0.2, 0.25, release=0.15, lowpass=0.6)),
        "gap_lost": mix(tone(160, 55, 0.35, "triangle", 0.6, release=0.2),
                        noise(0.3, 0.3, release=0.2, lowpass=0.8)),
        "rocket": then(noise(0.25, 0.4, attack=0.1, release=0.02, f_from=0.95, f_to=0.3),
                       mix(noise(0.5, 0.9, release=0.45, lowpass=0.7),
                           tone(120, 35, 0.5, "square", 0.5, release=0.4))),
        "bfg": then(tone(180, 1400, 0.6, "saw", 0.35, attack=0.05, release=0.02, vibrato=0.02),
                    mix(noise(0.9, 1.0, release=0.85, lowpass=0.75),
                        tone(90, 30, 0.9, "square", 0.6, release=0.8))),
        "bfg_not_ready": notes([(220, 0.07), (165, 0.1)], "square", 0.3, gap=0.03),
        "countdown": tone(A5, A5, 0.12, "square", 0.35, release=0.05),
        "go": tone(A5 * 2, A5 * 2, 0.3, "square", 0.4, release=0.15),
        "round_won": notes([(C5, 0.12), (E5, 0.12), (G5, 0.12), (C6, 0.12), (G5, 0.1),
                            (C6, 0.45)], "square", 0.4),
        "round_died": notes([(G4, 0.25), (E4 * 1.06, 0.25), (D5 / 2 * 1.06, 0.25),
                             (C4 * 1.06, 0.7)], "saw", 0.35, release=0.2),
        # the sonic knocked out of level, and set right again
        "tilt": tone(300, 260, 0.45, "triangle", 0.5, vibrato=0.08, vibrato_rate=9),
        "rotate": mix(noise(0.6, 0.5, attack=0.05, release=0.2, f_from=0.9, f_to=0.2),
                      tone(300, 1200, 0.6, "sine", 0.4, attack=0.05, release=0.2)),
    }


# ---------------------------------------------------------------- Flux Run

def flux():
    return {
        "jump": tone(280, 720, 0.16, "square", 0.35, release=0.05, duty=0.25),
        "stomp": then(tone(160, 80, 0.06, "square", 0.5),
                      tone(900, 1300, 0.07, "square", 0.3, duty=0.25)),
        "coin": notes([(B5, 0.06), (E6, 0.22)], "square", 0.35, release=0.15),
        "bump": tone(140, 120, 0.08, "square", 0.45, release=0.05),
        "item_appears": tone(380, 860, 0.45, "square", 0.3, vibrato=0.05, vibrato_rate=14),
        "hat_on": notes([(G4, 0.05), (C5, 0.05), (E5, 0.05), (G5, 0.05), (C6, 0.16)],
                        "square", 0.35),
        "filter_on": mix(notes([(C5, 0.05), (G5, 0.05), (C6, 0.05), (G6, 0.2)], "square", 0.3),
                         tone(2000, 2400, 0.35, "triangle", 0.15, vibrato=0.1, vibrato_rate=20)),
        "throw": mix(tone(900, 500, 0.1, "square", 0.3, duty=0.25),
                     noise(0.08, 0.2, release=0.06, lowpass=0.3)),
        "hurt": tone(700, 180, 0.35, "square", 0.4, vibrato=0.1, vibrato_rate=25, release=0.1),
        "die": notes([(B4, 0.12), (F5, 0.12), (F5, 0.12), (F5, 0.1), (E5, 0.1), (D5, 0.1),
                      (C5, 0.35)], "square", 0.35, gap=0.02),
        "tube": then(*[tone(f, f, 0.07, "square", 0.35) for f in (600, 450, 340, 250, 180)]),
        "coffee": notes([(E5, 0.05), (G5, 0.05), (E6, 0.05), (G5, 0.05), (E6, 0.05),
                         (G6, 0.15)], "triangle", 0.45),
        "eddy": mix(noise(0.55, 0.7, attack=0.08, release=0.25, f_from=0.97, f_to=0.6),
                    tone(220, 520, 0.55, "sine", 0.25, attack=0.08, release=0.25,
                         vibrato=0.15, vibrato_rate=7)),
        "checkpoint": notes([(G5, 0.08), (D5 * 2, 0.2)], "square", 0.35),
        "level_clear": notes([(G4, 0.1), (C5, 0.1), (E5, 0.1), (G5, 0.1), (C6, 0.1),
                              (E6, 0.1), (G6, 0.35), (E6, 0.1), (G6, 0.5)], "square", 0.35),
        "deadline": then(*[notes([(A5, 0.12), (E5, 0.12)], "square", 0.35) for _ in range(3)]),
        "game_over": notes([(C5, 0.25), (G4, 0.25), (E4, 0.25), (A4, 0.18), (B4, 0.18),
                            (A4, 0.18), (G4 * 1.06, 0.2), (A4 * 1.06, 0.2), (G4 * 1.06, 0.2),
                            (E4, 0.15), (D5 / 2, 0.15), (E4, 0.5)], "triangle", 0.45),
        "pause": notes([(E6, 0.05), (C6, 0.05), (E6, 0.05), (C6, 0.08)], "square", 0.25),
        # the rover: a motor hum that loops seamlessly, and a beep
        "rover_hum": tone(70, 70, 1.0, "saw", 0.25, attack=0.0, release=0.0001,
                          vibrato=0.03, vibrato_rate=4),
        "rover_beep": notes([(1320, 0.06), (1760, 0.08)], "square", 0.25, gap=0.04),
    }


def main():
    for game, sounds in (("Despiking Arena", arena()), ("Flux Run", flux())):
        folder = os.path.join(ROOT, game, "assets", "sfx")
        for name, samples in sounds.items():
            save(folder, name, samples)
        print("%s: %d sounds in %s" % (game, len(sounds), folder))


if __name__ == "__main__":
    main()
