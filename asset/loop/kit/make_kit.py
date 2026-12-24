#!/usr/bin/env python3
"""Rechnet das mitgelieferte Drum-Kit des Loops (docs/audio/Loop_Konzept.md, L5 a).

Aufruf:  python make_kit.py [zielordner]      (Vorgabe: der Ordner dieses Skripts)

Schreibt je Klang eine WAV-Datei (44100 Hz, 16 Bit, Mono) und gibt Laenge und
SHA-256 aus. Kein Zufall von aussen: das Rauschen kommt aus einem eigenen
Zaehlwerk mit fester Saat, jeder Lauf ergibt dieselben Dateien. Die Klaenge
sind gerechnet, nicht aufgenommen — es gibt keine fremden Rechte daran.

Der Name der Datei ist der Name im Loop: `kick.wav` ist `kit:kick`.
"""

import hashlib
import math
import sys
import wave
from pathlib import Path

import numpy as np

RATE = 44100
PEAK = 0.9          # groesster Betrag nach dem Angleichen
FADE_OUT_S = 0.003   # die letzten Millisekunden laufen auf null


def time(seconds):
    return np.arange(int(round(seconds * RATE))) / RATE


def white_noise(count, seed):
    """Gleichverteiltes Rauschen in [-1, 1) aus einem festen Zaehlwerk (LCG)."""
    value_list = np.empty(count)
    x = seed & 0xFFFFFFFF
    for i in range(count):
        x = (x * 1664525 + 1013904223) & 0xFFFFFFFF
        value_list[i] = (x >> 8) / 8388608.0 - 1.0
    return value_list


def biquad(x, b0, b1, b2, a1, a2):
    y = np.empty_like(x)
    x1 = x2 = y1 = y2 = 0.0
    for i, number_value in enumerate(x):
        result = b0 * number_value + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1 = x1, number_value
        y2, y1 = y1, result
        y[i] = result
    return y


def high_pass(x, frequency, q_factor=0.7071):
    w = 2.0 * math.pi * frequency / RATE
    alpha = math.sin(w) / (2.0 * q_factor)
    c = math.cos(w)
    a0 = 1.0 + alpha
    return biquad(x, (1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - alpha) / a0)


def bandpass(x, frequency, q_factor):
    w = 2.0 * math.pi * frequency / RATE
    alpha = math.sin(w) / (2.0 * q_factor)
    c = math.cos(w)
    a0 = 1.0 + alpha
    return biquad(x, alpha / a0, 0.0, -alpha / a0, -2 * c / a0, (1 - alpha) / a0)


def gliding_tone(t, from_hz, to_hz, tau):
    """Sinus, dessen Frequenz von `von_hz` auf `bis_hz` faellt."""
    frequency = to_hz + (from_hz - to_hz) * np.exp(-t / tau)
    phase = 2.0 * math.pi * np.cumsum(frequency) / RATE
    return np.sin(phase)


def kick():
    t = time(0.50)
    tone = gliding_tone(t, 160.0, 45.0, 0.035) * np.exp(-t / 0.16)
    click = white_noise(len(t), 11) * np.exp(-t / 0.0012) * 0.25
    return np.tanh(1.5 * (tone + click))


def snare():
    t = time(0.30)
    body = 0.60 * np.sin(2 * math.pi * 185.0 * t) * np.exp(-t / 0.060)
    body += 0.35 * np.sin(2 * math.pi * 330.0 * t) * np.exp(-t / 0.035)
    snares = high_pass(white_noise(len(t), 22), 1800.0) * np.exp(-t / 0.085) * 0.9
    return body + snares


def cymbal(seconds, tau, seed):
    """Hi-Hat: sechs Rechteck-Toene in unharmonischem Abstand und Rauschen, nur die Hoehen."""
    t = time(seconds)
    metal = np.zeros(len(t))
    for frequency in (205.3, 304.4, 369.6, 522.7, 540.0, 800.0):
        metal += np.sign(np.sin(2 * math.pi * frequency * 8.0 * t))
    sound = high_pass(metal / 6.0 + 0.6 * white_noise(len(t), seed), 7000.0)
    return sound * np.exp(-t / tau)


def hat_closed():
    return cymbal(0.09, 0.022, 33)


def hat_open():
    return cymbal(0.50, 0.150, 34)


def clap():
    t = time(0.35)
    sound = bandpass(high_pass(white_noise(len(t), 44), 600.0), 1200.0, 1.2)
    envelope_curve = np.zeros(len(t))
    for start in (0.0, 0.010, 0.020):  # drei kurze Schlaege, dann der Ausklang
        to_value = t - start
        envelope_curve = np.maximum(envelope_curve, np.where(to_value >= 0, np.exp(-np.maximum(to_value, 0) / 0.004), 0.0))
    to_value = t - 0.030
    envelope_curve = np.maximum(envelope_curve, np.where(to_value >= 0, np.exp(-np.maximum(to_value, 0) / 0.070), 0.0))
    return sound * envelope_curve


def tom():
    t = time(0.45)
    tone = gliding_tone(t, 200.0, 110.0, 0.040) * np.exp(-t / 0.14)
    click = white_noise(len(t), 55) * np.exp(-t / 0.0015) * 0.15
    return tone + click


SOUNDS = {
    "kick": kick,
    "snare": snare,
    "hat_closed": hat_closed,
    "hat_open": hat_open,
    "clap": clap,
    "tom": tom,
}


def done(sound):
    """Auf die Spitze angleichen, das Ende ausblenden, auf 16 Bit runden."""
    sound = sound * (PEAK / np.max(np.abs(sound)))
    n = int(FADE_OUT_S * RATE)
    sound[-n:] *= np.linspace(1.0, 0.0, n)
    return np.round(sound * 32767.0).astype("<i2")


def main():
    target_path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent
    target_path.mkdir(parents=True, exist_ok=True)
    for name, compute in SOUNDS.items():
        data = done(compute()).tobytes()
        with wave.open(str(target_path / f"{name}.wav"), "wb") as file:
            file.setnchannels(1)
            file.setsampwidth(2)
            file.setframerate(RATE)
            file.writeframes(data)
        frames = len(data) // 2
        sum_ = hashlib.sha256((target_path / f"{name}.wav").read_bytes()).hexdigest()
        print(f"{name:11s} {frames:6d} samples  {1000.0 * frames / RATE:6.1f} ms  sha256 {sum_}")


if __name__ == "__main__":
    main()
