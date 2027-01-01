"""SHOT, and that the main things are drawn. Broad checks: looks are judged by eye."""
import colorsys
import json
import math

import pytest

from sim import G, Sim, world_radius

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
        sim.reset(gui=0, heat=0, max_particles=0)  # only the shape
        hole = sim.add(0, 0, 0, 0, 4000, "BLACKHOLE")
        world = sim.add_orbiting(hole, 120, 40, angle=0.9)
        sim.step_until(lambda s: s.object(world)["x"] < s.object(hole)["x"], limit=300, chunk=1)  # above it; stretching takes time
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
    sim.batch(["SET gravity 0", "SET max_particles 0"])
    sim.batch([f"ADD {x + dx} {y} 0 0 {mass}" for x, y in places for dx, mass in ((0, 8), (3, 2))])
    sim.step(1)
    assert len(sim.history("COLLISION")) == 400
    assert sim.metrics()["effects"] >= 400
    for _ in range(20):
        sim.cmd("PING")  # one drawn frame each: they age by updates, not by pictures
    assert sim.metrics()["effects"] >= 400
    sim.step(300)  # in one go, nothing is drawn in between
    assert sim.metrics()["effects"] == 0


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


# --- What worlds look like ---

EARTH = "rock=60 iron=35 isotopes=0.2 n2=78 co2=5 o2=15 core=5000"


def world_picture(sim, folder, made, temperature, across=16, light=5800, star=False, bloom=0, mass=80, type="TERRESTRIAL", clouds=0):
    """One world in the middle, `across` radii in the width of the picture, evenly lit without a star.
    clouds: 0 to look at what is under them."""
    (folder / "scene.json").write_text(json.dumps({"particles": [], "bodies": [
        {"id": 7, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": mass, "type": type, "temp": temperature, "life_light": light}]
        + [{"id": 8, "x": -900, "y": 0, "xv": 0, "yv": 0, "mass": 1500, "type": "STAR", "temp": 5800, "fuel": 1e6}] * star}))
    sim.load(folder / "scene.json")
    sim.batch(["SET gui 0", "SET gravity 0", "SET heat 0", f"SET bloom {bloom}", f"SET clouds {clouds}", f"COMPOSE 7 {made}"])
    sim.cmd(f"CAM TO 0 0 {sim.object(7)['radius'] * across} 0")  # its size depends on what it is made of
    return picture(sim, folder)


def disc(image, across=16):
    """All pixels inside the world, as {(x, y) in radii: colour}."""
    r = image.width / across
    steps = range(-int(r), int(r) + 1)
    return {(x / r, y / r): image.getpixel((640 + x, 360 + y)) for x in steps for y in steps if x * x + y * y < (0.95 * r) ** 2}


def close(color, wanted, most=14):
    return all(abs(a - b) <= most for a, b in zip(color, wanted))


def share(pixels, wanted):
    return sum(close(p, wanted) for p in pixels) / len(pixels)


SEAS = [("water=5", 300, (44, 104, 178)), ("methane=5", 110, (52, 158, 152)), ("sulphur=20", 430, (226, 122, 30))]


@pytest.mark.parametrize("ingredient,temperature,color", SEAS)
def test_seas_have_the_colour_of_what_they_are(sim, tmp_path, ingredient, temperature, color):
    name, most = ingredient.split("=")
    found = []
    for part in 0, 0.1, 0.4, 1:
        image = world_picture(sim, tmp_path, f"{EARTH} {name}={part * float(most)}", temperature)
        found.append(share(disc(image).values(), color))
    assert found[0] == 0 and found[1] > 0.02 and found == sorted(found) and found[3] > 0.5, found


def test_seas_dry_up_without_jumps(sim, tmp_path):
    before = None
    for water in [4 * 0.8 ** i for i in range(20)]:
        now = disc(world_picture(sim, tmp_path, f"{EARTH} water={water}", 310))
        blue = {p for p, c in now.items() if close(c, (44, 104, 178))}
        if before is not None:
            assert not blue - before, "the sea only draws back"
            assert len(before - blue) < 0.12 * len(now), water
        before = blue


SAND = (209, 181, 134)


def test_a_boiled_sea_leaves_sand_in_its_shape(sim, tmp_path):
    before = disc(world_picture(sim, tmp_path, f"{EARTH} water=4", 310, mass=7.2))
    blue = {p for p, c in before.items() if close(c, (44, 104, 178))}
    assert share(before.values(), SAND) == 0 and 0.4 < len(blue) / len(before) < 0.8
    sim.step(1)
    star = sim.add(-1000, 0, 0, 0, 1750, "STAR")
    sim.batch(["SET heat 1", "SET timestep 10"])
    sim.step_until(lambda s: s.object(7)["sea"]["vapour"] == 1, 3000, 20)
    sim.cmd("SET heat 0")
    sim.cmd(f"REMOVE {star}")
    sim.step(1)
    assert sim.object(7)["temp"] < 450
    dry = disc(picture(sim, tmp_path))
    sand = {p for p, c in dry.items() if close(c, SAND)}
    assert len(sand ^ blue) < 0.03 * len(dry), (len(sand), len(blue), len(sand ^ blue))
    # Small, it has its average colour.
    sim.cmd(f"CAM TO 0 0 {sim.object(7)['radius'] * 640} 0")
    mean = [sum(channel) / len(channel) for channel in zip(*dry.values())]
    assert close(picture(sim, tmp_path).getpixel((640, 360)), mean, 12)


def test_sea_floor_lies_between_ground_and_sea(sim, tmp_path):
    def look(made, temperature, floor):
        world_picture(sim, tmp_path, f"{EARTH} {made}", temperature)
        sim.cmd(f"DUMP {(tmp_path / 'floor.json').as_posix()}")
        save = json.loads((tmp_path / "floor.json").read_text(encoding="utf8"))
        save["bodies"][0]["sea_floor"] = floor
        (tmp_path / "floor.json").write_text(json.dumps(save), encoding="utf8")
        sim.load(tmp_path / "floor.json")
        sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 16} 0"])
        return disc(picture(sim, tmp_path))

    def places(pixels, color):
        return {p for p, c in pixels.items() if close(c, color)}

    green, blue = (52, 150, 62), (44, 104, 178)
    before = places(look("water=1 life_land=2", 310, 0), green)
    for floor in 0.8, 0.6, 0.4:  # life moves in from the old shore
        pixels = look("water=1 life_land=2", 310, floor)
        land, sand, sea = (places(pixels, c) for c in (green, SAND, blue))
        assert land < before and sand and len(sea) > 0.1 * len(pixels)
        assert abs((len(sand) + len(sea)) / len(pixels) - floor) < 0.06, floor
        if floor < 0.8:
            assert land > smaller
        smaller = land
    # A sea that has moved a little shows none
    level = sim.object(7)["sea"]["cover"]
    assert not places(look("water=1 life_land=2", 310, level + 0.025), SAND)
    # Ice lies over it, and a hot world glows as before
    warm, cold = (look("water=4", t, 0.9) for t in (310, 245))
    assert len(places(cold, SAND)) < 0.1 * len(places(warm, SAND))
    assert not places(look("", 1200, 0.9), SAND)


def test_sea_floor_is_of_what_the_world_is_made_of(sim, tmp_path):
    def apart(a, b):
        return sum(abs(x - y) for x, y in zip(a, b))

    life = (120, 48, 150), (150, 150, 20), (52, 150, 62), (250, 52, 65)
    floors = {}
    for made in ("rock=65 iron=30", "rock=30 iron=70", "rock=35 iron=15 carbon=40", "carbon=85 rock=10", "rock=35 iron=25 gold=40",
                 "rock=65 iron=25 gold=10", "rock=40 iron=20 gems=40", "rock=65 iron=25 gems=8"):
        world_picture(sim, tmp_path, f"{made} water=1 n2=78", 310)
        sim.cmd(f"DUMP {(tmp_path / 'floor.json').as_posix()}")
        colors = []
        for floor in 1, 0:
            save = json.loads((tmp_path / "floor.json").read_text(encoding="utf8"))
            save["bodies"][0]["sea_floor"] = floor
            (tmp_path / "made.json").write_text(json.dumps(save), encoding="utf8")
            sim.load(tmp_path / "made.json")
            sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 16} 0"])
            pixels = list(disc(picture(sim, tmp_path)).values())
            land = [p for p in pixels if not close(p, (44, 104, 178), 30)]
            colors.append(max(set(land), key=land.count))
        floors[made], ground = colors
        assert apart(floors[made], ground) > 55, (made, floors[made], ground)
        assert min(apart(floors[made], c) for c in life) > 45, (made, floors[made])
    rock, iron, carbon, diamond, gold, _, ruby, _ = floors.values()
    assert close(rock, SAND)
    assert all(apart(c, SAND) > 60 for c in (iron, carbon, diamond, gold, ruby)), floors
    assert gold[0] > gold[2] + 60 and ruby[0] > max(ruby[1:]) + 50 and max(carbon) - min(carbon) < 25, floors


def test_ice_comes_from_the_poles(sim, tmp_path):
    def pale(c):
        return min(c) > 165 and c[2] >= c[0]
    parts = []
    for temperature in 320, 300, 285, 270, 262, 250:
        image = world_picture(sim, tmp_path, f"{EARTH} water=4", temperature)
        pixels = disc(image)
        ice = [p for p in pixels if pale(pixels[p])]
        parts.append(len(ice) / len(pixels))
        if temperature == 285:
            assert pale(image.getpixel((640, 360 - 72))) and not pale(image.getpixel((640, 360 + 16)))
    assert parts[0] == 0 and parts == sorted(parts) and 0.02 < parts[2] < 0.4 and parts[-1] > 0.95, parts


def test_life_colours_the_land_by_its_light(sim, tmp_path):
    # by the light of the star; at 2800 K purple has already a sixth of the olive of the next warmer stars in it
    colors = {0: (180, 190, 160), 2800: (125, 65, 128), 3150: (150, 150, 20), 5800: (52, 150, 62), 9000: (250, 52, 65)}
    for light, color in colors.items():
        land = [share(disc(world_picture(sim, tmp_path, f"{EARTH} water=3 life_land={life}", 295, light=light)).values(), color)
                for life in (0, 2)]
        assert land[0] < 0.01 and land[1] > 0.2, (light, land)


def test_other_forms_of_life_have_their_own_colour(sim, tmp_path):
    """Whatever the light, also on ground of ice, and with the city lights on it."""
    worlds = {"methane": ("rock=47 iron=8 water=35 carbon=4 methane=6 n2=100", 104, (240, 140, 50)),
              "sulphur": ("rock=65 iron=25 sulphur=9 n2=4", 450, (235, 100, 175)), "exotic": ("rock=35 iron=25 gold=40", 280, (20, 195, 170))}
    for form, (made, temp, color) in worlds.items():
        for light in 2000, 9000:
            land = [share(disc(world_picture(sim, tmp_path, f"{made} life_land={life} life_form={form}", temp, light=light)).values(), color)
                    for life in (0, 2)]
            assert land[0] < 0.01 and land[1] > 0.15, (form, light, land)


def test_air_is_a_ring_in_the_colour_of_its_gases(sim, tmp_path):
    def ring(air, mass=80, type="TERRESTRIAL"):
        image = world_picture(sim, tmp_path, f"rock=70 iron=30 {air}", 290, mass=mass, type=type)
        return [c for x in range(640 + 82, 760) if brightness(c := image.getpixel((x, 360))) > 5]
    assert not ring("n2=0")
    thin, thick = ring("n2=20"), ring("n2=200")
    assert 1 <= len(thin) < len(thick) < 12, (len(thin), len(thick))
    assert thick[2][2] > thick[2][0] + 20, "nitrogen is blue"
    methane = ring("n2=100 ch4=30")[2]
    assert methane[0] > methane[2] + 20, "methane is orange"
    assert ring("n2=100", mass=10, type="ROCKY"), "also around rocky worlds"


def test_seas_stay_where_they_are(sim, tmp_path):
    """Nothing turns, not even with the light; a save file brings the same world back."""
    before = world_picture(sim, tmp_path, f"{EARTH} water=3", 290)
    sim.batch(["TIMESTEP 1", "SET fuel_burn 0"])
    sim.step(50)
    after = picture(sim, tmp_path)
    assert sum(not close(a, b, 3) for a, b in zip(before.getdata(), after.getdata())) < 40
    sim.cmd(f"DUMP {(tmp_path / 'saved.json').as_posix()}")
    sim.load(tmp_path / "saved.json")
    radius = sim.object(7)["radius"]
    sim.batch(["SET gui 0", f"CAM TO 0 0 {radius * 16} 0"])
    loaded = picture(sim, tmp_path)
    assert sum(not close(a, b, 3) for a, b in zip(after.getdata(), loaded.getdata())) < 40


@pytest.mark.parametrize("clouds", [0, 1])
@pytest.mark.parametrize("shaders", [True, False])
def test_small_worlds_have_their_average_colour(tmp_path, shaders, clouds):
    with Sim() as sim:
        sim.reset()
        mean = [sum(channel) / len(channel) for channel in zip(*disc(world_picture(sim, tmp_path, f"{EARTH} water=3", 285, clouds=clouds)).values())]
    with Sim(shaders=shaders) as sim:
        sim.reset()
        for across in (300, 640) if shaders else (16, 300, 640):  # 2 and 4 pixels in radius
            color = world_picture(sim, tmp_path, f"{EARTH} water=3", 285, across, clouds=clouds).getpixel((640, 360))
            # What is seen of the clouds changes a little as they drift
            assert close(color, mean, 20 if clouds else 12), (across, color, mean)


# --- Clouds ---

CLOUDY = f"{EARTH} water=5"


def cloudy(sim, folder, made, temperature, **more):
    """The places where clouds change the picture, {place in radii: colour}, and how many pixels the world has."""
    bare = disc(world_picture(sim, folder, made, temperature, **more))
    sim.cmd("SET clouds 1")
    seen = disc(picture(sim, folder))
    return {p: c for p, c in seen.items() if not close(c, bare[p], 6)}, len(bare)


def test_clouds_cover_as_much_as_there_are(sim, tmp_path):
    """Over a whole turn around the pole."""
    for made, temperature, color in ((f"{EARTH} water=60", 310, (165, 178, 194)), ("rock=68 iron=32 n2=15 co2=374", 560, (195, 165, 130))):
        shares = []
        world_picture(sim, tmp_path, made, temperature)
        sim.cmd(f"DUMP {(tmp_path / 'clouds.json').as_posix()}")
        save = json.loads((tmp_path / "clouds.json").read_text(encoding="utf8"))
        for turn in range(8):
            save["bodies"][0]["age"] = turn * 126000 / 8
            (tmp_path / "clouds.json").write_text(json.dumps(save), encoding="utf8")
            sim.load(tmp_path / "clouds.json")
            sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 16} 0"])
            seen = []
            for shown in 0, 1:
                sim.cmd(f"SET clouds {shown}")
                seen.append(disc(picture(sim, tmp_path)))
            clouds = [c for p, c in seen[1].items() if not close(c, seen[0][p], 6)]
            assert share(clouds, color) > 0.7, (made, max(set(clouds), key=clouds.count))
            shares.append(len(clouds) / len(seen[0]))
        wanted = sim.object(7)["clouds"]
        assert 0.3 < wanted < 0.8 and abs(sum(shares) / 8 - wanted) < 0.05, (made, wanted, shares)
        assert max(shares) - min(shares) < 0.35, shares


def test_no_clouds_where_there_can_be_none(sim, tmp_path):
    for made, temperature, more in (("rock=70 iron=30 n2=0", 280, {}), (CLOUDY, 200, {}), ("Lava world", 1900, {}), ("Desert world", 290, {}),
                                    (CLOUDY + " n2=1 co2=0 o2=0", 255, {}), ("rock=50 water=50 n2=80", 300, {"mass": 4, "type": "ROCKY"}),
                                    ("Neptune-like", 300, {"mass": 150, "type": "GASGIANT"}), ("Gas dwarf", 300, {"mass": 30})):
        found, _ = cloudy(sim, tmp_path, made, temperature, **more)
        assert not found, (made, temperature, len(found), sim.object(7)["clouds"])


def test_clouds_change_without_jumps(sim, tmp_path):
    """A boiling sea fills the sky, and the patches only grow or shrink where they are."""
    before, shares = None, []
    for temperature in range(310, 440, 5):
        found, pixels = cloudy(sim, tmp_path, CLOUDY, temperature)
        now = set(found)
        if before is not None:
            assert len(before - now) < 0.02 * pixels and len(now - before) < 0.16 * pixels, temperature
        before = now
        shares.append(len(now) / pixels)
    assert shares[0] < 0.55 and shares[-1] > 0.6, shares


def struck(sim, folder, mass, timestep=5):
    """A world with sea, ice and clouds just after an asteroid hit it from the left, not so hot that it glows. Returns the picture of the last update before it."""
    (folder / "strike.json").write_text(json.dumps({"particles": [], "bodies": [
        {"id": 7, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": 55, "type": "TERRESTRIAL", "temp": 297, "age": 47250},
        {"id": 9, "x": -60, "y": 2, "xv": 1, "yv": 0, "mass": mass, "type": "ROCKY", "temp": 200}]}))
    sim.load(folder / "strike.json")
    sim.batch(["SET gui 0", "SET bloom 0", "SET clouds 1", "SET heat 0", f"SET timestep {timestep}",
               "COMPOSE 7 rock=50 iron=10 gems=11 water=1.7 n2=78 co2=25 core=4000"])
    before = None
    for _ in range(400):
        before = far_side(sim, folder)
        sim.step(1)
        if sim.history("COLLISION"):
            return before
    raise AssertionError("no impact")


def far_side(sim, folder, body=7):
    """The half of the world away from the impact and its dust."""
    o = sim.object(body)
    sim.cmd(f"CAM TO {o['x']} {o['y']} {o['radius'] * 8} 0")
    return {p: c for p, c in disc(picture(sim, folder), 8).items() if p[0] > 0}


def changed(a, b):
    both = a.keys() & b.keys()  # the impact changes the radius a little
    return sum(not close(a[p], b[p], 10) for p in both) / len(both)


def reloaded(sim, folder, body=7):
    sim.cmd(f"DUMP {(folder / 'struck.json').as_posix()}")
    sim.load(folder / "struck.json")
    sim.cmd("SET gui 0")
    return far_side(sim, folder, body)


@pytest.mark.parametrize("mass, vapour", [(0.005, 0), (0.015, 0.95)])
def test_an_impact_changes_sky_and_sea_softly(sim, tmp_path, mass, vapour):
    """It heats the world in one update: ice melts, the sea boils, clouds grow. The picture takes one to two seconds."""
    first = before = struck(sim, tmp_path, mass)
    assert sim.object(7)["sea"]["vapour"] >= vapour and sim.object(7)["sea"]["frozen"] == 0
    steps = []
    for _ in range(40):
        now = far_side(sim, tmp_path)
        steps.append(changed(before, now))
        before = now
        sim.step(1)
    assert max(steps) < 0.07, steps
    sim.step(200)
    last = far_side(sim, tmp_path)
    assert changed(first, last) > 0.08, "the sea and the sky have changed"
    assert changed(last, reloaded(sim, tmp_path)) < 0.02, "by now it is as it should be"


def test_what_an_impact_changes_is_seen_at_once_after_loading(sim, tmp_path):
    before = struck(sim, tmp_path, 0.015)
    now = far_side(sim, tmp_path)
    assert changed(now, far_side(sim, tmp_path)) == 0, "paused"
    assert changed(before, now) < 0.07 and changed(before, reloaded(sim, tmp_path)) > 0.1
    settled = far_side(sim, tmp_path)
    sim.step(1)
    assert changed(settled, far_side(sim, tmp_path)) < 0.02, "and stays so"


def test_sky_and_sea_take_the_same_time_at_any_timestep(sim, tmp_path):
    seen = []
    for timestep, updates in (2, 60), (10, 12):
        struck(sim, tmp_path, 0.015, timestep)
        sim.step(updates)
        seen.append(far_side(sim, tmp_path))
    assert changed(*seen) < 0.05


def test_ground_that_glows_shows_no_old_sea_or_sky(sim, tmp_path):
    """Tides heat a world until it glows within a few updates: what is seen of sea and clouds keeps up."""
    (tmp_path / "tides.json").write_text(json.dumps({"particles": [], "bodies": [
        {"id": 7, "x": 0, "y": 0, "xv": 0, "yv": -0.02749, "mass": 355, "type": "GASGIANT", "temp": 260},
        {"id": 9, "x": 65.12, "y": 0, "xv": 0, "yv": 0.17744, "mass": 55, "type": "TERRESTRIAL", "temp": 297, "age": 47250}]}))
    sim.load(tmp_path / "tides.json")
    sim.batch(["SET gui 0", "SET bloom 0", "SET clouds 1", "SET timestep 5", "COMPOSE 9 rock=61 iron=10 water=1.7 n2=78 co2=25 core=4000"])
    sim.step_until(lambda s: s.object(9)["temp"] > 1100, 20, chunk=1)
    sim.step(4)
    seen = far_side(sim, tmp_path, 9)
    assert changed(seen, reloaded(sim, tmp_path, 9)) < 0.03


def test_clouds_drift_and_come_back_from_a_file(sim, tmp_path):
    def shot():
        return disc(picture(sim, tmp_path))

    def apart(a, b):
        return sum(not close(a[p], b[p], 6) for p in a) / len(a)
    first = disc(world_picture(sim, tmp_path, CLOUDY, 310, clouds=1))
    sim.cmd("SET timestep 10")
    assert apart(first, shot()) == 0, "they stand still in pause"
    sim.step(60)
    assert 0 < apart(first, shot()) < 0.12, "one second"
    sim.step(6300 - 60)
    half = shot()
    assert apart(first, half) > 0.2
    sim.cmd(f"DUMP {(tmp_path / 'saved.json').as_posix()}")
    sim.load(tmp_path / "saved.json")
    sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 16} 0"])
    assert apart(half, shot()) < 0.01
    sim.batch(["SET heat 0", "SET timestep 10"])
    sim.step(6300)
    assert apart(first, shot()) < 0.02, "once around in 3.5 minutes"


def test_city_lights_shine_through_clouds(sim, tmp_path):
    lights(sim, tmp_path, 5)
    seen = []
    for clouds in 0, 1:
        sim.cmd(f"SET clouds {clouds}")
        seen.append(disc(picture(sim, tmp_path), 5))
    bare, clouded = ({p for p, c in found.items() if close(c, (255, 222, 168), 12)} for found in seen)
    assert len(bare) > 200 and len(bare & clouded) > 0.97 * len(bare)


def test_torn_and_lumpy_worlds_with_clouds(sim, tmp_path):
    """Clouds stretch with their world, and are only a look."""
    world_picture(sim, tmp_path, CLOUDY, 310, clouds=1)
    sim.cmd(f"DUMP {(tmp_path / 'long.json').as_posix()}")
    save = json.loads((tmp_path / "long.json").read_text(encoding="utf8"))
    save["bodies"][0].update(tidal_stretch=0.4, tidal_angle=0)
    (tmp_path / "long.json").write_text(json.dumps(save), encoding="utf8")
    sim.load(tmp_path / "long.json")
    radius = sim.object(7)["radius"]
    sim.batch(["SET gui 0", f"CAM TO 0 0 {radius * 16} 0"])
    image = picture(sim, tmp_path)
    tip = [image.getpixel((640 + dx, 360)) for dx in range(-108, 109)]
    assert all(brightness(c) > 20 for c in tip) and image.getpixel((640, 360 - 78)) != image.getpixel((640, 360))


def test_only_hot_worlds_glow(sim, tmp_path):
    for made, temperature in ("Ice world", 150), ("Diamond world", 300), ("Gold world", 300), ("Sulphur world", 300), ("Ocean world", 300), ("Ocean world", 450):
        image = world_picture(sim, tmp_path, f"{made}", temperature, bloom=1, clouds=1)
        assert brightness(image.getpixel((640 + 100, 360))) < 12, made
    assert brightness(world_picture(sim, tmp_path, "Lava world", 1900, bloom=1).getpixel((640 + 88, 360))) > 15


def lights(sim, folder, water, temperature=290):
    """The places of the city lights of a civilization, in radii, and the pixels of the same world without people."""
    seen = []
    for people in False, True:
        made = f"{EARTH} water={water} life_land=2.9"
        world_picture(sim, folder, made, temperature)
        if people:
            sim.cmd(f"DUMP {(folder / 'people.json').as_posix()}")
            save = json.loads((folder / "people.json").read_text(encoding="utf8"))
            save["bodies"][0].update(life_level=5, civ_name="Testers", life_biomass=80000)
            (folder / "people.json").write_text(json.dumps(save), encoding="utf8")
            sim.load(folder / "people.json")
        sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 5} 0"])
        seen.append(disc(picture(sim, folder), 5))
    bare, lit = seen
    return {p for p, c in lit.items() if close(c, (255, 222, 168), 40)}, bare


def test_cities_are_on_land(sim, tmp_path):
    before = None
    for water in 3, 3.1, 5, 7:
        found, bare = lights(sim, tmp_path, water)
        land = {p for p, c in bare.items() if c[1] > c[2] + 20}
        assert len(found) > 300 and 0.1 < len(land) / len(bare) < 0.7, (water, len(found), len(land) / len(bare))
        assert len(found & land) > 0.93 * len(found), (water, len(found & land) / len(found))
        if water == 3.1:  # the sea has hardly risen
            assert len(found & before) > 0.9 * len(found)
        before = found
    # Without land they are where they always were
    assert len(lights(sim, tmp_path, 60)[0]) > 300
    assert len(lights(sim, tmp_path, 5, 235)[0]) > 300


def test_cities_may_stand_on_sea_floor(sim, tmp_path):
    lights(sim, tmp_path, 1)
    save = json.loads((tmp_path / "people.json").read_text(encoding="utf8"))
    save["bodies"][0]["sea_floor"] = 0.9
    (tmp_path / "people.json").write_text(json.dumps(save), encoding="utf8")
    sim.load(tmp_path / "people.json")
    sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 5} 0"])
    lit = disc(picture(sim, tmp_path), 5)
    spots = [p for p, c in lit.items() if close(c, (255, 222, 168), 20)]
    beside = [lit.get((x + dx / 256, y)) for x, y in spots for dx in (-12, 12)]
    assert len(spots) > 100 and sum(c is not None and close(c, SAND, 20) for c in beside) > 50


def people_picture(sim, folder, water, level):
    """The pixels of a world with a civilization of this level, {place in radii: colour}."""
    world_picture(sim, folder, f"{EARTH} water={water} life_land=2.9", 290)
    sim.cmd(f"DUMP {(folder / 'people.json').as_posix()}")
    save = json.loads((folder / "people.json").read_text(encoding="utf8"))
    save["bodies"][0].update(life_level=level, civ_name="Testers", life_biomass=80000)
    (folder / "people.json").write_text(json.dumps(save), encoding="utf8")
    sim.load(folder / "people.json")
    sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 5} 0"])
    return disc(picture(sim, folder), 5)


def test_industry_is_on_land(sim, tmp_path):
    def industry(bare, lit):
        """Whether the pixel is one of the see-through grey squares over the bare one."""
        alphas = [(l - b) / (g - b) for b, l, g in zip(bare, lit, (138, 140, 146)) if abs(g - b) > 15]
        return len(alphas) > 1 and 0.33 < min(alphas) and max(alphas) < 0.58 and max(alphas) - min(alphas) < 0.09

    for water in 4, 4.5:
        bare = people_picture(sim, tmp_path, water, 4)  # tribes have lights and no industry
        lit = people_picture(sim, tmp_path, water, 6)
        squares = [p for p in bare if industry(bare[p], lit[p])]
        wet = [p for p in squares if not bare[p][1] > bare[p][2] + 20]
        assert len(squares) > 3000 and len(wet) < 0.005 * len(squares), (water, len(wet), len(squares))


def test_people_are_on_land_however_little_there_is(sim, tmp_path):
    """Of tribes, larger civilizations and new colonies, on worlds that are nearly all sea."""
    for water in 9, 12, 14:
        bare = people_picture(sim, tmp_path, water, 3)
        land = [p for p, c in bare.items() if c[1] > c[2] + 20]
        assert 0.001 < len(land) / len(bare) < 0.2, (water, len(land) / len(bare))
        for level in 4, 5, 7:
            lit = people_picture(sim, tmp_path, water, level)
            built = [p for p, c in list(bare.items())[::7] if close(c, (44, 104, 178)) and not close(lit[p], c)]
            far = [p for p in built if min(math.hypot(p[0] - x, p[1] - y) for x, y in land[::5]) > 0.12]  # squares reach over the shore
            assert not far, (water, level, len(far), len(built))


def test_people_on_a_frozen_world_are_where_its_land_is(sim, tmp_path):
    """So that they do not move when it thaws."""
    land = {p for p, c in people_picture(sim, tmp_path, 5, 3).items() if c[1] > c[2] + 20}
    found, bare = lights(sim, tmp_path, 5, 235)
    assert len(found) > 300 and not any(c[1] > c[2] + 20 for c in bare.values()), "all is under ice"
    assert len(found & land) > 0.93 * len(found)


def colony_picture(sim, folder, mass):
    """What people built around a world of this mass: pixels of the picture 6 radii high, {place in radii: colour}."""
    save = {"particles": [], "bodies": [{"id": 7, "x": 0, "y": 0, "xv": 0, "yv": 0, "mass": mass, "type": "ROCKY", "temp": 60,
                                         "life_level": 6, "civ_name": "Testers", "life_biomass": 1000}]}
    (folder / "colony.json").write_text(json.dumps(save), encoding="utf8")
    sim.load(folder / "colony.json")
    radius = sim.object(7)["radius"]
    sim.batch(["SET gui 0", "SET gravity 0", "SET heat 0", "SET bloom 0", "COMPOSE 7 rock=100", f"CAM TO 0 0 {radius * 6 * 1280 / 720} 0"])
    image = picture(sim, folder)
    pixels = {((x - 640) / 120, (y - 360) / 120): image.getpixel((x, y)) for x in range(280, 1000) for y in range(720)}
    return radius, {p: c for p, c in pixels.items() if sum(c) > 30}


def test_what_people_build_on_an_asteroid_is_smaller_than_it(sim, tmp_path):
    for mass in 0.003, 0.009, 0.125:
        radius, seen = colony_picture(sim, tmp_path, mass)
        outside = [p for p in seen if math.hypot(*p) > 1.32]  # further than the highest lump
        assert outside, "the station"
        some = outside[::len(outside) // 300 + 1]
        size = max(math.dist(a, b) for a in some for b in some)
        assert 0.2 < size < 1.6, (radius, size)
        # Nothing but the station is beside the body
        assert all(math.dist(p, outside[0]) < 1.6 for p in outside), radius


def test_hidden_interface_has_no_line_to_object_info(sim, tmp_path):
    def cyan():
        return sum(g > r + 30 and b > r + 30 for r, g, b in picture(sim, tmp_path).getdata())

    star = sim.add(0, 0, 0, 0, 1000, "STAR")
    planet = sim.add_orbiting(star, 200, 20)
    sim.cmd("CAM TO 0 0 1280 0")
    sim.select(planet)
    assert cyan() > 100
    sim.cmd("SET gui 0")
    assert cyan() == 0


# --- Asteroids are lumpy ---

LIVING = "rock=95 iron=5 life_ground=1"


def outline(image):
    """How far the edge of the body in the middle is, in 72 directions, in pixels."""
    def out(angle):
        x, y = math.cos(angle), math.sin(angle)
        return next(r for r in range(20, 350) if brightness(image.getpixel((round(640 + r * x), round(360 + r * y)))) < 45)
    return [out(math.radians(5 * i)) for i in range(72)]


def test_light_bodies_are_lumpy_and_planets_round(sim, tmp_path):
    uneven = []
    for mass in 0.005, 0.3, 1, 3, 4.9, 5, 10:
        edge = outline(world_picture(sim, tmp_path, "Asteroid", 250, across=8, mass=mass, type="ROCKY"))
        assert abs(math.sqrt(sum(r * r for r in edge) / 72) - 160) < 3, "the area is that of the circle"
        assert max(abs(a - b) for a, b in zip(edge, edge[1:] + edge[:1])) < 20, "no spikes"
        uneven.append(max(edge) / min(edge))
    dot, small, one, three, last, world, heavier = uneven
    assert dot > 1.2 and abs(dot - small) < 0.02 and small >= one > 1.15, uneven
    assert one - 0.05 > three > last + 0.03, uneven
    assert abs(last - world) < 0.01 and world == heavier < 1.02, "no jump at the limit, and round from there on"


def test_an_asteroid_keeps_its_shape_and_turns_slowly(sim, tmp_path):
    before = outline(world_picture(sim, tmp_path, "Asteroid", 250, across=8, mass=0.005, type="ROCKY"))
    sim.cmd("TIMESTEP 10")
    sim.step(1200)  # 20 seconds
    after = outline(picture(sim, tmp_path))
    turned = {i: max(abs(a - b) for a, b in zip(before, after[i:] + after[:i])) for i in range(72)}
    best = min(turned, key=turned.get)
    assert turned[best] < 8 and turned[0] > 15 and 6 <= min(best, 72 - best) <= 26, (best, turned)
    sim.cmd(f"DUMP {(tmp_path / 'saved.json').as_posix()}")
    sim.reset()
    sim.load(tmp_path / "saved.json")
    sim.batch(["SET gui 0", f"CAM TO 0 0 {sim.object(7)['radius'] * 8} 0"])
    assert max(abs(a - b) for a, b in zip(outline(picture(sim, tmp_path)), after)) <= 2


def test_a_far_asteroid_is_a_round_dot(sim, tmp_path):
    def dot(mass, across):
        image = world_picture(sim, tmp_path, "rock=100", 250, across=across, mass=mass, type="ROCKY")
        return [brightness(image.getpixel((640 + x, 360 + y))) for x in range(-12, 12) for y in range(-12, 12)]
    def difference(across):
        return max(abs(a - b) for a, b in zip(dot(0.005, across), dot(5, across)))
    assert difference(660) < 8 and max(dot(0.005, 660)) > 50  # just under 2 pixels in radius
    assert difference(160) > 40  # 8 pixels


def specks(sim, folder, made, mass=0.005, across=8, temperature=250, **more):
    """How many pixels life in the ground changes, and by how much at most."""
    bare, living = (world_picture(sim, folder, f"{made} {life}", temperature, across=across, mass=mass, type="ROCKY", **more)
                    for life in ("life_ground=0", "life_ground=1"))
    changes = [[b - a for a, b in zip(p, q)] for p, q in zip(bare.getdata(), living.getdata()) if not close(p, q, 4)]
    return len(changes), max((max(map(abs, c)) for c in changes), default=0), changes


def test_specks_only_on_asteroids_with_life(sim, tmp_path):
    whole = math.pi * 160 ** 2
    for made in "rock=95 iron=5", "carbon=50 rock=50":
        count, most, changes = specks(sim, tmp_path, made)
        assert 0.005 * whole < count < 0.08 * whole, made
        assert 8 < most < 60, "a tint, not a bright dot"
        assert all(g > r and g > b for r, g, b in changes), "in the colour of life by this light"
    assert specks(sim, tmp_path, "rock=95 iron=5", mass=5)[0] == 0, "not on worlds"
    assert specks(sim, tmp_path, "rock=95 iron=5", across=320)[0] == 0, "too small to see"
    assert not all(g > r for r, g, b in specks(sim, tmp_path, "rock=95 iron=5", light=2000)[2])


def test_no_specks_under_ice(sim, tmp_path):
    assert specks(sim, tmp_path, "water=70 rock=30", temperature=150)[0] == 0
    assert specks(sim, tmp_path, "water=70 rock=30", mass=0.005, temperature=60)[0] == 0


def test_asteroids_have_a_night_side(sim, tmp_path):
    image = world_picture(sim, tmp_path, LIVING, 250, across=8, mass=0.005, type="ROCKY", star=True)
    day, night = brightness(image.getpixel((640 - 90, 360))), brightness(image.getpixel((640 + 90, 360)))
    assert day > 2 * night > 10


def test_shape_is_only_a_look(sim):
    """Asteroids collide as circles, whether they are seen from close by or not."""
    def run(width):
        sim.reset(gravity=0)
        ids = [sim.add(x, 0.05 * x, -0.0005 * x, 0, 0.005, "ROCKY") for x in (-2, 2)]
        sim.batch(["PING", "PING", f"CAM TO 0 0 {width} 0"])
        rock = sim.object(ids[0])
        assert rock["radius"] == pytest.approx(world_radius(rock), rel=1e-4)
        steps = 0
        while sim.cmd("COUNT") == "2" and steps < 4000:
            sim.play(20, 20)
            steps += 20
        return steps
    assert 0 < run(8) == run(8000) < 4000


def test_an_asteroid_without_shaders_is_a_disc(tmp_path):
    with Sim(shaders=False) as sim:
        sim.reset()
        edge = outline(world_picture(sim, tmp_path, LIVING, 250, across=8, mass=0.005, type="ROCKY"))
        assert max(edge) - min(edge) <= 3
        assert not any("body.frag" in e for e in sim.errors())


def test_bands_of_a_giant_run_across_it(sim, tmp_path):
    """Seen from the side, not as rings around the middle, which would look the same after a quarter turn."""
    sim.reset()
    giant = sim.add(0, 0, 0, 0, 300, "GASGIANT")
    sim.batch(["SET gui 0", "SET bloom 0", "SET heat 0"])
    sim.step(1)
    sim.cmd(f"CAM TO 0 0 {sim.object(giant)['radius'] * 5} 0")
    image = picture(sim, tmp_path).convert("RGB")
    x, y = image.width // 2, image.height // 2
    reach = image.width // 7
    spots = [(i, j) for i in range(-reach, reach, 3) for j in range(-reach, reach, 3) if i * i + j * j < reach * reach]
    turned = sum(image.getpixel((x + i, y + j)) != image.getpixel((x - j, y + i)) for i, j in spots) / len(spots)
    assert turned > 0.3, turned
