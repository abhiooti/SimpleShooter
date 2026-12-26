"""Draws blood and marks: a spray that tears into threads and drops, splats on the ground, and bullet holes.

    python blood.py

Writes flipbooks and decals to ../Export/Textures. In the blood sheets, red is the light on the surface,
green is the shine and blue is how thick it is.
"""

import numpy as np
from numba import njit
from PIL import Image

from flipbooks import FRAMES, OUT, TILE, save


@njit(cache=True, fastmath=True)
def stamp(height, x0, y0, r0, x1, y1, r1):
    """Adds a rounded thread between two points to a height map."""
    size = height.shape[0]
    reach = max(r0, r1) * 2.2 + 1
    for x in range(max(int(min(x0, x1) - reach), 0), min(int(max(x0, x1) + reach) + 1, size)):
        for y in range(max(int(min(y0, y1) - reach), 0), min(int(max(y0, y1) + reach) + 1, size)):
            dx, dy = x1 - x0, y1 - y0
            t = min(max(((x - x0) * dx + (y - y0) * dy) / (dx * dx + dy * dy + 1e-6), 0.0), 1.0)
            radius = r0 + (r1 - r0) * t
            far = ((x - x0 - dx * t) ** 2 + (y - y0 - dy * t) ** 2) / (radius * radius + 1e-6)
            if far < 4.8:
                height[x, y] += radius * np.exp(-1.6 * far)


def shaded(height, edge=0.45):
    """Light from above and the wet shine, from the slope of the surface."""
    slope_x, slope_z = np.gradient(height)
    length = np.sqrt(slope_x ** 2 + slope_z ** 2 + 0.35)
    nx, nz, ny = -slope_x / length, -slope_z / length, np.sqrt(0.35) / length
    light = np.clip(0.35 + 0.65 * nz + 0.25 * ny, 0, 1)
    half = np.array([0.25, 0.75, 0.62]) / np.linalg.norm([0.25, 0.75, 0.62])
    shine = np.clip(nx * half[0] + nz * half[1] + ny * half[2], 0, 1) ** 40
    alpha = np.clip((height - edge * 0.5) / edge, 0, 1)
    return np.dstack([light, shine, np.clip(height / 9, 0, 1), alpha])


def shrink(frame):
    size = frame.shape[0] // 2
    return frame.reshape(size, 2, size, 2, 4).mean(axis=(1, 3))


def spray(name, seed, strands, drops):
    """Threads of liquid fly out together and thin out until they snap into drops. Fine drops fly ahead of them."""
    random = np.random.default_rng(seed)
    size, nodes = TILE * 2, 18
    along = np.linspace(0, 1, nodes)[None, :]
    aim = random.uniform(-1.35, 1.35, (strands, 1)) * random.uniform(0.3, 1, (strands, 1))
    bend = random.normal(0, 0.22, (strands, 1)) * along ** 2 + 0.05 * np.sin(along * random.uniform(4, 9, (strands, 1)) + random.uniform(0, 6, (strands, 1)))
    speed = random.uniform(4, 17, (strands, 1)) * (0.2 + 0.8 * along) * random.uniform(0.9, 1.1, (strands, nodes))
    radius = random.uniform(1.8, 5.2, (strands, 1)) * (1.1 - 0.75 * along) * random.uniform(0.6, 1.15, (strands, nodes))
    snap = random.uniform(5, 13, (strands, nodes))
    joined = np.ones((strands, nodes - 1), bool)
    # Loose drops are threads of one node.
    loose_aim = random.normal(0, 0.75, (drops, 1))
    loose_speed = random.gamma(3.0, 2.6, (drops, 1))
    loose_radius = 0.75 + random.pareto(2.6, (drops, 1)) * 0.75
    parts = []
    for turn, fast, thick in ((aim + bend, speed, radius), (loose_aim, loose_speed, np.minimum(loose_radius, 3.6))):
        x, z = size * 0.5 + random.normal(0, 6, (len(turn), 1)) + np.sin(turn) * fast, size * 0.34 + random.normal(0, 6, (len(turn), 1)) + np.cos(turn) * fast
        parts.append([x, z, np.sin(turn) * fast, np.cos(turn) * fast, thick])
    frames = []
    for frame in range(FRAMES):
        height = np.zeros((size, size))
        fade = max(1 - frame / FRAMES, 0) ** 0.8
        for kind, (x, z, vx, vz, thick) in enumerate(parts):
            if kind == 0:
                gap = np.hypot(np.diff(x, axis=1), np.diff(z, axis=1))
                joined &= gap < snap[:, 1:]
            for s in range(x.shape[0]):
                for n in range(x.shape[1]):
                    r = thick[s, n] * fade * min(0.55 + 0.09 * frame, 1)
                    if r < 0.55:
                        continue
                    if kind == 0 and n < nodes - 1 and joined[s, n]:
                        neck = np.clip(1.15 - gap[s, n] / snap[s, n + 1], 0.22, 1)
                        stamp(height, x[s, n], z[s, n], r * neck, x[s, n + 1], z[s, n + 1], thick[s, n + 1] * fade * neck)
                    stamp(height, x[s, n], z[s, n], r, x[s, n] + vx[s, n] * 0.7, z[s, n] + vz[s, n] * 0.7, r * 0.7)
            slow = 0.955 if kind == 0 else 0.93
            parts[kind] = [x + vx, z + vz, vx * slow, vz * slow - 0.2, thick]
        frames.append(shrink(shaded(height)))
    save(name, frames)


def picture(name, frame):
    OUT.mkdir(parents=True, exist_ok=True)
    Image.fromarray((np.clip(np.rot90(frame), 0, 1) * 255).astype(np.uint8)).save(OUT / f"T_{name}.png")
    print(name, "saved", flush=True)


def splats():
    """Four marks on the ground in one picture. Drops that land at an angle are long and point away from the wound."""
    sheets = []
    for seed in range(4):
        random = np.random.default_rng(40 + seed)
        size = 1024
        height = np.zeros((size, size))
        middle, lean = np.array([size * 0.5, size * 0.5]), random.uniform(0, 2 * np.pi)
        middle -= np.array([np.cos(lean), np.sin(lean)]) * 130
        for _ in range((30, 8, 16, 4)[seed]):
            at = middle + random.normal(0, 34, 2)
            r = random.uniform(8, 34)
            stamp(height, *at, r, *(at + random.normal(0, 22, 2)), r * random.uniform(0.4, 0.9))
        for _ in range(700):
            angle = lean + random.normal(0, 0.62)
            out = np.array([np.cos(angle), np.sin(angle)])
            far = 40 + random.gamma(1.7, 95)
            r = (1.1 + random.pareto(1.9) * 1.3) * np.exp(-far / 700)
            r = min(r, 15)
            at = middle + out * far + random.normal(0, 7, 2)
            long = r * (0.3 + far / 190) * random.uniform(0.4, 1.5)
            stamp(height, *at, r, *(at + out * long), r * 0.75)
            if r > 4 and random.random() < 0.7:  # the drop runs on and leaves a tail with a bead at the end
                stamp(height, *(at + out * long), r * 0.5, *(at + out * long * 2.2), r * 0.16)
                stamp(height, *(at + out * long * 2.5), r * 0.3, *(at + out * long * 2.6), r * 0.3)
        flat = np.minimum(height, 5 + 0.05 * height)
        frame = shrink(shaded(flat, 0.7))
        # Blood dries from the edge, so the rim is darker than the middle.
        frame[..., 2] = np.clip(shrink(np.repeat((height / 9)[..., None], 4, 2))[..., 0], 0, 1)
        edge = np.minimum(np.linspace(0, 1, 512), np.linspace(1, 0, 512))
        fade = np.clip(edge / 0.05, 0, 1)
        frame[..., 3] *= fade[:, None] * fade[None, :]
        sheets.append(frame)
    picture("Splat", np.vstack([np.hstack(sheets[:2]), np.hstack(sheets[2:])]))


def holes():
    """Four bullet holes: red is how dark, green is the bright torn rim, blue is dust around it."""
    sheets = []
    size = 256
    y, x = np.mgrid[0:size, 0:size] / size - 0.5
    for seed in range(4):
        random = np.random.default_rng(70 + seed)
        angle, far = np.arctan2(y, x), np.hypot(x, y)
        def ragged(amount, waves):
            return 1 + sum(amount / (k ** 0.7) * np.sin(k * angle + random.uniform(0, 6.3)) * random.uniform(0.4, 1) for k in range(2, waves))
        hole = np.clip((0.055 * ragged(0.13, 9) - far) / 0.012, 0, 1)
        rim = np.exp(-((far - 0.085 * ragged(0.16, 12)) / 0.022) ** 2)
        grain = random.normal(0, 1, (size, size))
        dust = np.exp(-(far / (0.2 * ragged(0.12, 16))) ** 2) * np.clip(0.7 + 0.25 * grain, 0, 1)
        cracks = np.zeros_like(far)
        for _ in range(random.integers(4, 8)):
            way = random.uniform(-np.pi, np.pi)
            turn = np.angle(np.exp(1j * (angle - way - 0.15 * np.sin(far * 60 + random.uniform(0, 6)))))
            cracks = np.maximum(cracks, np.exp(-(turn * far / 0.0035) ** 2) * np.clip(1 - far / random.uniform(0.16, 0.36), 0, 1))
        dark = np.clip(hole + 0.75 * cracks, 0, 1)
        sheets.append(np.dstack([dark, rim * (1 - hole), dust, np.clip(np.maximum(np.maximum(dark, rim * 0.8), dust * 0.75), 0, 1) * np.clip((0.48 - far) / 0.08, 0, 1)]))
    picture("BulletHole", np.vstack([np.hstack(sheets[:2]), np.hstack(sheets[2:])]))


if __name__ == "__main__":
    spray("Blood", 8, 22, 520)
    splats()
    holes()
