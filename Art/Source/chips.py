"""Draws the small pictures that need no simulation: chips of stone flying out of a bullet hole.

    pip install numpy pillow
    python chips.py

Writes T_Chips.png to ../Export/Textures. Red, green and blue are the light from the top, the right and the left, alpha is the shape.
"""

from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parent.parent / "Export" / "Textures"
SIZE, ACROSS, SMOOTH = 128, 4, 4


def chip(seed):
    """A broken stone: the space inside a handful of random planes, seen from the front."""
    random = np.random.default_rng(seed)
    size = SIZE * SMOOTH
    y, x = np.mgrid[size:0:-1, 0:size] / size * 2 - 1
    ways = random.normal(size=(16, 3))
    ways[:, 2] = np.abs(ways[:, 2]) * 0.7
    ways /= np.linalg.norm(ways, axis=1)[:, None]
    ways[:4] = (1, 0, 0.1), (-1, 0, 0.1), (0, 1, 0.1), (0, -1, 0.1)  # keeps it inside its square
    reach = random.uniform(0.35, 0.62, 16)
    stretch = random.uniform(0.65, 1.0, 2)
    x, y = x / stretch[0], y / stretch[1]
    # The front of the stone is the lowest plane at every point.
    depth = (reach[:, None, None] - ways[:, 0, None, None] * x - ways[:, 1, None, None] * y) / np.maximum(ways[:, 2, None, None], 0.05)
    face = np.argmin(depth, axis=0)
    inside = np.take_along_axis(depth, face[None], 0)[0] > -0.35
    normal = ways[face] + random.normal(0, 0.05, (size, size, 1)).repeat(3, 2)
    light = np.stack([np.clip(normal @ np.array(way), 0, 1) for way in ((0, 0.85, 0.5), (0.85, 0, 0.5), (-0.85, 0, 0.5))], -1)
    picture = np.dstack([0.12 + 0.88 * light, inside.astype(float)])
    return picture.reshape(SIZE, SMOOTH, SIZE, SMOOTH, 4).mean((1, 3))


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    rows = [np.hstack([chip(row * ACROSS + column) for column in range(ACROSS)]) for row in range(ACROSS)]
    Image.fromarray((np.clip(np.vstack(rows), 0, 1) * 255).astype(np.uint8)).save(OUT / "T_Chips.png")
