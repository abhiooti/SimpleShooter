"""A small 3D smoke and fire solver, and a renderer that turns the result into flipbook textures.

The gas moves by the Euler equations on a grid: advect, push, then make the flow divergence-free with an FFT.
The renderer looks at the volume from the side and lights it from six directions, so a material can relight it later.
"""

import numpy as np
from numba import njit, prange
from scipy import fft


@njit(parallel=True, fastmath=True, cache=True)
def trace(field, u, v, w, step):
    """Semi-Lagrangian: every cell fetches the value that flows into it."""
    n, m, k = field.shape
    out = np.empty_like(field)
    for x in prange(n):
        for y in range(m):
            for z in range(k):
                # Half a step back first, so that swirls stay round.
                hx, hy, hz = x - 0.5 * step * u[x, y, z], y - 0.5 * step * v[x, y, z], z - 0.5 * step * w[x, y, z]
                ix, iy, iz = min(max(int(hx + 0.5), 0), n - 1), min(max(int(hy + 0.5), 0), m - 1), min(max(int(hz + 0.5), 0), k - 1)
                out[x, y, z] = sample(field, x - step * u[ix, iy, iz], y - step * v[ix, iy, iz], z - step * w[ix, iy, iz])
    return out


@njit(inline="always", fastmath=True)
def sample(field, x, y, z):
    n, m, k = field.shape
    x, y, z = min(max(x, 0.0), n - 1.001), min(max(y, 0.0), m - 1.001), min(max(z, 0.0), k - 1.001)
    i, j, l = int(x), int(y), int(z)
    a, b, c = x - i, y - j, z - l
    return (((field[i, j, l] * (1 - c) + field[i, j, l + 1] * c) * (1 - b) + (field[i, j + 1, l] * (1 - c) + field[i, j + 1, l + 1] * c) * b) * (1 - a)
            + ((field[i + 1, j, l] * (1 - c) + field[i + 1, j, l + 1] * c) * (1 - b) + (field[i + 1, j + 1, l] * (1 - c) + field[i + 1, j + 1, l + 1] * c) * b) * a)


@njit(parallel=True, fastmath=True, cache=True)
def sharpen(old, there, back, u, v, w, step):
    """MacCormack: take away the blur that going there and back again caused, without making new extremes."""
    n, m, k = old.shape
    out = np.empty_like(old)
    for x in prange(n):
        for y in range(m):
            for z in range(k):
                value = there[x, y, z] + 0.5 * (old[x, y, z] - back[x, y, z])
                i = int(min(max(x - step * u[x, y, z], 0.0), n - 1.001))
                j = int(min(max(y - step * v[x, y, z], 0.0), m - 1.001))
                l = int(min(max(z - step * w[x, y, z], 0.0), k - 1.001))
                low = high = old[i, j, l]
                for p in range(2):
                    for q in range(2):
                        for r in range(2):
                            near = old[i + p, j + q, l + r]
                            low, high = min(low, near), max(high, near)
                out[x, y, z] = min(max(value, low), high)
    return out


def advect(field, flow, step):
    there = trace(field, *flow, step)
    return sharpen(field, there, trace(there, *flow, -step), *flow, step)


@njit(parallel=True, fastmath=True, cache=True)
def swirl(u, v, w, amount):
    """Vorticity confinement: gives back the small curls that the grid smooths away."""
    n, m, k = u.shape
    cx, cy, cz, size = np.zeros_like(u), np.zeros_like(u), np.zeros_like(u), np.zeros_like(u)
    for x in prange(1, n - 1):
        for y in range(1, m - 1):
            for z in range(1, k - 1):
                a = 0.5 * (w[x, y + 1, z] - w[x, y - 1, z] - v[x, y, z + 1] + v[x, y, z - 1])
                b = 0.5 * (u[x, y, z + 1] - u[x, y, z - 1] - w[x + 1, y, z] + w[x - 1, y, z])
                c = 0.5 * (v[x + 1, y, z] - v[x - 1, y, z] - u[x, y + 1, z] + u[x, y - 1, z])
                cx[x, y, z], cy[x, y, z], cz[x, y, z], size[x, y, z] = a, b, c, np.sqrt(a * a + b * b + c * c)
    for x in prange(2, n - 2):
        for y in range(2, m - 2):
            for z in range(2, k - 2):
                a, b, c = size[x + 1, y, z] - size[x - 1, y, z], size[x, y + 1, z] - size[x, y - 1, z], size[x, y, z + 1] - size[x, y, z - 1]
                length = np.sqrt(a * a + b * b + c * c) + 1e-5
                a, b, c = a / length, b / length, c / length
                u[x, y, z] += amount * (b * cz[x, y, z] - c * cy[x, y, z])
                v[x, y, z] += amount * (c * cx[x, y, z] - a * cz[x, y, z])
                w[x, y, z] += amount * (a * cy[x, y, z] - b * cx[x, y, z])


class Gas:
    """Lengths are in cells and time is in frames."""

    def __init__(self, size, seed=1):
        self.size = size
        self.flow = [np.zeros((size,) * 3, np.float32) for _ in range(3)]
        self.smoke = np.zeros((size,) * 3, np.float32)
        self.heat = np.zeros((size,) * 3, np.float32)
        self.random = np.random.default_rng(seed)
        waves = np.meshgrid(*[2 * np.pi * np.fft.fftfreq(size).astype(np.float32)] * 2, 2 * np.pi * np.fft.rfftfreq(size).astype(np.float32), indexing="ij")
        self.waves = [np.sin(wave) for wave in waves]
        self.inverse = sum(wave * wave for wave in self.waves)
        self.inverse[self.inverse < 1e-9] = np.inf
        self.inverse = (1 / self.inverse).astype(np.float32)

    def ball(self, centre, radius, rough=0.0):
        """1 inside a ball and 0 outside, with a soft and ragged edge. The centre is 0..1 of the box, the radius too."""
        axis = (np.arange(self.size, dtype=np.float32) + 0.5) / self.size
        x, y, z = np.meshgrid(axis - centre[0], axis - centre[1], axis - centre[2], indexing="ij", sparse=True)
        away = np.sqrt(x * x + y * y + z * z) / radius
        if rough:
            away = away + rough * self.noise(5.0)
        return np.clip((1.15 - away) / 0.3, 0, 1).astype(np.float32)

    def noise(self, scale):
        """Smooth noise around 0. The scale is how many lumps fit across the box."""
        count = self.size
        sound = fft.rfftn(self.random.standard_normal((count,) * 3).astype(np.float32), workers=4)
        far = np.sqrt(sum(np.square(f) for f in np.meshgrid(*[np.fft.fftfreq(count) * count] * 2, np.fft.rfftfreq(count) * count, indexing="ij", sparse=True)))
        sound *= np.where(far > 0.5, 1 / np.maximum(far, scale) ** 2.2, 0)
        field = fft.irfftn(sound, (count,) * 3, workers=4).astype(np.float32)
        return field / field.std()

    def stir(self, amount, scale, where):
        for part in self.flow:
            part += amount * self.noise(scale) * where

    def project(self, swell=None):
        """Makes the flow divergence-free, except where hot gas swells up by itself."""
        parts = [fft.rfftn(part, workers=4) for part in self.flow]
        pressure = sum(part * wave for part, wave in zip(parts, self.waves)) * self.inverse
        if swell is not None:
            source = fft.rfftn(swell, workers=4)
            source[0, 0, 0] = 0
            pressure = pressure + 1j * source * self.inverse
        self.flow = [fft.irfftn(part - wave * pressure, (self.size,) * 3, workers=4) for part, wave in zip(parts, self.waves)]

    def step(self, seconds=1.0, lift=0.0, fall=0.0, curl=0.2, cool=0.0, thin=0.0, drag=0.0, swell=None):
        self.flow = [advect(part, self.flow, seconds) * (1 - drag * seconds) for part in self.flow]
        self.flow[2] += seconds * (lift * self.heat - fall * self.smoke)
        swirl(*self.flow, curl * seconds)
        self.project(swell)
        self.smoke = np.maximum(advect(self.smoke, self.flow, seconds) * np.float32(np.exp(-thin * seconds)), 0)
        if self.heat.any():
            self.heat = np.maximum(advect(self.heat, self.flow, seconds) - cool * seconds, 0)


def look(density, thick, soft=0.35):
    """The volume from the side (along y). Returns alpha and how bright light from six sides makes it: right, left, top, bottom, back, front."""
    size = density.shape[0]
    cell = thick / size
    seen = np.exp(-cell * (np.cumsum(density, axis=1) - density))  # what is left of the view ray at each cell
    weight = seen * (1 - np.exp(-cell * density))
    alpha = weight.sum(axis=1)

    def lit(axis, flip):
        lined = np.flip(density, axis) if flip else density
        depth = np.cumsum(lined, axis=axis) * cell
        depth = np.flip(depth, axis) if flip else depth
        # Light that bounces inside reaches deeper than light that goes straight.
        light = (1 - soft) * np.exp(-depth) + soft * np.exp(-0.25 * depth)
        return (weight * light).sum(axis=1) / np.maximum(alpha, 1e-4)

    return alpha, [lit(0, True), lit(0, False), lit(2, True), lit(2, False), lit(1, True), lit(1, False)]
