"""Props and the outpost arena for Simple Shooter."""

import math
import random

from artkit import Shape

ARENA = 2200  # half the arena's width


def floor_tile(m):
    s = Shape("SM_Floor", m)
    s.box("FloorTrim", (400, 400, 18), (0, 0, -10), bevel=0)
    for x in (-1, 1):
        for y in (-1, 1):
            s.box("FloorPanel", (192, 192, 6), (x * 99, y * 99, -3), bevel=2)
            for bx in (-1, 1):
                for by in (-1, 1):
                    s.rod("Gunmetal", (x * 99 + bx * 84, y * 99 + by * 84, -1), (x * 99 + bx * 84, y * 99 + by * 84, 0.4), 4, segments=8)
    return s


def floor_mark(m):
    s = Shape("SM_FloorMark", m)
    for index in range(6):
        s.box("HazardYellow", (30, 40, 0.8), (-150 + index * 60, 0, 0.5), bevel=0, shift=(16, 0))
    return s


def wall(m):
    s = Shape("SM_Wall", m)
    s.box("WallDark", (400, 40, 420), (0, 0, 210), bevel=3)
    s.box("WallPanel", (184, 14, 180), (-97, -21, 135), top=(0.97, 1), bevel=5)
    s.box("WallPanel", (184, 14, 180), (97, -21, 135), top=(0.97, 1), bevel=5)
    s.box("WallPanel", (380, 14, 90), (0, -21, 330), bevel=5)
    s.box("Gunmetal", (396, 24, 34), (0, -22, 18), bevel=4)
    s.box("GlowCyan", (340, 4, 6), (0, -27, 252), bevel=1)
    s.box("Gunmetal", (404, 60, 26), (0, 0, 428), bevel=5)
    for x in (-150, 150):
        s.box("HazardYellow", (30, 2, 12), (x, -29, 60), bevel=0.5)
        s.rod("Steel", (x, -30, 296), (x, -30, 364), 4)
    return s


def pillar(m):
    s = Shape("SM_Pillar", m)
    s.box("Gunmetal", (130, 130, 40), (0, 0, 20), top=(0.88, 0.88), bevel=5)
    s.box("WallPanel", (92, 92, 430), (0, 0, 240), bevel=12)
    s.box("WallDark", (100, 100, 60), (0, 0, 150), bevel=6)
    for turn in range(4):
        angle = turn * math.pi / 2
        s.box("GlowCyan", (7, 3, 210), (math.sin(angle) * 46.5, -math.cos(angle) * 46.5, 310), turn=(0, 0, turn * 90), bevel=1)
    s.box("Gunmetal", (120, 120, 30), (0, 0, 465), top=(0.9, 0.9), bevel=5)
    return s


def barrier(m):
    s = Shape("SM_Barrier", m)
    s.box("WallDark", (240, 62, 24), (0, 0, 12), bevel=4)
    s.box("WallPanel", (232, 46, 96), (0, 0, 66), top=(0.95, 0.5), bevel=6)
    s.box("Gunmetal", (226, 28, 10), (0, 0, 117), bevel=3)
    for side in (-1, 1):
        s.box("GlowCyan", (120, 3, 5), (0, side * 21, 78), turn=(side * 7, 0, 0), bevel=1)
        for x in (-88, 88):
            s.box("HazardYellow", (22, 4, 46), (x, side * 21.5, 62), turn=(side * 7, 0, 0), bevel=1)
    return s


def crate(m):
    s = Shape("SM_Crate", m)
    s.box("CrateGreen", (112, 112, 104), (0, 0, 56), bevel=3)
    for x in (-1, 1):
        for y in (-1, 1):
            s.box("Gunmetal", (16, 16, 116), (x * 53, y * 53, 58), bevel=3)
    for z in (8, 108):
        for side in (-1, 1):
            s.box("Gunmetal", (104, 12, 14), (0, side * 54, z), bevel=2.5)
            s.box("Gunmetal", (12, 104, 14), (side * 54, 0, z), bevel=2.5)
    for turn in range(4):
        angle = turn * math.pi / 2
        s.box("WallDark", (44, 4, 26), (math.sin(angle) * 57, -math.cos(angle) * 57, 58), turn=(0, 0, turn * 90), bevel=2)
        s.box("GlowWarm", (16, 2, 4), (math.sin(angle) * 59.4, -math.cos(angle) * 59.4, 62), turn=(0, 0, turn * 90), bevel=0.6)
    return s


def container(m):
    s = Shape("SM_Container", m)
    s.box("ContainerOrange", (584, 226, 240), (0, 0, 130), bevel=3)
    for index in range(19):  # ribs
        for side in (-1, 1):
            s.box("ContainerOrange", (15, 10, 214), (-270 + index * 30, side * 114, 130), top=(0.7, 1), bevel=2)
    for x in (-1, 1):
        for y in (-1, 1):
            s.box("Gunmetal", (18, 18, 256), (x * 293, y * 114, 130), bevel=3)
            for z in (8, 252):
                s.box("Steel", (28, 26, 18), (x * 291, y * 113, z), bevel=3)
        s.box("Gunmetal", (14, 226, 14), (x * 293, 0, 10), bevel=2)
        s.box("Gunmetal", (14, 226, 14), (x * 293, 0, 250), bevel=2)
    for y in (-1, 1):
        s.box("Gunmetal", (586, 14, 14), (0, y * 115, 10), bevel=2)
        s.box("Gunmetal", (586, 14, 14), (0, y * 115, 250), bevel=2)
        s.box("WallPanel", (130, 3, 60), (120, y * 120.5, 170), bevel=1)
    for y in (-60, -24, 24, 60):
        s.rod("Steel", (299, y, 24), (299, y, 236), 3)
        s.box("Steel", (6, 24, 8), (302, y - 8, 118), bevel=1.5)
    return s


def barrel(m):
    s = Shape("SM_Barrel", m)
    s.rod("ArmourBlue", (0, 0, 0), (0, 0, 92), 30, segments=24, bevel=0.08)
    for z in (6, 31, 61, 86):
        s.ring("Gunmetal", 30, 2, (0, 0, z), segments=24, sides=6)
    s.rod("HazardYellow", (0, 0, 40), (0, 0, 52), 30.6, segments=24, bevel=0.01)
    s.rod("Steel", (14, 0, 91), (14, 0, 95), 5)
    return s


def lamp(m):
    s = Shape("SM_LampPost", m)
    s.box("Gunmetal", (50, 50, 30), (0, 0, 15), top=(0.7, 0.7), bevel=5)
    s.tube("WallDark", [((0, 0, 20), 9, 9), ((0, 0, 480), 6, 6), ((0, -40, 520), 5, 5), ((0, -110, 530), 5, 5)], segments=12)
    s.box("Gunmetal", (30, 90, 12), (0, -130, 530), bevel=4)
    s.box("GlowWarm", (22, 76, 3), (0, -130, 523), bevel=1)
    return s


def generator(m):
    s = Shape("SM_Generator", m)
    s.box("Gunmetal", (250, 170, 24), (0, 0, 12), bevel=4)
    s.box("WallPanel", (220, 140, 130), (0, 0, 88), top=(0.92, 0.9), bevel=9)
    s.rod("WallDark", (-60, 0, 150), (-60, 0, 196), 44, segments=28)
    s.rod("GlowCyan", (-60, 0, 194), (-60, 0, 199), 32, segments=28)
    for index in range(6):
        s.box("Rubber", (100, 4, 5), (50, -72, 60 + index * 14), bevel=1)
        s.box("Rubber", (100, 4, 5), (50, 72, 60 + index * 14), bevel=1)
    s.tube("Steel", [((60, 30, 140), 9, 9), ((60, 30, 190), 9, 9), ((30, 40, 210), 9, 9), ((-20, 40, 196), 9, 9)], segments=12)
    s.box("GlowRed", (6, 3, 6), (-90, -72, 110), bevel=1)
    return s


def tower(m):
    """A big shape outside the walls so the horizon is not empty."""
    s = Shape("SM_Tower", m)
    s.box("WallDark", (620, 620, 900), (0, 0, 450), top=(0.86, 0.86), bevel=24)
    s.box("WallPanel", (460, 460, 640), (0, 0, 1200), top=(0.9, 0.9), bevel=20)
    s.box("WallDark", (560, 560, 70), (0, 0, 900), bevel=14)
    s.box("WallDark", (500, 500, 60), (0, 0, 1530), bevel=14)
    for turn in range(4):
        angle = turn * math.pi / 2
        for level in range(5):
            for column in range(4):
                if (level * 7 + column * 3 + turn) % 4:
                    across, out = -120 + column * 80, 228 - level * 4.5
                    x = math.cos(angle) * across + math.sin(angle) * out
                    y = math.sin(angle) * across - math.cos(angle) * out
                    s.box("GlowWarm" if (level + column) % 3 else "GlowCyan", (44, 8, 26), (x, y, 980 + level * 100), turn=(0, 0, turn * 90), bevel=2)
    s.rod("Steel", (120, 60, 1540), (120, 60, 2050), 9, end_radius=3)
    s.ball("GlowRed", (26, 26, 26), (120, 60, 2050), segments=12)
    s.rod("Gunmetal", (-90, -40, 1540), (-90, -40, 1640), 60, segments=20)
    return s


def dropship(m):
    """Seen in the films only. The nose points along -Y, and the middle of the hold is at the origin."""
    s = Shape("SM_Dropship", m)
    body = [((0, -430, -14), 34, 26), ((0, -380, -4), 82, 60), ((0, -290, 14), 122, 92), ((0, -120, 24), 150, 112), ((0, 160, 26), 150, 114), ((0, 330, 40), 118, 88), ((0, 470, 64), 66, 46)]
    s.tube("ArmourWhite", body, square=3.4, segments=32)
    s.tube("GlowCyan", [((0, -392, 22), 56, 30), ((0, -330, 44), 84, 40), ((0, -262, 66), 82, 38)], square=3.0, segments=24)      # cockpit glass
    s.box("ArmourBlue", (250, 330, 18), (0, 30, 136), top=(0.8, 0.85), bevel=6)
    s.box("Gunmetal", (210, 420, 40), (0, 10, -84), top=(1.15, 1.05), bevel=8)
    s.box("GlowWarm", (120, 200, 6), (0, 30, -106), bevel=2)                                                                       # open hatch
    for side in (-1, 1):
        s.box("ArmourBlue", (6, 250, 46), (side * 150, 20, 34), bevel=2)
        s.box("GlowCyan", (5, 170, 7), (side * 154, 20, 34), bevel=1)
        s.rod("Gunmetal", (side * 80, 20, 104), (side * 300, 20, 118), 26, segments=12)
        for y in (-180, 250):                                                                                                    # four engines
            reach = 300 if y < 0 else 270
            s.box("ArmourWhite", (150, 90, 24), (side * (reach - 110), y, 92), turn=(0, side * -8, 0), top=(0.95, 0.8), bevel=6)
            s.rod("ArmourWhite", (side * reach, y, 40), (side * reach, y, 150), 70, end_radius=58, segments=28)
            s.ring("Gunmetal", 70, 9, (side * reach, y, 40), segments=32)
            s.ring("ArmourBlue", 62, 7, (side * reach, y, 148), segments=32)
            s.rod("GlowCyan", (side * reach, y, 34), (side * reach, y, 40), 52, segments=28)
        s.box("ArmourWhite", (12, 130, 150), (side * 74, 420, 150), turn=(-24, side * 14, 0), top=(1, 0.55), bevel=4)              # tail fins
        s.box("GlowRed", (14, 10, 30), (side * 92, 468, 206), turn=(-24, side * 14, 0), bevel=2)
        s.rod("Gunmetal", (side * 60, -400, -40), (side * 60, -500, -46), 7, segments=12)
        s.box("HazardYellow", (4, 60, 14), (side * 118, -250, -20), bevel=1)
    return s


PROPS = [floor_tile, floor_mark, wall, pillar, barrier, crate, container, barrel, lamp, generator, tower, dropship]


def layout():
    """(mesh, x, y, z, yaw, scale) for every piece, and the lights."""
    rng = random.Random(4)
    pieces = []
    put = lambda mesh, x, y, yaw=0, z=0, scale=1.0: pieces.append((mesh, x, y, z, yaw, scale))

    steps = range(-ARENA + 200, ARENA, 400)
    for x in steps:
        for y in steps:
            put("SM_Floor", x, y, rng.choice((0, 90, 180, 270)))
    for along in steps:
        put("SM_Wall", along, ARENA + 20, 0)
        put("SM_Wall", along, -ARENA - 20, 180)
        put("SM_Wall", ARENA + 20, along, 270)
        put("SM_Wall", -ARENA - 20, along, 90)
    for x in (-1, 1):
        for y in (-1, 1):
            put("SM_Pillar", x * (ARENA - 30), y * (ARENA - 30))
            put("SM_Pillar", x * 900, y * 900)
            put("SM_LampPost", x * 1500, y * 2050, 0 if y > 0 else 180)

    put("SM_Container", -1250, 350, 90)
    put("SM_Container", 1300, -300, 80)
    put("SM_Container", 450, 1500, 5)
    put("SM_Container", -500, -1550, 184)
    put("SM_Container", 455, 1505, 12, z=262)
    put("SM_Generator", -1500, 1500, 45)
    put("SM_Generator", 1550, -1500, 225)
    for x, y, yaw in ((0, 620, 0), (0, -760, 0), (640, 0, 90), (-640, 0, 90), (-420, 1050, 35), (520, -1150, 30),
                      (1250, 800, -40), (-1250, -850, -35), (1750, 250, 90), (-1800, -200, 90)):
        put("SM_Barrier", x, y, yaw)
    for x, y in ((330, 480), (-360, -470), (-1000, 1450), (1080, -1050), (-1650, 900), (1700, 1300), (700, -1750), (-1050, -1350)):
        put("SM_Crate", x, y, rng.uniform(-14, 14))
        put("SM_Crate", x + 128, y + rng.uniform(-14, 14), rng.uniform(-10, 10))
        if rng.random() < 0.7:
            put("SM_Crate", x + 60, y + 4, rng.uniform(10, 35), z=116)
    for x, y in ((-1060, 640), (-1010, 700), (1100, -640), (1050, -590), (850, 1560), (1700, -1200), (-1760, 1220), (-150, -1690), (-90, -1650)):
        put("SM_Barrel", x, y, rng.uniform(0, 360))
    for x, y, yaw in ((0, 1900, 0), (0, -1900, 0), (1900, 0, 90), (-1900, 0, 90)):
        put("SM_FloorMark", x, y, yaw)
    for x, y, scale in ((-3300, 3600, 1.2), (600, 4200, 1.5), (3500, 3300, 1.0), (4200, -400, 1.3), (-4300, 300, 1.1), (-3400, -3500, 1.4), (300, -4100, 1.0), (3600, -3500, 1.2)):
        put("SM_Tower", x, y, rng.uniform(0, 90), z=-200, scale=scale)

    lights = []
    for x in (-1, 1):
        for y in (-1, 1):
            lights.append({"at": (x * 1500, y * 1920, 490), "color": (1.0, 0.62, 0.3), "power": 9000, "radius": 1600})
            lights.append({"at": (x * 900, y * 780, 330), "color": (0.25, 0.75, 1.0), "power": 3500, "radius": 1100})
    return pieces, lights


SUN = {"pitch": -16, "yaw": 40, "color": (1.0, 0.5, 0.26), "lux": 4.0, "sky": (0.09, 0.12, 0.28), "sky_light": 1.2, "fog": (0.4, 0.24, 0.21), "fog_density": 0.012}
START = (0, -350)
NAV_SIZE = (4400, 4400)
