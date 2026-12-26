"""Cuts, filters and mixes recordings. Sounds are numpy arrays of (samples, 2) at 48 kHz."""

import subprocess
import wave
from functools import lru_cache
from pathlib import Path

import numpy as np

RATE = 48000
HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "Export" / "Sounds"
random = np.random.default_rng(5)


@lru_cache(maxsize=None)
def read(name):
    """A recording from the Recordings folder. Needs ffmpeg."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(HERE / "Recordings" / f"{name}.flac"), "-ac", "2", "-ar", str(RATE), "-f", "f32le", "-"], check=True, capture_output=True).stdout
    return np.frombuffer(raw, "<f4").reshape(-1, 2).astype(float)


def take(name, start=0.0, seconds=None, volume=1.0, fade_in=0.002, fade_out=0.03, pitch=1.0):
    """Part of a recording at full level. A pitch under 1 makes it lower and slower."""
    sound = read(name)[int(start * RATE):]
    if seconds:
        sound = sound[:int(seconds * RATE * pitch)]
    if pitch != 1.0:
        at = np.arange(0, len(sound) - 1, pitch)
        sound = np.stack([np.interp(at, np.arange(len(sound)), sound[:, side]) for side in (0, 1)], axis=1)
    sound = fade(sound / max(np.abs(sound).max(), 1e-6), fade_in, fade_out)
    return sound * volume


def snap(sound, before=0.004, floor=0.2):
    """Cuts the wait before the sound, so that it is heard the moment it is played."""
    first = np.flatnonzero(np.abs(sound).max(axis=1) > floor * np.abs(sound).max())[0]
    return fade(sound[max(first - int(before * RATE), 0):], before, 0)


def fade(sound, fade_in=0.002, fade_out=0.03):
    sound = sound.copy()
    for count, back in ((int(fade_in * RATE), False), (int(fade_out * RATE), True)):
        count = min(count, len(sound))
        if count > 1:
            ramp = np.sin(np.linspace(0, np.pi / 2, count))[:, None] ** 2
            if back:
                sound[-count:] *= ramp[::-1]
            else:
                sound[:count] *= ramp
    return sound


def curve(sound, points):
    """Volume over time as [(seconds, volume), ...]."""
    return sound * np.interp(np.arange(len(sound)) / RATE, *zip(*points))[:, None]


def band(sound, low=None, high=None, slope=4):
    """Keeps what lies between two frequencies."""
    size = len(sound) + RATE // 4
    spectrum = np.fft.rfft(sound, size, axis=0)
    pitch = np.maximum(np.fft.rfftfreq(size, 1 / RATE), 1)[:, None]
    if low:
        spectrum /= np.sqrt(1 + (low / pitch) ** (2 * slope))
    if high:
        spectrum /= np.sqrt(1 + (pitch / high) ** (2 * slope))
    return np.fft.irfft(spectrum, size, axis=0)[:len(sound)]


def boost(sound, centre, amount, octaves=1.0):
    """Turns the pitches around one frequency up (or down, under 1)."""
    size = len(sound) + RATE // 4
    pitch = np.maximum(np.fft.rfftfreq(size, 1 / RATE), 1)
    gain = 1 + (amount - 1) * np.exp(-(np.log2(pitch / centre) / octaves) ** 2)
    return np.fft.irfft(np.fft.rfft(sound, size, axis=0) * gain[:, None], size, axis=0)[:len(sound)]


def mix(seconds, *layers):
    """Adds (start, volume, sound) layers together."""
    out = np.zeros((int(seconds * RATE), 2))
    for start, volume, sound in layers:
        at = int(start * RATE)
        part = sound[:max(len(out) - at, 0)]
        out[at:at + len(part)] += volume * part
    return fade(out, 0, 0.05)


def space(sound, seconds=0.8, amount=0.2, dark=3500, early=0.012):
    """The place around it: a few clear reflections, then a tail that loses its high pitches first."""
    count = int(seconds * RATE)
    t = np.arange(count) / RATE
    tail = random.standard_normal((count, 2)) * np.exp(-t / (seconds / 6))[:, None]
    tail = 0.5 * band(tail, 120, dark, 2) + 0.5 * band(tail * np.exp(-t / (seconds / 14))[:, None], 200, dark * 2.5, 2)
    tail[:int(early * RATE)] = 0
    for _ in range(6):
        at = int(random.uniform(early, early + 0.07) * RATE)
        tail[at, random.integers(2)] += random.uniform(4, 9) * (1 if random.random() < 0.5 else -1)
    size = len(sound) + count
    wet = np.fft.irfft(np.fft.rfft(sound, size, axis=0) * np.fft.rfft(tail, size, axis=0), size, axis=0)
    wet *= np.sqrt((sound ** 2).sum() / max((wet ** 2).sum(), 1e-9)) * amount * 2.5
    return np.pad(sound, ((0, count), (0, 0))) + wet


def drive(sound, amount):
    """Squeezes the loudest parts, like tape: more body without more peak."""
    return np.tanh(sound * amount) / np.tanh(amount)


def onsets(name, gap=0.12, floor=0.12):
    """When each separate hit in a recording starts, in seconds."""
    sound = read(name).mean(axis=1)
    step = RATE // 200
    level = np.sqrt((sound[:len(sound) // step * step].reshape(-1, step) ** 2).mean(axis=1))
    found = []
    for index in range(4, len(level)):
        if level[index] > floor * level.max() and level[index] > 2.5 * level[max(index - 6, 0):index].mean() and (not found or index - found[-1] > gap * 200):
            found.append(index)
    return [index / 200 for index in found]


def loop(sound, overlap):
    """Folds the end over the start, so that it repeats without a gap."""
    count = int(overlap * RATE)
    rise = np.sqrt(np.linspace(0, 1, count))[:, None]
    body = sound[:-count].copy()
    body[:count] = body[:count] * rise + sound[-count:] * rise[::-1]
    return body


def loudness(sound):
    """How loud the loudest 0.1 seconds sound. Ears are less sensitive to very low pitches."""
    heard = band(sound, 90, None, 1).mean(axis=1)
    step = RATE // 40
    power = (np.pad(heard, (0, step * 4))[:(len(heard) // step + 4) * step].reshape(-1, step) ** 2).mean(axis=1)
    return np.sqrt(np.convolve(power, np.ones(4) / 4, "valid").max())


def save(name, sound, level=0.2, mono=True):
    """Sets the loudness, keeps the peaks under the limit and cuts silence off the end."""
    sound = sound * (level / max(loudness(sound), 1e-6))
    peak = np.abs(sound).max()
    if peak > 0.9:
        sound = 0.9 * drive(sound / peak, min(peak / 0.9, 4.0))
    loud = np.flatnonzero(np.abs(sound).max(axis=1) > 0.0008)
    sound = fade(sound[:loud[-1] + 1], 0, 0.02) if name not in ("Music", "Ambience") else sound
    channels = sound.mean(axis=1, keepdims=True) if mono else sound
    OUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUT / f"S_{name}.wav"), "wb") as file:
        file.setnchannels(channels.shape[1])
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((np.clip(channels, -1, 1) * 32767).astype("<i2").tobytes())
