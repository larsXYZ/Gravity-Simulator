"""SHOT, and that the main things are drawn. Broad checks: looks are judged by eye."""
import colorsys
import json
import math

import pytest

from sim import G, Sim

Image = pytest.importorskip("PIL.Image")


def picture(sim, folder, name="shot"):
    return Image.open(sim.shot(folder / f"{name}.png")).convert("RGB")


def brightness(pixel):
    return sum(pixel) / 3


def test_star_is_drawn_where_it_is(sim, tmp_path):
    sim.cmd("SET gui 0")
    sim.add(200, 100, 0, 0, 1000, "STAR")
    sim.flush()
    sim.cmd("CAM TO 0 0 1280 0")
    image = picture(sim, tmp_path)
    assert image.size == (1280, 720)
    assert brightness(image.getpixel((640 + 200, 360 + 100))) > 150
    assert brightness(image.getpixel((20, 700))) < 5
    sim.cmd("CAM TO 200 100 1280 0")
    assert brightness(picture(sim, tmp_path).getpixel((640, 360))) > 150, "the camera did not move"


def test_interface_can_be_hidden(sim, tmp_path):
    sim.cmd("SET gui 1")
    shown = picture(sim, tmp_path)
    sim.cmd("SET gui 0")
    hidden = picture(sim, tmp_path)
    assert brightness(shown.getpixel((100, 12))) > 200
    assert max(hidden.getdata()) == (0, 0, 0)


def test_picture_shows_the_latest_state(sim, tmp_path):
    sim.cmd("SET gui 0")
    body = sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.flush()
    sim.cmd("CAM TO 0 0 1280 0")
    with_star = picture(sim, tmp_path)
    sim.cmd(f"REMOVE {body}")
    sim.step(1)
    without = picture(sim, tmp_path)
    assert brightness(with_star.getpixel((640, 360))) > 150 > 5 > brightness(without.getpixel((640, 360)))


@pytest.mark.parametrize("layer", ["gravity", "temperature", "gravity_vectors", "habitability"])
def test_layers_change_the_picture(sim, tmp_path, layer):
    sim.add(0, 0, 0, 0, 1000, "STAR")
    sim.flush()
    sim.batch(["SET gui 0", "CAM TO 0 0 2560 0"])
    off = picture(sim, tmp_path, "off")
    sim.cmd(f"SET layer_{layer} 1")
    on = picture(sim, tmp_path, "on")
    changed = sum(a != b for a, b in zip(off.getdata(), on.getdata()))
    assert changed > 0.01 * off.width * off.height


def show(sim, folder, bodies, width, dust=()):
    """A picture of bodies with fixed temperatures, (0, 0) in the middle at (640, 360)."""
    path = folder / "scene.json"
    path.write_text(json.dumps({"bodies": [
        {"id": i + 1, "x": x, "y": y, "xv": 0, "yv": 0, "mass": mass, "type": type, "temp": temperature, "fuel": 100 * mass}
        for i, (x, y, mass, type, temperature) in enumerate(bodies)], "particles": [
        {"x": x, "y": y, "xv": 0, "yv": 0, "size": 2, "temp": temperature, "remove_at": 1e9, "ice": 0}
        for x, y, temperature in dust]}))
    sim.cmd("SEED 1")  # the same random colours in every picture
    sim.load(path)
    sim.batch(["SET gui 0", "SET gravity 0", "SET heat 0", f"CAM TO 0 0 {width} 0"])
    return picture(sim, folder)


@pytest.mark.parametrize("bloom", [0, 1])
@pytest.mark.parametrize("width", [300, 1280, 20000])
def test_stars_have_the_colour_of_their_temperature(sim, tmp_path, width, bloom):
    sim.cmd(f"SET bloom {bloom}")
    redness = []
    for mass, temperature in (700, 2800), (1500, 4700), (3300, 18500):
        r, g, b = show(sim, tmp_path, [(0, 0, mass, "STAR", temperature)], width).getpixel((640, 360))
        assert max(r, g, b) > 200, "a star is bright"
        redness.append(r - b)
    assert redness[0] > redness[1] + 30 > redness[2] + 60, redness
    assert redness[0] > 80 and redness[2] < -10, redness


@pytest.mark.parametrize("bloom", [0, 1])
@pytest.mark.parametrize("temperature,color", [(3000, (255, 162, 60)), (4500, (255, 206, 146)), (12000, (200, 213, 255))])
def test_light_only_lightens_the_blackbody_colour(sim, tmp_path, temperature, color, bloom):
    """Glow, paler core and compression may mix in white, but must not shift the hue."""
    sim.cmd(f"SET bloom {bloom}")
    image = show(sim, tmp_path, [(0, 0, 1500, "STAR", temperature)], 300)
    hue = colorsys.rgb_to_hsv(*color)[0]
    for x in 640, 740, 840, 1000:  # from the middle of the star into its glow
        shown = colorsys.rgb_to_hsv(*image.getpixel((x, 360)))
        assert shown[1] > 0.03 and abs(shown[0] - hue) < 0.03, (x, image.getpixel((x, 360)))


WORLDS = [(10, "ROCKY"), (80, "TERRESTRIAL"), (250, "GASGIANT")]


@pytest.mark.parametrize("mass,type", WORLDS)
def test_day_and_night(sim, tmp_path, mass, type):
    radius = mass ** (1 / 3) / (0.3 if type == "GASGIANT" else 0.5)
    world, side = (0, 0, mass, type, 250), 0.6 * 1280 / 16
    left, right, middle = (640 - side, 360), (640 + side, 360), (640, 360)
    sun_left, sun_right = (-600, 0, 1500, "STAR", 4700), (600, 0, 1500, "STAR", 4700)

    lit = show(sim, tmp_path, [world, sun_left], radius * 16)
    day, night = brightness(lit.getpixel(left)), brightness(lit.getpixel(right))
    assert day > 2 * night > 10, "the night side is dark, but not black"
    lit = show(sim, tmp_path, [world, sun_right], radius * 16)
    assert brightness(lit.getpixel(right)) > 2 * brightness(lit.getpixel(left))

    for lights in [], [sun_left, sun_right]:
        plain = show(sim, tmp_path, [world, *lights], radius * 16)
        assert abs(brightness(plain.getpixel(left)) - brightness(plain.getpixel(right))) < 6, "lit from one side"

    far = show(sim, tmp_path, [world, sun_left], radius * 1280)  # one pixel in radius
    assert brightness(far.getpixel(middle)) > 0.6 * day, "a small dot must stay readable"


@pytest.mark.parametrize("mass,type", WORLDS)
def test_hot_worlds_glow_on_both_sides(sim, tmp_path, mass, type):
    radius = mass ** (1 / 3) / (0.3 if type == "GASGIANT" else 0.5)
    side = 0.6 * 1280 / 16
    colors = {}
    for temperature in 1000, 1600, 3000, 6000:
        image = show(sim, tmp_path, [(0, 0, mass, type, temperature), (-600, 0, 1500, "STAR", 4700)], radius * 16)
        day, colors[temperature] = image.getpixel((640 - side, 360)), image.getpixel((640 + side, 360))
        if temperature >= 1500:
            assert brightness(colors[temperature]) > 0.93 * brightness(day), "dark night side on a molten world"
            assert brightness(image.getpixel((640, 360 - round(1.1 * 1280 / 16)))) > 8, "no glow around it"
    r, g, b = colors[1000]
    assert r > 2 * g and r > 2 * b, "dark red"
    r, g, b = colors[1600]
    assert r > 200 and r > g + 60 > b + 100, "orange"
    assert min(colors[6000]) > 200, "white-hot"
    assert brightness(colors[1000]) < brightness(colors[1600]) < brightness(colors[3000]) < brightness(colors[6000])


@pytest.mark.parametrize("bloom", [0, 1])
@pytest.mark.parametrize("temperature", [1200, 2000, 5000])
def test_dust_has_the_colour_of_a_body_as_hot(sim, tmp_path, temperature, bloom):
    """The stream of a torn body must look like the body it comes from."""
    sim.cmd(f"SET bloom {bloom}")
    cloud = [(40 + x, y, temperature) for x in range(-15, 16) for y in range(-15, 16)]
    image = show(sim, tmp_path, [(-40, 0, 200, "GASGIANT", temperature)], 200, cloud)
    body, dust = (image.getpixel((640 + side * 256, 360)) for side in (-1, 1))
    assert all(abs(a - b) < 40 for a, b in zip(body, dust)), (body, dust)


def test_very_hot_dust_sparkles_instead_of_hiding_the_view(sim, tmp_path):
    """Its light must not go on growing with the temperature: exploded hot stars leave dust of 200,000 K."""
    sim.cmd("SET bloom 0")
    reach = {}  # of the light around one particle, in particle radii (2, 12.8 pixels each)
    for temperature in 3000, 5900, 6100, 20000, 66000, 200000:
        image = show(sim, tmp_path, [], 100, [(0, 0, temperature)])
        reach[temperature] = sum(brightness(image.getpixel((x, 360))) > 1 for x in range(640, 1280)) / 25.6
    sizes = list(reach.values())
    assert sizes == sorted(sizes), reach
    assert 1.4 < reach[3000] < 1.7 and 2.1 < reach[5900] < 2.5, ("ordinary dust has changed", reach)
    assert reach[6100] - reach[5900] < 0.1, ("a jump", reach)
    assert reach[200000] < 2.2 * reach[5900], reach


@pytest.mark.parametrize("shaders", [True, False])
def test_tides_stretch_the_drawing(tmp_path, shaders):
    with Sim(shaders=shaders) as sim:
        sim.reset(gui=0, gravity=0, heat=0, max_particles=0)  # only the shape
        sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
        world = sim.add(0, 120, 0, 0, 40)  # the hole is above it in the picture
        sim.step(300)  # stretching takes time
        body = sim.object(world)
        sim.cmd(f"CAM TO {body['x']} {body['y']} {body['radius'] * 16} 0")
        image = picture(sim, tmp_path)
        lit = lambda pixels: sum(brightness(image.getpixel(p)) > 30 for p in pixels)
        high, wide = lit((640, y) for y in range(720)), lit((x, 360) for x in range(1280))
        assert wide > 100 and high > 1.15 * wide, (wide, high)


@pytest.mark.parametrize("bloom", [0, 1])
def test_edges_are_smooth(sim, tmp_path, bloom):
    sim.cmd(f"SET bloom {bloom}")
    image = show(sim, tmp_path, [(0, 0, 80, "TERRESTRIAL", 250)], 100)
    inside = brightness(image.getpixel((640, 360)))
    values = [brightness(image.getpixel((x, y))) for x in range(440, 840, 7) for y in range(110, 610)]
    between = [v for v in values if 0.15 * inside < v < 0.85 * inside]
    assert len(between) > 40, "every edge pixel is either planet or space"


def test_trails_are_as_wide_at_every_zoom(sim, tmp_path):
    sim.batch(["SET gui 0", "SET gravity 0", "SET layer_trails 1"])
    body = sim.add(0, 0, 0, 1, 20)  # moves straight down the picture
    sim.play(300)
    y = sim.object(body)["y"]
    widths = []
    for width in 100, 1000, 10000:
        sim.cmd(f"CAM TO 0 {y - width * 0.01 - 8} {width} 0")
        image = picture(sim, tmp_path)
        row = [brightness(image.getpixel((640 + x, 360))) for x in range(-12, 13)]
        widths.append(sum(row) / 185)  # in pixels, for a line as bright as the end of a trail
    assert 1 < min(widths) and max(widths) < 1.4 * min(widths), widths


def cyan_pixels(sim, folder):
    """The trail of the selected body. Its other lines are darker or of another colour."""
    image = picture(sim, folder)
    return sum(g > 110 and b > 110 and g > 1.6 * r for r, g, b in image.crop((330, 60, 1200, 660)).getdata())


@pytest.mark.parametrize("trails", [0, 1])
def test_the_selected_body_has_one_trail(sim, tmp_path, trails):
    sim.cmd(f"SET layer_trails {trails}")
    first, second = sim.add(0, -150, 0.2, 0, 20), sim.add(0, 150, 0.2, 0, 20)
    sim.batch(["SET gravity 0", "SET layer_roche 0", "CAM TO 0 0 1000 0"])
    sim.flush()
    sim.select(first)
    assert cyan_pixels(sim, tmp_path) < 30
    sim.play(1000)
    drawn = cyan_pixels(sim, tmp_path)
    assert drawn > 200
    x, y = sim.world_to_window(150, -150)
    column = [picture(sim, tmp_path).getpixel((x, y + d)) for d in range(-10, 11)]
    assert 2 <= sum(brightness(p) > 40 for p in column) <= 5, "one line, not two beside each other"
    x, y = sim.world_to_window(150, 150)
    other = brightness(picture(sim, tmp_path).getpixel((x, y)))
    assert other > 60 if trails else other < 5, "other bodies have a trail only with the layer on"

    sim.select(second)
    assert cyan_pixels(sim, tmp_path) < 30, "a new selection starts a new trail"


def test_the_trail_of_the_selected_body_is_1200_updates_long(sim, tmp_path):
    body = sim.add(0, 0, 0.2, 0, 20)
    sim.batch(["SET gravity 0", "SET layer_roche 0"])
    sim.flush()
    sim.select(body)
    sim.play(2400)
    sim.cmd(f"CAM TO {sim.object(body)['x'] - 120} 0 1000 0")
    image = picture(sim, tmp_path)
    greens = [image.getpixel(sim.world_to_window(sim.object(body)["x"] - 0.2 * age, 0))[1] for age in (150, 600, 1050, 1300)]
    assert greens[0] > 150 and greens[0] > greens[1] + 40 > greens[2] + 80 and greens[3] < 5, greens


@pytest.mark.parametrize("end", ["RESET", "REMOVE", "LOAD", "close"])
def test_the_trail_goes_with_the_selection(sim, tmp_path, end):
    body = sim.add(0, 0, 0.2, 0, 20)
    sim.batch(["SET gravity 0", "SET layer_roche 0", "CAM TO 0 0 1000 0"])
    sim.flush()
    sim.cmd(f"DUMP {(tmp_path / 'start.json').as_posix()}")
    sim.select(body)
    sim.play(1000)
    assert cyan_pixels(sim, tmp_path) > 200
    if end == "close":
        sim.ui_close("object_info")
    elif end == "LOAD":
        sim.load(tmp_path / "start.json")
    else:
        sim.cmd(end if end == "RESET" else f"REMOVE {body}")
    sim.step(1)
    sim.cmd("CAM TO 0 0 1000 0")
    assert cyan_pixels(sim, tmp_path) < 30


def test_black_hole_bends_what_is_behind_it(sim, tmp_path):
    hole = (0, 0, 4000, "BLACKHOLE", 0)
    alone = show(sim, tmp_path, [hole], 200)
    radius = 640 * 17.8 / 100
    assert alone.getpixel((640, 360)) == (20, 20, 20)
    assert brightness(alone.getpixel((640 + round(radius * 1.02), 360))) > 200, "bright ring"
    assert brightness(alone.getpixel((640 + round(radius * 2.6), 360))) < 5, "nothing falls in: no disc"

    def middle(bodies):
        image = show(sim, tmp_path, bodies, 800)
        lit = [x for x in range(700, 1240) if brightness(image.getpixel((x, 360))) > 40]
        return sum(lit) / len(lit)
    for bloom in 0, 1:
        sim.cmd(f"SET bloom {bloom}")
        # A world beside the hole looks pushed outwards, one far away does not.
        near, far = (middle([hole, (x, 0, 20, "TERRESTRIAL", 250)]) - middle([(x, 0, 20, "TERRESTRIAL", 250)]) for x in (55, 250))
        assert near > 6 and abs(far) < 1, (near, far)


@pytest.mark.parametrize("layer", ["gravity", "temp", "habitability", "orbit", "roche"])
def test_black_hole_does_not_bend_measurements(tmp_path, layer):
    """They come out as without shaders, where nothing is bent; the world in front of them is still bent."""
    path = tmp_path / "hole.json"
    path.write_text(json.dumps({"particles": [], "bodies": [
        {"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 4000, "type": "BLACKHOLE", "temp": 0},
        {"id": 2, "x": -170, "y": 0, "xv": 0, "yv": 0.6 * math.sqrt(G * 4000 / 170), "mass": 10, "type": "ROCKY", "temp": 100},
        {"id": 3, "x": 0, "y": 700, "xv": 0, "yv": 0, "mass": 300, "type": "STAR", "temp": 14000, "fuel": 1e5},
        {"id": 4, "x": 55, "y": 0, "xv": 0, "yv": math.sqrt(G * 4000 / 55), "mass": 3, "type": "ROCKY", "temp": 100}]}))
    values = []
    for shaders in True, False:
        with Sim(shaders=shaders) as sim:
            sim.reset()
            sim.load(path)
            sim.batch(["SET bloom 0", "SET heat 0", "SET layer_roche 0", "CAM TO 0 0 500 0"])
            sim.step(1)
            sim.select(2)
            sim.cmd("SET gui 0")
            off = picture(sim, tmp_path, "off")
            sim.cmd(f"SET layer_{layer} 1")
            on = picture(sim, tmp_path, "on")
        # Where there was nothing before, so that only the layer is compared.
        values.append({p: on.getpixel(p) for x in range(440, 840) for y in range(160, 560)
                       if math.hypot(x - 640, y - 360) > 55 and sum(off.getpixel(p := (x, y))) == 0})
        world = [x for x in range(700, 840) if brightness(off.getpixel((x, 360))) > 25]
        values.append(sum(world) / len(world))
    bent, bent_world, straight, straight_world = values
    places = bent.keys() & straight.keys()
    assert len(places) > 50000 and bent_world > straight_world + 5
    assert sum(sum(straight[p]) > 30 for p in places) > 100, "the layer shows nothing here"
    # The edges of thin lines come out a little different without shaders.
    wrong = [p for p in places if max(abs(a - b) for a, b in zip(bent[p], straight[p])) > 2]
    assert len(wrong) < 0.005 * len(places), (len(wrong), wrong[:3])


def test_black_hole_has_a_disc_only_while_matter_falls_in(sim, tmp_path):
    speed = math.sqrt(G * 4000 / 60)

    def beside_the_hole(part):
        """Brightness there, with a ring of dust further out that has a part of the speed of a circle."""
        dust = [{"x": 60 * math.cos(a / 10), "y": 60 * math.sin(a / 10), "xv": -part * speed * math.sin(a / 10),
                 "yv": part * speed * math.cos(a / 10), "size": 2, "temp": 1500, "remove_at": 1e9, "ice": 0} for a in range(62)]
        path = tmp_path / "hole.json"
        path.write_text(json.dumps({"bodies": [{"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 4000, "type": "BLACKHOLE"}],
                                    "particles": dust}))
        sim.load(path)
        sim.batch(["SET gui 0", "CAM TO 0 0 400 0"])
        for _ in range(90):
            sim.cmd("PING")  # one frame each: the disc comes slowly
        return brightness(picture(sim, tmp_path).getpixel((640 + round(1.9 * 17.8 * 1280 / 400), 360)))
    falling, circling = beside_the_hole(0.2), beside_the_hole(1.0)
    assert falling > 40 and circling < 10, (falling, circling)


def test_star_death_leaves_no_haze(sim, tmp_path):
    path = tmp_path / "star.json"
    path.write_text(json.dumps({"bodies": [{"id": 1, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 1000, "type": "STAR",
                                            "temp": 15000, "fuel": 1}], "particles": []}))
    sim.load(path)
    sim.batch(["SET gui 0", "SET fuel_burn 50", "SET max_particles 0", "CAM TO 0 0 2500 0"])
    sim.step_until(lambda s: s.history("STAR_DEATH"), limit=500, chunk=1)
    middle, corner = [], []
    for _ in range(12):
        image = picture(sim, tmp_path)
        middle.append(max(brightness(image.getpixel((640 + x, 360))) for x in range(100, 600)))
        corner.append(brightness(image.getpixel((3, 3))))
        sim.step(15)
    assert max(middle) > 100, "nothing to see"
    assert max(corner[2:]) < 30, "a haze over the whole screen"


def test_effects_end_without_being_drawn(sim):
    """They must not pile up when STEP runs many updates between two pictures."""
    places = [(i * 200, j * 200) for i in range(20) for j in range(20)]
    sim.cmd("SET gravity 0")
    sim.cmd("SET max_particles 0")
    sim.batch([f"ADD {x + dx} {y} 0 0 {mass}" for x, y in places for dx, mass in ((0, 8), (3, 2))])
    sim.batch(["SET gui 0", "CAM TO 2000 2000 6000 0"])
    sim.step(1)
    assert len(sim.history("COLLISION")) == 400
    exploding = min(sim.metrics()["draw_ms"] for _ in range(9))
    sim.step(300)
    calm = min(sim.metrics()["draw_ms"] for _ in range(9))
    assert calm < 0.7 * exploding, (calm, exploding)


def test_without_shaders(tmp_path):
    with Sim(shaders=False) as sim:
        assert len(sim.errors()) == 1 and "shaders not available" in sim.errors()[0]
        sim.reset()
        world, sun = (0, 0, 250, "GASGIANT", 250), (-600, 0, 1500, "STAR", 4700)
        plain = show(sim, tmp_path, [world, sun], 340)
        left, right = brightness(plain.getpixel((600, 360))), brightness(plain.getpixel((680, 360)))
        assert left > 20 and abs(left - right) < 6
        for type, mass, temperature in (("STAR", 1500, 4700), ("BROWNDWARF", 500, 1060), ("WHITEDWARF", 900, 25000),
                                        ("NEUTRONSTAR", 1500, 5e5), ("ROCKY", 10, 1600)):
            image = show(sim, tmp_path, [(0, 0, mass, type, temperature)], 1280)
            assert brightness(image.getpixel((640, 360))) > 60, type


def test_unwritable_path_is_an_error(game):
    assert "ERR" in game.ask("SHOT Z:/no/such/folder/a.png")
