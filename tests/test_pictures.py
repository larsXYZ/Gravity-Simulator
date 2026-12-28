"""SHOT, and that the main things are drawn. Broad checks: looks are judged by eye."""
import colorsys
import json

import pytest

from sim import Sim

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
