"""Simulates smoke, dust, fire and blood, and saves them as flipbook textures for the effects in the game.

    pip install numpy scipy numba pillow
    python flipbooks.py [names]

Writes 8 x 8 sheets to ../Export/Textures. In the smoke sheets, red, green and blue are the light that arrives
from above, from the right and from the left, so the material can light them like the level around them.
In the fire sheets, red is the light from above, green is the heat and blue is the light from the right.
"""

import sys
from pathlib import Path

import numpy as np
from PIL import Image

from smoke import Gas, look

OUT = Path(__file__).resolve().parent.parent / "Export" / "Textures"
CELLS = 160
TILE = 256
FRAMES = 64


def save(name, frames, across=8):
    """Lays frames of (x, z, 4) values from 0 to 1 out as one picture."""
    rows = []
    for start in range(0, len(frames), across):
        rows.append(np.hstack([tile(frame) for frame in frames[start:start + across]]))
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray(np.vstack(rows)).save(OUT / f"T_{name}.png")
    print(name, "saved", flush=True)


def tile(frame):
    picture = np.rot90(frame).copy()
    edge = np.minimum(np.linspace(0, 1, len(picture)), np.linspace(1, 0, len(picture)))
    fade = np.clip(edge / 0.04, 0, 1)
    picture[..., 3] *= fade[:, None] * fade[None, :]  # nothing may touch the edge of its tile
    channels = [Image.fromarray(np.clip(picture[..., index], 0, 1).astype(np.float32)).resize((TILE, TILE), Image.BICUBIC) for index in range(4)]
    return (np.clip(np.dstack(channels), 0, 1) * 255 + 0.5).astype(np.uint8)


def lit(gas, thick):
    alpha, (right, left, top, *_) = look(gas.smoke, thick)
    return np.dstack([top, right, left, alpha])


def burning(gas, thick, glow):
    """The heat that can be seen through the smoke in front of it."""
    alpha, (right, _, top, *_) = look(gas.smoke, thick)
    cell = thick / gas.size
    seen = np.exp(-cell * (np.cumsum(gas.smoke, axis=1) - gas.smoke))
    heat = np.clip(gas.heat, 0, 1)
    near = (seen * heat * heat).sum(axis=1) * glow * cell
    hottest = (np.minimum(seen * 1.6, 1) * heat).max(axis=1)
    return np.dstack([top, hottest * np.clip(near * 3, 0, 1) ** 0.5, right, np.maximum(alpha, np.clip(near * 1.5, 0, 1))])


def glowing(gas, bright):
    """Fire without smoke is clear: thin sheets are faint, and it is only bright where a lot of it lines up."""
    heat = np.clip(gas.heat, 0, 1)
    value = (1 - np.exp(-heat.sum(axis=1) / gas.size * bright)) ** 0.75 * np.clip(0.25 + heat.max(axis=1), 0, 1)
    return np.dstack([value * 0, value, value * 0, np.clip(value * 1.3, 0, 1)])


def grid(gas, x0, z0):
    axis = (np.arange(gas.size, dtype=np.float32) + 0.5) / gas.size
    return np.meshgrid(axis - x0, axis - 0.5, axis - z0, indexing="ij", sparse=True)


def smoke():
    """What hangs in the air after a shot: curls outwards, rises a little and tears apart."""
    gas = Gas(CELLS, 11)
    unit = CELLS / 64
    ball = gas.ball((0.5, 0.5, 0.44), 0.11, 0.35)
    frames = []
    for frame in range(FRAMES):
        if frame < 3:
            gas.smoke, gas.heat = np.maximum(gas.smoke, ball), np.maximum(gas.heat, ball)
        if frame == 0:
            gas.stir(2.4 * unit, 5, ball)
        if frame in (3, 9, 16):
            gas.stir(0.5 * unit, 7, np.clip(gas.smoke * 4, 0, 1))
        gas.step(lift=0.045 * unit, curl=0.12, cool=0.012, thin=0.02 + 0.0009 * frame, drag=0.012, swell=ball * (0.62 if frame < 6 else 0))
        frames.append(lit(gas, 62))
    save("Smoke", frames)


def dust():
    """Dry dirt that a bullet or a boot throws up. It spreads, slows down and sinks."""
    gas = Gas(CELLS, 5)
    unit = CELLS / 64
    ball = gas.ball((0.5, 0.5, 0.13), 0.08, 0.45)
    x, y, _ = grid(gas, 0.5, 0.0)
    lumps = np.clip(1 + 0.8 * gas.noise(10), 0, 3)
    frames = []
    for frame in range(FRAMES):
        if frame < 4:
            gas.smoke = np.maximum(gas.smoke, ball * np.clip(lumps, 0, 1.6))
            fast = unit * (1 - frame / 5)
            gas.flow[2] += ball * lumps * 1.5 * fast
            gas.flow[0] += ball * lumps * x / 0.08 * 1.5 * fast
            gas.flow[1] += ball * lumps * y / 0.08 * 1.5 * fast
        if frame in (2, 7, 14):
            gas.stir(0.7 * unit, 6, np.clip(gas.smoke * 3, 0, 1))
        gas.step(fall=0.03 * unit * min(frame / 14, 1), curl=0.1, thin=0.012 + 0.0009 * frame, drag=0.035, swell=ball * (0.45 if frame < 5 else 0))
        gas.flow[2][:, :, :int(CELLS * 0.05)] *= 0.2
        frames.append(lit(gas, 55))
    save("Dust", frames)


def blast():
    """Burning fuel that swells, rolls up and turns into black smoke."""
    gas = Gas(CELLS, 3)
    unit = CELLS / 64
    ball = gas.ball((0.5, 0.5, 0.27), 0.095, 0.4)
    frames = []
    for frame in range(FRAMES):
        if frame < 4:
            gas.heat, gas.smoke = np.maximum(gas.heat, ball), np.maximum(gas.smoke, ball * 0.35)
        if frame == 0:
            gas.stir(2.4 * unit, 6, ball)
        if frame in (3, 8):
            gas.stir(1.1 * unit, 9, np.clip(gas.heat, 0, 1))
        gas.step(lift=0.085 * unit, curl=0.2, cool=0.017, thin=0.008 + 0.0008 * frame, drag=0.02, swell=ball * (0.85 if frame < 7 else 0))
        gas.smoke += np.clip(0.45 - gas.heat, 0, 1) * (gas.heat > 0.02) * 0.05
        frames.append(burning(gas, 80, 0.16))
    save("Blast", frames)


def flame():
    """A fire that keeps burning. The last frames melt into the first, so it can repeat for ever."""
    gas = Gas(CELLS, 21)
    unit = CELLS / 64
    warm, overlap = 40, 16
    frames = []
    for frame in range(warm + FRAMES + overlap):
        bed = gas.ball((0.5, 0.5, 0.1), 0.15, 0.0) * np.clip(0.55 + 0.75 * gas.noise(9), 0, 1.3)
        gas.heat = np.maximum(gas.heat, bed)
        gas.stir(0.5 * unit, 7, bed)
        gas.step(lift=0.12 * unit, curl=0.2, cool=0.045, drag=0.02)
        if frame >= warm:
            frames.append(glowing(gas, 5))
    for index in range(overlap):
        mix = (index + 1) / (overlap + 1)
        frames[index] = frames[index] * mix + frames[FRAMES + index] * (1 - mix)
    save("Flame", frames[:FRAMES])


def flash():
    """Sixteen different muzzle flashes: burning gas that shoots out of the barrel in uneven jets."""
    frames = []
    for seed in range(16):
        gas = Gas(96, 100 + seed)
        x, y, z = grid(gas, 0.5, 0.5)
        away = np.sqrt(x * x + y * y + z * z) + 1e-4
        hot = np.exp(-(away / 0.075) ** 2)
        for jet in range(9):
            aim = gas.random.normal(size=3)
            aim /= np.linalg.norm(aim)
            along = (x * aim[0] + y * aim[1] + z * aim[2]) / away
            reach, width = gas.random.uniform(0.16, 0.42), gas.random.uniform(0.10, 0.3)
            hot = np.maximum(hot, np.clip(1 - away / reach, 0, 1) ** 0.8 * np.exp(-np.clip(1 - along, 0, 2) / width ** 2 * 1.6))
        gas.heat = (hot * np.clip(0.8 + 0.35 * gas.noise(12), 0.1, 1.2)).astype(np.float32)
        gas.stir(2.6, 7, np.clip(gas.heat * 3, 0, 1))
        gas.stir(2.2, 16, np.clip(gas.heat * 3, 0, 1))
        for _ in range(4):
            gas.step(curl=0.15, cool=0.02)
        frames.append(glowing(gas, 9))
    save("Flash", frames, 4)


if __name__ == "__main__":
    makers = {"smoke": smoke, "dust": dust, "blast": blast, "flame": flame, "flash": flash}
    for name in sys.argv[1:] or makers:
        makers[name]()
