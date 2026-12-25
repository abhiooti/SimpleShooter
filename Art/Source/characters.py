"""The Simple Shooter soldier and enemy robot, their rifle, and the animations they share."""

import math

from mathutils import Vector

from artkit import Pose, Shape, between, stepping_feet, turned


def rifle(shape, body, accent, glow):
    """Built in the right palm, barrel along -Y. The grip is at (-79, 0, 145)."""
    x, z = -79, 145
    put = dict(bone="weapon")
    shape.box(body, (4.6, 40, 8), (x, -14, z + 9), bevel=1.0, **put)                       # receiver
    shape.box(accent, (5.2, 24, 4.5), (x, -20, z + 14), top=(0.6, 0.92), bevel=0.8, **put)  # top cover
    shape.box(body, (3.6, 6, 13), (x, 0.5, z), turn=(-16, 0, 0), bevel=1.0, **put)          # grip
    shape.box(accent, (4.2, 7.5, 17), (x, -16, z - 1), turn=(10, 0, 0), bevel=0.9, **put)   # magazine
    shape.box(body, (3.4, 16, 5), (x, 12, z + 9), bevel=0.8, **put)                          # stock bar
    shape.box(accent, (4.4, 9, 13), (x, 21, z + 6), top=(1, 0.8), bevel=1.2, **put)          # stock pad
    shape.box(accent, (5.6, 24, 6.4), (x, -43, z + 9.5), top=(0.8, 1), bevel=1.0, **put)     # hand guard
    shape.box(body, (3.6, 5, 9), (x, -42, z + 3), turn=(12, 0, 0), bevel=0.9, **put)         # front grip
    shape.rod("Steel", (x, -54, z + 10), (x, -72, z + 10), 1.5, **put)                       # barrel
    shape.rod(body, (x, -68, z + 10), (x, -77, z + 10), 2.4, **put)                          # muzzle
    shape.box(body, (3, 13, 2), (x, -14, z + 17.5), bevel=0.5, **put)                        # sight rail
    shape.rod(body, (x, -7, z + 21), (x, -20, z + 21), 2.5, **put)                           # sight
    shape.rod(glow, (x, -19.4, z + 21), (x, -20.4, z + 21), 2.0, **put)
    for side in (-1, 1):
        shape.box(glow, (0.5, 14, 0.9), (x + side * 2.8, -42, z + 10.2), bevel=0.2, **put)


def soldier(materials):
    s = Shape("SK_Soldier", materials)
    white, blue, suit = "ArmourWhite", "ArmourBlue", "SuitDark"

    # Torso: a dark suit with separate plates on top.
    s.tube(suit, [((0, 1, 90), 14, 10), ((0, 1, 98), 16, 11), ((0, 0, 106), 14, 10)], "pelvis", square=2.6)
    s.tube(suit, [((0, 0, 103), 14, 10), ((0, 0, 114), 13, 9.5), ((0, 0, 126), 15, 11)], "spine", square=2.5)
    s.tube(suit, [((0, 0, 122), 15, 11), ((0, 0, 136), 18, 12.5), ((0, 0, 148), 14, 9), ((0, 0, 152), 7, 6)], "chest", square=2.5)
    s.box(white, (31, 9, 19), (0, -9.5, 137), turn=(-6, 0, 0), top=(0.84, 0.85), bevel=2.4, segments=3, bone="chest")
    s.box(blue, (12, 3, 10), (0, -14.5, 138), turn=(-6, 0, 0), top=(1.25, 1), bevel=1.0, bone="chest")
    s.box("GlowCyan", (5, 1, 1.4), (0, -16.3, 140), bevel=0.4, bone="chest")
    s.box(white, (26, 6, 7), (0, -8, 120.5), top=(1.1, 1.1), bevel=1.6, bone="spine")
    s.box(white, (22, 5, 6), (0, -7.6, 112.5), top=(1.1, 1.1), bevel=1.4, bone="spine")
    s.box(white, (28, 8, 22), (0, 9.5, 137), turn=(6, 0, 0), top=(0.85, 0.9), bevel=2.2, bone="chest")
    s.box(blue, (22, 11, 26), (0, 17, 134), top=(0.88, 0.8), bevel=2.2, bone="chest")        # backpack
    s.box("Gunmetal", (14, 3, 14), (0, 23, 133), bevel=1.0, bone="chest")
    for side in (-1, 1):
        s.box("GlowCyan", (1.4, 1, 9), (side * 8.6, 22.6, 134), bevel=0.4, bone="chest")
        s.rod("Gunmetal", (side * 8, 16, 146), (side * 8, 16, 153), 1.6, bone="chest")
    s.tube(white, [((0, 1, 148), 12, 10), ((0, 1, 153), 9.5, 8.5)], "chest", square=2.3)       # collar

    # Belt, pouches and hip plates.
    s.tube("Gunmetal", [((0, 0.5, 101), 17, 12), ((0, 0.5, 106), 17, 12)], "pelvis", square=2.8)
    for x, y in ((-12, -10), (12, -10), (-5, -12.5), (5, -12.5)):
        s.box(blue, (6, 4.5, 7.5), (x, y, 102.5), bevel=0.9, bone="pelvis")
    s.box(white, (12, 5, 15), (0, -9.5, 91), top=(1.25, 1), bevel=1.6, bone="pelvis")
    s.box(white, (18, 5, 13), (0, 11, 93), bevel=1.8, bone="pelvis")

    # Helmet: rounded shell, wrap-around visor, jaw guard and ear pods.
    s.tube(suit, [((0, 1, 149), 6.2, 6.2), ((0, 0, 161), 6.4, 6.6)], "neck")
    s.ball(white, (23, 27, 25), (0, 0.5, 169), bone="head", segments=28)
    s.ball("Rubber", (21.4, 24, 15), (0, -2.6, 167.5), bone="head", segments=28)
    s.ball("GlowCyan", (19.5, 23.5, 4.6), (0, -3.6, 169.2), bone="head", segments=28)
    s.box(white, (13, 9, 8), (0, -8.6, 159.5), top=(1.25, 1.05), bevel=2.0, bone="head")
    s.box("Gunmetal", (6, 3, 3.4), (0, -13, 159.5), bevel=0.8, bone="head")
    s.box(blue, (5, 24, 4), (0, 1, 180.5), top=(0.7, 0.8), bevel=1.4, bone="head")
    for side in (-1, 1):
        s.rod(blue, (side * 10.4, 1, 167), (side * 13.2, 1, 167), 4.4, bone="head")
        s.rod("Gunmetal", (side * 13, 1, 167), (side * 13.8, 1, 167), 2.4, bone="head")

    def limbs(side, letter):
        def arm(x):
            return side * x
        upper, fore, hand = f"upperarm_{letter}", f"forearm_{letter}", f"hand_{letter}"
        thigh, shin, foot = f"thigh_{letter}", f"shin_{letter}", f"foot_{letter}"

        s.ball(suit, (15, 14, 14), (arm(19), 0, 145), bone=upper)
        s.tube(suit, [((arm(17), 0, 145), 6.4, 6.4), ((arm(32), 0, 145), 5.8, 5.8), ((arm(46), 0, 145), 4.9, 4.9)], upper)
        s.ball("Rubber", (11, 11, 11), (arm(46), 0, 145), bone=fore)
        s.tube(suit, [((arm(46), 0, 145), 4.9, 4.9), ((arm(56), 0, 145), 5.4, 5.4), ((arm(72), 0, 145), 3.9, 3.9)], fore)
        s.ball(white, (20, 21, 18), (arm(20.5), 0, 148), bone=upper, segments=24)              # shoulder
        s.box(blue, (10, 14, 2.6), (arm(22), 0, 156.4), turn=(0, side * 14, 0), bevel=1.0, bone=upper)
        s.box(white, (13, 11.5, 11.5), (arm(35), 0, 145), bevel=2.6, bone=upper)
        s.tube(white, [((arm(51), 0, 145), 6.8, 6.8), ((arm(59), 0, 145), 7.2, 7.0), ((arm(69), 0, 145), 5.4, 5.4)], fore, square=3)
        s.box(blue, (12, 7, 3), (arm(60), 0, 152), bevel=1.0, bone=fore)
        s.box("GlowCyan", (7, 1.4, 1), (arm(60), 0, 153.8), bevel=0.3, bone=fore)
        s.box("Rubber", (11, 9, 7.5), (arm(78), -0.5, 145), bevel=2.4, segments=3, bone=hand)   # fist
        s.box(white, (7, 8, 2), (arm(76.5), 0, 149.2), bevel=0.8, bone=hand)
        s.box("Rubber", (4, 5, 4), (arm(76), -5.5, 145), bevel=1.4, bone=hand)

        x = side * 9.5
        s.tube(suit, [((x, 0, 98), 9, 9.5), ((x, 0, 84), 9, 9.5), ((x, 0, 66), 7.6, 8), ((x, 0, 52), 6, 6.4)], thigh)
        s.ball("Rubber", (12.4, 13, 13), (x, 0, 52), bone=shin)
        s.tube(suit, [((x, 0, 52), 6, 6.4), ((x, 1.5, 38), 6.4, 7), ((x, 0.5, 20), 4.8, 5), ((x, 0, 9), 4.6, 4.8)], shin)
        s.box(white, (14, 8, 25), (x + side * 1.6, -5.4, 77), top=(1.12, 1.1), bevel=2.6, segments=3, bone=thigh)
        s.box(blue, (3, 12, 17), (x + side * 9.2, 0, 80), bevel=1.2, bone=thigh)
        s.box("Gunmetal", (4, 10, 12), (x + side * 11, 1, 78), bevel=1.0, bone=thigh)           # holster
        s.box(white, (11.5, 6, 11), (x, -6.8, 53), top=(0.85, 0.7), bevel=2.2, segments=3, bone=shin)  # knee
        s.box(white, (13, 9, 27), (x, -3.4, 31), top=(1.08, 1.0), bevel=2.6, segments=3, bone=shin)
        s.box(blue, (6, 2.4, 15), (x, -8.4, 32), top=(1.2, 1), bevel=0.9, bone=shin)
        s.box(white, (10, 6, 18), (x, 5.6, 30), bevel=2.0, bone=shin)
        s.box("Rubber", (10.5, 27, 4), (x, -5, 2), bevel=1.2, bone=foot)                        # boot
        s.box("Gunmetal", (10, 24, 8), (x, -4.5, 6.6), top=(0.85, 0.7), shift=(0, 2.5), bevel=2.2, segments=3, bone=foot)
        s.box(white, (9, 9, 5), (x, -12, 8), turn=(18, 0, 0), top=(0.85, 0.7), bevel=1.4, bone=foot)

    s.mirrored(limbs)
    rifle(s, "Gunmetal", "ArmourWhite", "GlowCyan")
    return s.finish()


def robot(materials):
    s = Shape("SK_Robot", materials)
    rust, metal, dark = "ArmourRust", "Gunmetal", "WallDark"

    # A narrow waist with a visible spine under a heavy chest.
    s.box(metal, (20, 14, 12), (0, 0, 98), top=(0.8, 0.8), bevel=2.4, bone="pelvis")
    s.box(rust, (12, 4, 15), (0, -8.5, 93), top=(1.3, 1), bevel=1.2, bone="pelvis")
    s.box(rust, (14, 4, 12), (0, 8.5, 95), bevel=1.2, bone="pelvis")
    for index in range(4):
        s.rod("Steel", (0, 0, 104 + index * 5), (0, 0, 107.6 + index * 5), 6.2 - index * 0.2, bone="spine")
    s.rod("Rubber", (0, 0, 102), (0, 0, 126), 4.2, bone="spine")
    for side in (-1, 1):
        s.rod(metal, (side * 8, -2, 104), (side * 10, -2, 126), 1.5, bone="spine")
    s.box(dark, (31, 21, 24), (0, 0, 137), top=(1.18, 0.95), bevel=3.6, segments=3, bone="chest")
    s.box(rust, (17, 6, 19), (-9.6, -11, 139), turn=(-8, 0, -12), top=(1.05, 0.9), bevel=2.0, bone="chest")
    s.box(rust, (17, 6, 19), (9.6, -11, 139), turn=(-8, 0, 12), top=(1.05, 0.9), bevel=2.0, bone="chest")
    s.rod(metal, (0, -9, 132), (0, -14.4, 132), 5.4, bone="chest")
    s.rod("GlowRed", (0, -13, 132), (0, -15, 132), 3.8, bone="chest")
    s.box(metal, (24, 10, 20), (0, 13, 139), top=(0.8, 0.7), bevel=2.0, bone="chest")
    for side in (-1, 1):
        s.rod("Steel", (side * 7, 17, 144), (side * 9, 21, 160), 2.6, bone="chest")
        s.rod("Rubber", (side * 9, 21, 159), (side * 9.2, 21.4, 161), 1.9, bone="chest")
        for index in range(3):
            s.box("Rubber", (6, 1, 1.4), (side * 9, -14.6, 143 - index * 3), turn=(0, 0, side * 12), bevel=0.3, bone="chest")

    # A low wedge head with one bright eye slot.
    s.rod("Steel", (0, 1, 148), (0, 0, 160), 3.6, bone="neck")
    s.ring("Rubber", 4.2, 1.0, (0, 0.6, 153), bone="neck")
    s.box(dark, (17, 21, 15), (0, -1, 166), top=(0.82, 0.8), shift=(0, 1.5), bevel=2.8, segments=3, bone="head")
    s.box(rust, (18.4, 15, 5), (0, 2, 173), top=(0.75, 0.75), bevel=1.8, bone="head")
    s.box(rust, (15, 6, 6), (0, -10, 161), top=(1.15, 1.1), bevel=1.4, bone="head")
    s.box("Rubber", (16.4, 3, 5), (0, -10.8, 167.4), bevel=0.9, bone="head")
    s.box("GlowRed", (13, 1.6, 1.7), (0, -12.1, 167.6), bevel=0.5, bone="head")
    s.rod("GlowRed", (4, -11, 167.6), (4, -13.2, 167.6), 2.1, bone="head")
    for side in (-1, 1):
        s.rod(metal, (side * 8, 0, 166), (side * 11, 0, 166), 4.2, bone="head")
    s.rod("Steel", (9.6, 3, 168), (10.4, 5, 184), 0.6, bone="head")

    def limbs(side, letter):
        upper, fore, hand = f"upperarm_{letter}", f"forearm_{letter}", f"hand_{letter}"
        thigh, shin, foot = f"thigh_{letter}", f"shin_{letter}", f"foot_{letter}"
        s.rod(metal, (side * 15, 0, 145), (side * 24, 0, 145), 7.2, bone=upper)
        s.box(rust, (17, 20, 16), (side * 24, 0, 149), top=(0.8, 0.8), bevel=2.6, segments=3, bone=upper)
        s.box("HazardYellow", (17.6, 5, 3), (side * 24, 0, 147), bevel=0.6, bone=upper)
        s.rod("Steel", (side * 24, -2.4, 145), (side * 45, -2.4, 145), 2.2, bone=upper)
        s.rod("Steel", (side * 24, 2.6, 145), (side * 45, 2.6, 145), 2.6, bone=upper)
        s.box(dark, (11, 9, 9.5), (side * 36, 0, 145), bevel=1.8, bone=upper)
        s.rod(metal, (side * 46, 0, 139.5), (side * 46, 0, 150.5), 5.2, bone=fore)
        s.box(dark, (20, 9, 9), (side * 58, 0, 145), bevel=2.0, bone=fore)
        s.box(rust, (17, 11.5, 6), (side * 59, 0, 149.5), top=(0.85, 0.75), bevel=1.6, bone=fore)
        s.rod("Steel", (side * 66, 0, 145), (side * 73, 0, 145), 3.0, bone=fore)
        s.box(metal, (8, 9, 8), (side * 76.5, 0, 145), bevel=1.6, bone=hand)
        for index in range(3):
            s.box("Steel", (7, 2.3, 6), (side * 81, -3 + index * 3, 143), turn=(0, side * 28, 0), bevel=0.7, bone=hand)

        x = side * 9.5
        s.rod(metal, (x - 6, 0, 94), (x + 6, 0, 94), 6.2, bone=thigh)
        s.rod("Steel", (x, 3, 94), (x, 2.4, 53), 2.6, bone=thigh)
        s.box(dark, (11, 11, 30), (x, -1, 76), top=(1.15, 1.2), bevel=2.4, bone=thigh)
        s.box(rust, (12.4, 5, 24), (x, -7, 78), top=(1.1, 1.0), bevel=1.8, bone=thigh)
        s.rod(metal, (x - 6.4, 0, 52), (x + 6.4, 0, 52), 5.6, bone=shin)
        s.rod("Steel", (x, 5, 50), (x, 4, 16), 1.9, bone=shin)
        s.box(dark, (10.5, 10, 34), (x, -0.4, 31), top=(1.05, 1.2), bevel=2.2, bone=shin)
        s.box(rust, (11.6, 5, 29), (x, -6, 33), top=(1.15, 1.2), bevel=1.6, bone=shin)
        s.rod(metal, (x - 5.4, 0, 9), (x + 5.4, 0, 9), 4.4, bone=foot)
        s.box(dark, (12, 22, 6), (x, -6, 3.2), top=(0.8, 0.75), shift=(0, 2), bevel=1.6, bone=foot)
        s.box(rust, (10, 10, 4), (x, -10, 6.6), turn=(16, 0, 0), top=(0.8, 0.7), bevel=1.2, bone=foot)
        s.box("Steel", (7, 7, 4), (x, 8, 2.4), bevel=1.0, bone=foot)

    s.mirrored(limbs)
    rifle(s, "Rubber", "ArmourRust", "GlowRed")
    return s.finish()


# ---------------------------------------------------------------- animation

GRIPS = {"r": (0, 0, 0), "l": (0, -42, 3)}
SHOULDERED = (-9.5, -27, 131)  # the rifle grip while aiming
RUN_SECONDS = 0.6
RUN_SPEED = 500.0  # cm/s that the run cycle is animated for


def stand(time=0.0, kick=0.0):
    breath = math.sin(time * math.pi)
    lift = 0.5 * breath
    x, y, z = SHOULDERED
    return Pose().solve(
        pelvis=(0, 2, 92 + lift * 0.4),
        hips=turned(z=-22),
        spine=turned(x=4, z=-20),
        chest=turned(x=5, z=-26),
        head=turned(x=1 + breath * 0.4, z=-3),
        feet={"l": ((11, -14, 9), turned(z=-4)), "r": ((-13, 16, 9), turned(z=-38))},
        weapon=((x, y + kick * 5, z + lift + kick * 0.8), turned(x=-kick * 4)),
        grips=GRIPS,
    )


def run(time, direction):
    phase = time / RUN_SECONDS
    twice = math.sin(phase * 4 * math.pi)
    once = math.sin(phase * 2 * math.pi)
    x, y = direction
    lean = turned(x=11 * -y, y=6 * x)
    bounce = 2.6 * twice
    gun = SHOULDERED
    return Pose().solve(
        pelvis=(0, 2, 88 + bounce),
        hips=lean @ turned(z=-14 + 7 * once * -y),
        spine=lean @ turned(x=3, z=-18),
        chest=turned(x=6 * -y + 3, y=3 * x, z=-24 - 4 * once),
        head=turned(x=2, z=-3),
        feet=stepping_feet(phase, direction, stride=98 if x == 0 else 80, lift=20 if x == 0 else 12, width=9 if x == 0 else 13),
        weapon=((gun[0] + once * 1.2, gun[1], gun[2] - 3.5 + bounce * 0.7), turned(x=1.4 * twice, z=1.6 * once)),
        grips=GRIPS,
    )


def in_air(time):
    pose = dict(once=math.sin(time * math.pi))
    x, y, z = SHOULDERED
    return Pose().solve(
        pelvis=(0, 2, 96),
        hips=turned(x=8, z=-14), spine=turned(x=8, z=-18), chest=turned(x=8, z=-24), head=turned(x=4, z=-3),
        feet={"l": ((10, -16, 34 + pose["once"]), turned(x=20)), "r": ((-11, 20, 22), turned(x=42))},
        weapon=((x, y, z + 1), turned(x=3)),
        grips=GRIPS,
    )


RELOAD_SECONDS = 1.6


def reload(time):
    tilt = between([(0, 0), (0.25, 1), (1.3, 1), (1.6, 0)], time)
    x, y, z = SHOULDERED
    gun_at = Vector((x + 3 * tilt, y + 2 * tilt, z - 9 * tilt))
    gun_turn = turned(x=-16 * tilt, y=-24 * tilt, z=16 * tilt)
    guard = gun_at + gun_turn @ Vector(GRIPS["l"])
    magazine = gun_at + gun_turn @ Vector((0, -17, -8))
    belt = Vector((15, -13, 101))
    hand = between([(0, tuple(guard)), (0.3, tuple(magazine)), (0.4, tuple(magazine)), (0.7, tuple(belt)),
                    (0.82, tuple(belt)), (1.12, tuple(magazine + Vector((0, 0, -7)))), (1.22, tuple(magazine)), (1.6, tuple(guard))], time)
    return Pose().solve(
        pelvis=(0, 2, 92), hips=turned(z=-22), spine=turned(x=5, z=-20), chest=turned(x=8, z=-22),
        head=turned(x=2 + 14 * tilt, z=-3 - 4 * tilt),
        feet={"l": ((11, -14, 9), turned(z=-4)), "r": ((-13, 16, 9), turned(z=-38))},
        weapon=(gun_at, gun_turn), grips={"r": GRIPS["r"]}, hands={"l": hand},
    )


DEATH_SECONDS = 1.3


def death(time):
    """Knees give way, then falls onto the back."""
    drop = between([(0, 92), (0.35, 74), (0.95, 17), (1.08, 20), (1.3, 16)], time)
    tip = between([(0, 0), (0.35, -14), (0.95, -86), (1.3, -88)], time)
    back = between([(0, 2), (0.35, 12), (0.95, 52), (1.3, 54)], time)
    slump = between([(0, 0), (0.4, 1), (1.3, 0.2)], time)
    fling = between([(0, 0), (0.95, 1)], time)
    body = turned(x=tip)
    chest = turned(x=tip * 0.98 + 10 * slump)
    floor = 13
    height = lambda value: max(value, floor)
    gun = (between([(0, -9.5), (0.95, -50)], time), between([(0, -27), (0.95, 70)], time), height(between([(0, 131), (0.35, 104), (0.95, 9)], time)))
    left = (between([(0, 0), (0.95, 58)], time), between([(0, -60), (0.95, 78)], time), height(between([(0, 134), (0.35, 118), (0.95, 9)], time)))
    return Pose().solve(
        pelvis=(0, back, drop), hips=body, spine=turned(x=tip + 5 * slump), chest=chest, head=turned(x=tip + 18 * slump + 6),
        feet={"l": ((12 + 5 * fling, -14 - 12 * fling, 9), turned(x=-26 * fling, z=12 * fling)),
              "r": ((-12 - 6 * fling, 14 - 22 * fling, 9), turned(x=-20 * fling, z=-20 * fling))},
        weapon=(gun, turned(y=-80 * fling, z=-35 * fling)), grips={"r": GRIPS["r"]}, hands={"l": left},
        knees={"l": (0.5, -1, 0.4), "r": (-0.6, -1, 0.4)},
    )


ANIMATIONS = {
    "Idle": (2.0, stand),
    "Run_F": (RUN_SECONDS, lambda time: run(time, (0, -1))),
    "Run_B": (RUN_SECONDS, lambda time: run(time, (0, 1))),
    "Run_L": (RUN_SECONDS, lambda time: run(time, (1, 0))),
    "Run_R": (RUN_SECONDS, lambda time: run(time, (-1, 0))),
    "Air": (1.0, in_air),
    "Fire": (0.1, lambda time: stand(0, between([(0, 1), (0.1, 0)], time))),
    "Reload": (RELOAD_SECONDS, reload),
    "Death": (DEATH_SECONDS, death),
}

HERO, ENEMY = soldier, robot
