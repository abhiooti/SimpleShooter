"""The acted scenes of Simple Shooter: clips for the films before, during and after a match. Same skeleton as the game's clips."""

import math

from mathutils import Vector

import characters
from artkit import Pose, between, smooth, turned
from characters import GRIPS, SHOULDERED, stand


def feet_at(left, right):
    return {name: ((x, y, z), turned(x=pitch, z=yaw)) for name, (x, y, z, pitch, yaw) in (("l", left), ("r", right))}


def held(place, turn):
    return Vector(place), turned(*turn).to_quaternion()


def blend(a, b, part):
    return a[0].lerp(b[0], part), a[1].slerp(b[1], part) if a[1].dot(b[1]) >= 0 else a[1].slerp(-b[1], part)


def act(pelvis, hips, chest, head, left_foot, right_foot, gun, left=None, left_elbow=(0.6, 0.5, -1), right_elbow=(-0.6, 0.5, -1), knees=None):
    """hips, chest and head are (forward, sideways, around) in degrees. The left hand holds the rifle unless it has a place."""
    middle = [(a + b) / 2 for a, b in zip(hips, chest)]
    return Pose().solve(
        pelvis=pelvis, hips=turned(*hips), spine=turned(*middle), chest=turned(*chest), head=turned(*head), feet=feet_at(left_foot, right_foot),
        weapon=(gun[0], gun[1].to_matrix()), grips=GRIPS, hands={"l": left} if left is not None else None,
        elbows={"l": left_elbow, "r": right_elbow}, knees=knees)


def mix(a, b, part):
    return tuple(x + (y - x) * part for x, y in zip(a, b))


def on_guard(gun):
    return gun[0] + gun[1].to_matrix() @ Vector(GRIPS["l"])


# The last pose of `stand`, so every scene can end ready to fight.
STAND_HIPS, STAND_CHEST, STAND_HEAD = (0, 0, -22), (5, 0, -26), (1, 0, -3)
STAND_L, STAND_R = (11, -14, 9, 0, -4), (-13, 16, 9, 0, -38)
READY = held(SHOULDERED, (0, 0, 0))

DROP_SECONDS = 3.8
LAND = 0.55


def drop(time):
    """Jumps from the dropship, lands on one knee with a fist on the deck, looks up, and raises the rifle."""
    height = 760 * (1 - (time / LAND) ** 2) if time < LAND else 0.0
    pelvis = between([(0, (0, 0, 92)), (LAND, (0, 0, 72)), (LAND + 0.1, (0, 5, 49)), (LAND + 0.32, (0, 5, 52)), (1.75, (0, 5, 51)), (2.6, (0, 2, 86)), (3.1, (0, 2, 92))], time)
    hips = between([(0, (4, 0, 0)), (LAND, (18, 0, 6)), (LAND + 0.1, (34, 0, 10)), (1.75, (28, 0, 8)), (2.7, (3, 0, -16)), (3.1, STAND_HIPS)], time)
    chest = between([(0, (6, 0, 0)), (LAND, (26, 0, 14)), (LAND + 0.1, (58, 0, 24)), (LAND + 0.32, (50, 0, 22)), (1.75, (46, 0, 20)), (2.7, (8, 0, -18)), (3.1, STAND_CHEST)], time)
    head = between([(0, (24, 0, 0)), (LAND, (30, 0, 2)), (LAND + 0.1, (50, 0, 6)), (1.25, (44, 0, 6)), (1.6, (2, 0, 2)), (3.1, STAND_HEAD)], time)
    left_foot = between([(0, (13, -18, 28, 12, 6)), (LAND, (16, -26, 9, 0, 12)), (2.2, (16, -26, 9, 0, 12)), (2.5, (13, -18, 13, 6, 2)), (2.8, STAND_L)], time)
    right_foot = between([(0, (-12, 22, 32, 50, -8)), (LAND, (-14, 30, 11, 46, -12)), (LAND + 0.1, (-14, 34, 11, 62, -12)), (1.95, (-14, 34, 11, 62, -12)), (2.4, (-14, 24, 16, 26, -26)), (2.8, STAND_R)], time)
    place = between([(0, (-34, -10, 118)), (LAND, (-44, 2, 104)), (LAND + 0.1, (-50, 2, 62)), (1.8, (-50, 2, 66)), (2.4, (-30, -14, 102))], time)
    turn = between([(0, (20, 0, 10)), (LAND, (10, 0, -20)), (LAND + 0.1, (14, 0, -46)), (1.8, (12, 0, -46)), (2.4, (22, 0, 6))], time)
    gun = blend(held(place, turn), READY, smooth((time - 2.2) / 0.85))
    free = Vector(between([(0, (48, -8, 124)), (LAND, (38, -34, 70)), (LAND + 0.1, (19, -42, 6)), (1.75, (19, -42, 6)), (2.3, (22, -46, 84))], time))
    left = free.lerp(on_guard(gun), smooth((time - 2.0) / 0.75)) if time < 2.75 else None
    return act(pelvis, hips, chest, head, left_foot, right_foot, gun, left, right_elbow=mix((-0.4, 1, -0.3), (-0.6, 0.5, -1), smooth((time - 1.9) / 0.6)), knees={"l": (0.5, -1, 0), "r": (-0.5, -1, -0.3)}).spun(0, height)


BOOT_SECONDS = 3.4


def slumped(time, jerk=0.0):
    """A robot that is switched off, hanging from its own hips."""
    return act(
        (0, 6, 80 - jerk), (14, 0, 0), (48 - jerk * 3, 4, 0), (72 - jerk * 5, 10 + jerk * 3, 8), (13, -4, 9, 0, 8), (-13, 4, 9, 0, -8),
        held((-27, -32, 72 + jerk), (62, 0, 0)), left=(24, -34, 66 + jerk), left_elbow=(1, 0.6, 0), right_elbow=(-1, 0.6, 0))


def boot(time):
    """Two dead twitches, then the head snaps up, the back locks straight with an overshoot, and the rifle comes up."""
    jerk = sum(math.exp(-(time - at) * 9) * math.sin((time - at) * 48) * 1.6 for at in (0.35, 0.75) if time > at)
    if time < 1.1:
        return slumped(time, jerk)
    back = between([(1.1, 1), (1.45, 1), (1.72, -0.14), (1.9, 0.04), (2.05, 0)], time)
    neck = between([(1.1, 1), (1.22, -0.12), (1.34, 0)], time)
    aim = between([(2.1, 0), (2.42, 1.05), (2.55, 1)], time)
    scan = between([(1.4, 0), (1.62, 24), (1.8, 24), (2.05, -20), (2.2, -20), (2.45, 0)], time)
    chest = mix(mix((2, 0, 0), (48, 4, 0), back), STAND_CHEST, aim)
    head = mix((chest[0] * neck * 0.4 + 2, 0, scan), (72, 10, 8), max(min(neck, 1.0), -0.15))
    pelvis = mix(mix((0, 0, 92), (0, 6, 80), back), (0, 2, 92), aim)
    hips = mix(mix((0, 0, 0), (14, 0, 0), back), STAND_HIPS, aim)
    gun = blend(held(mix((-27, -14, 88), (-27, -32, 72), back), mix((48, 0, 0), (62, 0, 0), back)), READY, max(0.0, min(aim, 1.0)))
    free = Vector(mix((27, -8, 84), (24, -34, 66), back))
    step = smooth((time - 2.05) / 0.35)
    left_foot, right_foot = mix((13, -4, 9, 0, 8), STAND_L, step), mix((-13, 4, 9, 0, -8), STAND_R, step)
    left = free.lerp(on_guard(gun), max(0.0, min(aim, 1.0))) if time < 2.5 else None
    return act(pelvis, hips, chest, head, left_foot, right_foot, gun, left,
               left_elbow=mix((0.6, 0.5, -1), (1, 0.6, 0), max(back, 0)), right_elbow=mix((-0.6, 0.5, -1), (-1, 0.6, 0), max(back, 0)))


ALL_CLEAR_SECONDS = 5.0


def all_clear(time):
    """Scans over the sights, lowers the rifle, calls it in with a hand on the helmet, and looks up for the ride home."""
    scan = between([(0, 0), (0.5, 26), (0.85, 26), (1.4, -22), (1.7, -22), (2.0, 0)], time)
    down = smooth((time - 1.7) / 0.8)
    call = between([(2.3, 0), (2.85, 1), (4.1, 1), (4.7, 0.0)], time)
    up = between([(3.3, 0), (4.1, 1)], time)
    breath = math.sin(time * 2.4)
    hips = mix((0, 0, -22 + scan * 0.4), (0, 0, -6), down)
    chest = mix((5, 0, -26 + scan), (0 + breath, 0, -4), down)
    head = mix((1, 0, -3 + scan), (10 - 36 * up - 4 * call, -8 * call, 8 * call), down)
    gun = blend((READY[0] + turned(z=scan) @ Vector((0, -20, 0)) - Vector((0, -20, 0)), turned(z=scan).to_quaternion()), held((-29, -12, 90 + breath * 0.5), (52, 0, 12)), down)
    ear = Vector((15.5, -7, 166)) + Vector((0, 3 * up, 0))
    rest = Vector((29, -6, 88))
    free = rest.lerp(ear, call) + Vector((16, -12, 0)) * math.sin(math.pi * call)  # around the chest, not through it
    left = on_guard(gun).lerp(free, smooth((time - 1.75) / 0.6)) if time > 1.75 else None
    right_foot = between([(1.8, STAND_R), (2.1, (-13, 6, 13, 6, -30)), (2.45, (-13, -2, 9, 0, -18))], time)
    return act((0, 2 - 4 * down, 92 + 1.5 * down), hips, chest, head, STAND_L, right_foot, gun, left, left_elbow=mix((0.6, 0.7, -1), (1, 0.1, -0.6), call))


SCENES = {
    "Drop": (DROP_SECONDS, drop),
    "Off": (1.0, slumped),
    "Boot": (BOOT_SECONDS, boot),
    "AllClear": (ALL_CLEAR_SECONDS, all_clear),
}
characters.ANIMATIONS.update(SCENES)
