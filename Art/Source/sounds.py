"""Mixes every sound in the game from real recordings. The recordings and who made them are in Recordings/CREDITS.md.

    pip install numpy      (and ffmpeg, to read the recordings)
    python sounds.py

Writes .wav files to ../Export/Sounds.
"""

from audiokit import band, boost, curve, drive, loop, mix, onsets, save, snap, space, take


def shots():
    """A real AK-47, close by. The crack comes from the close microphone and the roll from the far one."""
    for index in range(1, 5):
        crack = curve(take(f"rifle_{index}", 0, 1.6), [(0, 1), (0.12, 0.9), (0.5, 0.45), (1.6, 0.15)])
        body = boost(band(crack, 45, 9000, 2), 130, 1.7)
        roll = band(take(f"rifle_far_{1 + index % 2}", 0, 2.4), 80, 5000, 2)
        action = band(take("bolt", 0.0, 0.42, pitch=1.15), 1200, None)
        save(f"Shot_{index}", mix(2.2, (0, 1, drive(body, 1.6)), (0.004, 0.35, roll), (0.035, 0.1, action)), 0.3)


def handling():
    """Timed to the hands in Epic's reload animation, which is 2.2 seconds long."""
    cloth = band(take("cloth_1"), 200, 6000)
    save("Reload", space(mix(2.2,
        (0.05, 0.12, cloth),
        (0.22, 0.6, take("mag_2")), (0.30, 0.45, take("handle_gun", 1.03, 0.12)),
        (0.60, 0.2, cloth), (0.72, 0.08, take("armour_2", 0.0, 0.3)),
        (1.00, 0.85, take("mag_1", pitch=0.9)), (1.08, 0.35, take("body_1", 0, 0.2)),
        (1.48, 0.9, take("bolt", 0.0, 0.47)), (1.86, 0.16, cloth)), 0.35, 0.08), 0.13)
    save("Dry", take("gear_clicks", 1.12, 0.2), 0.08)
    drops = [take("coin", 0.05, 0.9, pitch=1.5), take("coin", 0.19, 0.7, pitch=1.3), take("coin", 0.05, 0.9, pitch=1.75)]
    for index, drop in enumerate(drops, 1):
        save(f"Casing_{index}", band(drop, 2200, None), 0.045)


def hits():
    """A round going into dirt, off steel and into a body."""
    for index, start in enumerate((0.1, 0.25, 0.0), 1):
        stones = snap(take("rocks_1" if index < 3 else "rocks_2", start, 0.5, pitch=1.15))
        slap = snap(band(take(f"thud_{index}", 0.05, 0.6, pitch=1.6), 90, 3000))
        save(f"HitGround_{index}", space(mix(0.6, (0, 0.8, slap), (0, 0.6, band(stones, 700, None)), (0.09, 0.25, take(f"step_sand_{index}"))), 0.4, 0.1), 0.15)
        struck = take("metal_hit_1", onsets("metal_hit_1")[index], 0.2, pitch=1.35)
        whine = curve(take(f"ping_{index}", 0, 0.7, pitch=0.8), [(0, 0.2), (0.05, 1), (0.7, 0)])
        save(f"HitMetal_{index}", space(mix(0.8, (0, 1, struck), (0.004, 0.22, whine)), 0.5, 0.12), 0.15)
        meat = take(("wet_1", "wet_2", "body_3")[index - 1], 0.0 if index > 1 else 0.05, 0.35, pitch=1.1)
        punch = band(take(f"body_{index}", 0, 0.3, pitch=0.85), 60, 2500)
        save(f"HitBody_{index}", curve(mix(0.4, (0, 1, punch), (0.004, 0.55, meat)), [(0, 1), (0.06, 0.8), (0.4, 0)]), 0.17)


def bodies():
    for index in range(1, 7):
        foot = take(f"step_sand_{index}", fade_in=0.004)
        heel = band(take(f"boot_{1 + index % 4}", 0, 0.3), 50, 700)
        rattle = band(take("armour_2", 0.1 * (index % 3), 0.16), 900, None)
        save(f"Step_{index}", mix(0.45, (0, 0.8, foot), (0, 0.5, heel), (0.03, 0.05, rattle)), 0.075)
    for index in range(1, 5):
        save(f"Hurt_{index}", space(snap(band(take(f"pain_{index}", fade_out=0.08, pitch=0.94), 110), floor=0.12), 0.3, 0.06), 0.14)
    for index in range(1, 4):
        save(f"Death_{index}", space(snap(band(take(f"death_{index}", fade_out=0.15, pitch=0.93), 110), floor=0.12), 0.5, 0.08), 0.14)
    fall = [(0, 0.9, band(take("body_3", pitch=0.7), 40, 2500)), (0.02, 0.8, band(take("jump_1", pitch=0.8), 40, 900)), (0.03, 0.25, take("armour_1", 1.2, 0.5)),
            (0.16, 0.45, band(take("body_2", pitch=0.8), 60, 2500)), (0.2, 0.3, take("step_sand_4", pitch=0.8)), (0.3, 0.14, take("armour_2"))]
    save("Fall", mix(1.2, *fall), 0.16)
    save("Land", space(mix(1.6, *fall, (0, 0.7, band(take("thud_1", 0.2, 0.7, pitch=0.7), 30, 300)), (0.02, 0.6, take("step_sand_2", pitch=0.7))), 0.6, 0.1), 0.22)


def places():
    wind = band(take("storm_wind", 0, 44), 90, 4000, 2)
    battle = band(take("far_blast", 0, 5, fade_out=1.0), 30, 420)
    save("Ambience", loop(mix(44, (0, 1, wind), (9.0, 0.22, battle), (26.5, 0.16, battle), (28.0, 0.12, battle)), 4), 0.05, mono=False)

    # An old siren, heard across the yard.
    call = space(band(take("siren", 0.1, 3.7, fade_in=0.4, fade_out=1.4, pitch=0.9), 250, 2600), 2.0, 0.6, 1800)
    hit = space(band(take("drums", 5.24, 0.55), 30, 900), 2.2, 0.5, 1200)
    save("Wave", mix(6.5, (0, 0.6, call), (0, 0.8, hit)), 0.12, mono=False)

    blades = curve(take("helicopter", 0.04, 10.5), [(0, 0), (2.6, 1), (4.6, 1), (8, 0.2), (10.4, 0)])
    engine = curve(band(take("storm_wind", 5, 10.4, pitch=1.6), 200, 5000), [(0, 0.1), (2.6, 1), (4.6, 1), (8, 0.3), (10.4, 0)])
    thrust = curve(band(mix(10.4, (0, 1, take("rocket", 0, 6, fade_in=1.5, fade_out=1)), (4.6, 1, take("rocket", 0, 6, fade_in=1, fade_out=2))), 25, 500), [(0, 0), (2.6, 0.8), (4.6, 0.8), (8.5, 0.15), (10.4, 0)])
    save("Dropship", mix(10.4, (0, 1, boost(blades, 90, 2.2)), (0, 0.5, engine), (0, 0.5, thrust)), 0.2, mono=False)


def endings():
    boom = space(band(take("drums", 5.24, 0.55), 28, 1200), 2.8, 0.7, 1500)
    toll = curve(band(take("clang_1", 0, 5, pitch=0.5), 40, 1400), [(0, 1), (5, 0.1)])
    air = curve(band(take("drone", 12, 7, fade_in=1.5, fade_out=3), 60, 1500), [(0, 0.3), (2, 1), (7, 0)])
    save("Win", mix(7, (0, 1, boom), (0.56, 0.7, boom), (1.12, 1.1, boom), (1.12, 0.5, air)), 0.16, mono=False)
    save("Lose", mix(7, (0, 0.9, boom), (0.02, 0.6, toll), (0.3, 0.8, band(air, 40, 500))), 0.16, mono=False)


def music():
    """Low drums over a dark hum. The drums come and go, so that the loop is a minute long."""
    drums = mix(72, *[(12 * turn, (0.35, 0.8, 1.0, 0.0, 0.7, 1.0)[turn], band(take("drums", fade_in=0, fade_out=0), 30, (400, 1200, 5000, 300, 900, 5000)[turn], 2)) for turn in range(6)])
    hum = band(take("drone", 0, 76, fade_in=0, fade_out=0), 45, 3000, 2)
    save("Music", loop(mix(76, (0, 0.55, drums), (72, 0.2, band(take("drums", 0, 4, fade_in=0, fade_out=0), 30, 400, 2)), (0, 1, hum)), 4), 0.09, mono=False)


if __name__ == "__main__":
    for make in (shots, handling, hits, bodies, places, endings, music):
        make()
