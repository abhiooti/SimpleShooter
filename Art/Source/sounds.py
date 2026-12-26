"""Makes every sound effect and the music from maths. Nothing is recorded or downloaded.

    pip install numpy
    python sounds.py

Writes .wav files to ../Export/Sounds.
"""

import wave
from pathlib import Path

import numpy as np

RATE = 44100
OUT = Path(__file__).resolve().parent.parent / "Export" / "Sounds"
rng = np.random.default_rng(8)


def times(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def noise(seconds, low, high):
    """Hiss between two frequencies."""
    count = int(seconds * RATE)
    spectrum = np.fft.rfft(rng.standard_normal(count))
    pitch = np.fft.rfftfreq(count, 1 / RATE)
    spectrum *= 1 / (1 + (low / np.maximum(pitch, 1)) ** 4) / (1 + (pitch / high) ** 4)
    sound = np.fft.irfft(spectrum, count)
    return sound / np.abs(sound).max()


def sweep(seconds, pitches):
    """A sine that slides through [(time, frequency), ...]."""
    t = times(seconds)
    return np.sin(2 * np.pi * np.cumsum(np.interp(t, *zip(*pitches))) / RATE)


def fade(seconds, decay, attack=0.002):
    t = times(seconds)
    return np.minimum(t / attack, 1) * np.exp(-t / decay)


def bell(seconds, base, partials, decay):
    """Struck metal: partials that do not line up, where the high ones die first."""
    t = times(seconds)
    sound = np.zeros_like(t)
    for ratio, loud in partials:
        for detune in (0.9985, 1.0015):  # two close tones beat against each other and shimmer
            sound += loud * np.sin(2 * np.pi * base * ratio * detune * t + rng.uniform(0, 6)) * np.exp(-t * ratio ** 0.7 / decay)
    return sound


def mix(seconds, *parts):
    """Adds (start, volume, sound) parts together."""
    sound = np.zeros(int(seconds * RATE))
    for start, volume, part in parts:
        at = int(start * RATE)
        part = part[:len(sound) - at]
        sound[at:at + len(part)] += volume * part
    return sound


def echo(sound, seconds=0.5, amount=0.25):
    """A walled yard."""
    t = times(seconds)
    tail = rng.standard_normal(len(t)) * np.exp(-t / (seconds / 5))
    size = len(sound) + len(tail)
    wet = np.fft.irfft(np.fft.rfft(sound, size) * np.fft.rfft(tail, size), size)
    dry = np.pad(sound, (0, len(tail)))
    return dry + amount * wet / np.abs(wet).max() * np.abs(sound).max()


def loop(sound, overlap):
    """Folds the end over the start so that it repeats without a gap."""
    count = int(overlap * RATE)
    rise = np.sqrt(np.linspace(0, 1, count))
    body = sound[:-count].copy()
    body[:count] = body[:count] * rise + sound[-count:] * rise[::-1]
    return body


def save(name, sound, level=0.85):
    OUT.mkdir(parents=True, exist_ok=True)
    sound = np.tanh(1.2 * sound / np.abs(sound).max()) / np.tanh(1.2) * level
    with wave.open(str(OUT / f"S_{name}.wav"), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes((sound * 32767).astype("<i2").tobytes())


def whoosh(seconds, peak, low, high):
    t = times(seconds)
    shape = np.exp(-((t - peak) / (seconds * 0.16)) ** 2)
    body = noise(seconds, low, high) * shape
    return body + 0.25 * noise(seconds, high, high * 2.5) * shape ** 3


def thump(seconds, start, end, decay):
    return sweep(seconds, [(0, start), (0.06, end), (seconds, end * 0.8)]) * fade(seconds, decay)


def saw(pitch, seconds, voices=5, spread=0.006):
    """Several slightly detuned saw waves, the basis of the music."""
    t = times(seconds)
    return sum(2 * ((pitch * (1 + spread * (voice - voices // 2)) * t + rng.uniform()) % 1) - 1 for voice in range(voices)) / voices


def dull(sound, top):
    """Takes the high notes away. `top` may change over the sound, given as two numbers."""
    low, high = top if isinstance(top, tuple) else (top, top)
    size = 4096
    padded = np.pad(sound, (size, size))
    window = np.hanning(size + 1)[:size]
    out = np.zeros_like(padded)
    pitch = np.fft.rfftfreq(size, 1 / RATE)
    for at in range(0, len(padded) - size, size // 2):
        cut = low + (high - low) * at / len(padded)
        out[at:at + size] += np.fft.irfft(np.fft.rfft(padded[at:at + size] * window) / (1 + (pitch / cut) ** 4), size)
    return out[size:size + len(sound)]


def make_effects():
    for index, pitch in enumerate((210, 235, 190), start=1):
        save(f"Shot_{index}", mix(0.4, (0, 1.2, noise(0.2, 700, 7000) * fade(0.2, 0.022)), (0, 1.3, thump(0.3, pitch, 60, 0.045)), (0.01, 0.4, sweep(0.12, [(0, 2400), (0.12, 500)]) * fade(0.12, 0.03)), (0.03, 0.3, noise(0.35, 300, 2500) * fade(0.35, 0.09))), 0.6)
    save("Impact", mix(0.3, (0, 1, noise(0.1, 1500, 9000) * fade(0.1, 0.015)), (0, 0.6, sweep(0.2, [(0, 1900), (0.2, 700)]) * fade(0.2, 0.04))), 0.4)
    save("Reload", mix(1.6, *((at, loud, noise(0.06, low, 7000) * fade(0.06, 0.01) + 0.6 * thump(0.06, 500, 220, 0.012)[:int(0.06 * RATE)]) for at, loud, low in ((0.3, 0.8, 1500), (0.38, 0.5, 2500), (1.12, 1, 900), (1.2, 0.6, 2000), (1.42, 0.9, 1800)))), 0.5)
    save("RobotDown", echo(mix(1.3, (0, 1, thump(0.8, 170, 40, 0.16)), (0, 0.9, noise(0.6, 300, 5000) * fade(0.6, 0.1)), (0.05, 0.4, sweep(0.9, [(0, 900), (0.3, 300), (0.9, 60)]) * fade(0.9, 0.3)), (0.8, 0.8, thump(0.4, 110, 45, 0.1))), 0.6), 0.8)
    save("Wave", echo(mix(1.6, *((at, 0.6, dull(saw(110, 0.5) + saw(116.5, 0.5), 1400) * np.minimum(times(0.5) / 0.02, 1) * np.minimum((0.5 - times(0.5)) / 0.1, 1)) for at in (0, 0.65))), 0.9), 0.45)
    save("Win", echo(mix(3.8, *((at, 0.35, dull(saw(pitch, length), 2600) * np.minimum(times(length) / 0.05, 1) * np.minimum((length - times(length)) / 0.6, 1)) for at, length, pitch in ((0, 3.6, 146.8), (0.3, 3.3, 220), (0.6, 3.0, 293.7), (0.9, 2.7, 370))), (0, 1, thump(1.2, 90, 36, 0.3)), (0.9, 1, thump(1.2, 90, 36, 0.3))), 1.2), 0.8)
    save("Lose", echo(mix(3.8, (0, 1.4, thump(1.6, 80, 28, 0.5)), (0.2, 0.5, dull(saw(73.4, 3.4) + saw(77.8, 3.4), (900, 150)) * np.minimum((3.4 - times(3.4)) / 1.5, 1))), 1.2), 0.85)


def make_scene_sounds():
    """For the films: the dropship, the landing and the robots waking up."""
    seconds = 7.0
    t = times(seconds)
    near = np.interp(t, [0, 2.2, 4.6, 7], [0.05, 1, 0.8, 0])
    turbine = dull(noise(seconds, 60, 1200), 900) * (0.75 + 0.25 * np.sin(2 * np.pi * 11 * t))
    whine = sweep(seconds, [(0, 560), (2.2, 640), (4.6, 600), (7, 900)]) + 0.6 * sweep(seconds, [(0, 843), (2.2, 963), (4.6, 903), (7, 1350)])
    save("Dropship", (turbine + 0.07 * whine + 0.7 * dull(saw(48, seconds), 220)) * near, 0.75)
    save("Land", echo(mix(1.5, (0, 1.6, thump(1.3, 130, 32, 0.3)), (0, 0.8, noise(0.4, 300, 6000) * fade(0.4, 0.06)), (0.02, 0.4, sum(np.sin(2 * np.pi * pitch * times(1.2)) * np.exp(-times(1.2) / 0.2) for pitch in (310, 523, 811)))), 0.8), 0.95)
    t = times(1.6)
    save("PowerUp", echo(mix(2.0, (0, 0.5, sweep(1.6, [(0, 45), (0.9, 210), (1.6, 240)]) * np.minimum(t / 0.5, 1) * np.minimum((1.6 - t) / 0.3, 1)), (0, 0.3, dull(saw(55, 1.6), (150, 2500)) * np.minimum((1.6 - t) / 0.3, 1)),
                              *((at, 0.6, noise(0.05, 1500, 8000) * fade(0.05, 0.008)) for at in (0.05, 0.12, 0.42, 0.5)), (1.0, 0.45, sweep(0.12, [(0, 1250), (0.12, 1250)]) * fade(0.12, 0.05)), (1.13, 0.45, sweep(0.2, [(0, 1680), (0.2, 1680)]) * fade(0.2, 0.07))), 0.5), 0.75)


def make_music():
    """16 bars at 120 a minute: a pulsing bass, kick and hats under slow minor chords."""
    beat = 0.5
    seconds = 64 * beat + 2.0
    parts = []
    roots = (73.4, 73.4, 58.3, 65.4)  # D, D, B flat, C
    kick = thump(0.5, 150, 42, 0.12)
    hat = noise(0.08, 6000, 14000) * fade(0.08, 0.018)
    snare = mix(0.3, (0, 1, noise(0.25, 900, 7000) * fade(0.25, 0.05)), (0, 0.6, thump(0.2, 230, 150, 0.05)))
    for bar in range(16):
        start, root = bar * 4 * beat, roots[bar // 2 % 4]
        for step in range(16):
            note = saw(root * (2 if step % 8 == 6 else 1), 0.12, 3) * fade(0.12, 0.07)
            parts.append((start + step * beat / 4, 0.34 if step % 4 else 0.5, dull(note, 500 + 45 * bar)))
        if bar >= 2:
            parts += [(start + at * beat, 0.9, kick) for at in range(4)]
        if bar >= 4:
            parts += [(start + (at + 0.5) * beat, 0.16, hat) for at in range(4)] + [(start + at * beat, 0.4, snare) for at in (1, 3)]
        if bar % 2 == 0:
            length = 8 * beat
            swell = np.minimum(times(length) / 1.0, 1) * np.minimum((length - times(length)) / 0.8, 1)
            for ratio in (2, 2.4 if root == 73.4 else 2.52, 3):
                parts.append((start, 0.13, dull(saw(root * ratio, length), 700 + 60 * bar) * swell))
    sound = mix(seconds, *parts)
    body = sound[:int(64 * beat * RATE)].copy()
    tail = sound[len(body):]
    body[:len(tail)] += tail  # so the loop is exactly 16 bars long
    save("Music", body, 0.55)


if __name__ == "__main__":
    make_effects()
    make_scene_sounds()
    make_music()
    print("Done:", OUT)
