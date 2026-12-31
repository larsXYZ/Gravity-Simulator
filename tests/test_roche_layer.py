"""The Roche limit layer: the danger area ends where shedding and breakup really start, and when it is drawn."""
import math

import pytest

from sim import Sim

Image = pytest.importorskip("PIL.Image")
ImageChops = pytest.importorskip("PIL.ImageChops")


@pytest.fixture
def scene(sim):
    yield sim
    sim.cmd("SET gui 1")
    for panel in ("options", "object_info"):
        if panel in sim.ui():
            sim.ui_close(panel)


def show(sim, heavy, selected, width=640):
    sim.batch(["SET layer_roche 1", f"CAM TO 0 0 {width} 0"])
    sim.flush()
    sim.select(selected)


def picture(sim, tmp_path):
    sim.batch(["SET gui 0", "SET bloom 0"])
    sim.flush()
    image = Image.open(sim.shot(tmp_path / "shot.png")).convert("RGB")
    sim.batch(["SET gui 1", "SET bloom 1"])
    return image


def middle(sim, heavy):
    """A body in the picture, and the size of a pixel."""
    o = sim.object(heavy)
    return *sim.world_to_window(o["x"], o["y"]), float(sim.cmd("CAM").split()[2]) / sim.width


def what_the_layer_adds(sim, tmp_path):
    """The difference to a picture without the layer: nothing of the bodies, their glow and the lines of the selection."""
    shown = sim.cmd("GET layer_roche")
    now = picture(sim, tmp_path)
    sim.cmd("SET layer_roche 0")
    without = picture(sim, tmp_path)
    sim.cmd(f"SET layer_roche {shown}")
    return ImageChops.subtract(now, without)


def profile(added, x, y):
    """Its colour at every distance in pixels, averaged all around, which evens out the hatching."""
    pixels = added.load()
    angles = [math.radians(d / 2) for d in range(720)]
    return [[sum(c) / 720 for c in zip(*(pixels[round(x + p * math.sin(a)), round(y - p * math.cos(a))] for a in angles))]
            for p in range(min(x, y, added.width - x, added.height - y) - 1)]


def edges(sim, tmp_path, heavy):
    """Radii where the danger area around a body gets weaker at once, from the picture."""
    x, y, unit = middle(sim, heavy)
    levels = [max(c) for c in profile(what_the_layer_adds(sim, tmp_path), x, y)]
    # The 9 pixels before and after: the gap of the hatching, whose ripple is strong close to the centre.
    drops = [sum(levels[p - 9:p]) / 9 - sum(levels[p + 1:p + 10]) / 9 if 9 <= p < len(levels) - 9 else 0 for p in range(len(levels))]
    found = [p for p in range(len(drops)) if drops[p] > 8 and drops[p] == max(drops[max(p - 6, 0):p + 7])]
    return [p * unit for p in found]


def rings(sim, tmp_path, heavy):
    """Radii of the orange rings of the placement preview, from the picture."""
    x, y, unit = middle(sim, heavy)
    image = picture(sim, tmp_path)
    levels = [r - b for r, g, b in (image.getpixel((x, y - p)) for p in range(y))]
    found = []
    for p in range(math.ceil(sim.object(heavy)["radius"] / unit) + 4, len(levels) - 2):
        if levels[p] == max(levels[p - 2:p + 3]) and levels[p] > max(levels[p - 2], levels[p + 2]) + 12:
            if not found or p * unit - found[-1] > 3 * unit:
                found.append(p * unit)
    return found


def test_shedding_and_breakup_start_at_the_edges(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(150, 0, -0.5, 0.02, 40)
    show(scene, star, planet)
    breakup, shedding = edges(scene, tmp_path, star)

    def distance():
        a, b = scene.object(star), scene.object(planet)
        return math.hypot(a["x"] - b["x"], a["y"] - b["y"])
    for kind, edge in (("SHEDDING", shedding), ("BREAKUP", breakup)):
        while not scene.history(kind):
            before = distance()
            scene.step(1)
        assert before == pytest.approx(edge, abs=1.5), kind


def test_magnetar(scene, tmp_path):
    magnetar = scene.add(0, 0, 0, 0, 1500, "NEUTRONSTAR", "MAGNETAR")
    planet = scene.add(0, 300, 0, 0, 40)
    show(scene, magnetar, planet, 1280)
    (edge,) = edges(scene, tmp_path, magnetar)
    radii = scene.object(magnetar)["radius"] + scene.object(planet)["radius"]
    assert edge == pytest.approx(10 * radii, abs=1.5)


@pytest.mark.parametrize("heavy, victim, seen", [
    ((4000, "BLACKHOLE"), (900, "STAR"), 2),
    ((1000, "BLACKHOLE"), (900, "STAR"), 2),  # compact remnants tear bodies of any mass
    ((1000, "STAR"), (3, "ROCKY"), 0),  # too small to break up
    ((1000, "STAR"), (900, "STAR"), 0),  # these merge
    ((1000, "STAR"), (100, "WHITEDWARF"), 0),
])
def test_which_bodies_have_a_danger_area(scene, tmp_path, heavy, victim, seen):
    a = scene.add(0, 0, 0, 0, *heavy)
    b = scene.add(900, 0, 0, 0, *victim)
    show(scene, a, b, 2600)
    assert len(edges(scene, tmp_path, a)) == seen


def test_the_pair_and_the_selection(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(0, 170, 0, 0, 40)
    show(scene, star, planet)
    both = edges(scene, tmp_path, star)
    assert len(both) == 2
    scene.cmd("SET layer_roche 0")
    assert not edges(scene, tmp_path, star), "Object Info alone does not draw it"
    scene.cmd("SET layer_roche 1")
    scene.select(star)
    assert edges(scene, tmp_path, star) == both, "the same pair, whichever is selected"
    scene.ui_close("object_info")
    assert not edges(scene, tmp_path, star), "gone with the panel"
    assert scene.cmd("GET layer_roche") == "1", "the layer stays on"


def test_the_area_has_sharp_edges_at_every_zoom(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    planet = scene.add(0, 170, 0, 0, 40)
    for width in (640, 1280, 2000):
        show(scene, star, planet, width)
        breakup, shedding = edges(scene, tmp_path, star)
        assert (breakup, shedding) == pytest.approx((70, 90), abs=2 * width / 1280)
        scene.ui_close("object_info")


def test_the_area_is_filled_and_stronger_inside(scene, tmp_path):
    """Orange and hatched, around a black hole down to its edge; the bodies stay in front of it."""
    hole = scene.add(0, 0, 0, 0, 4000, "BLACKHOLE")
    star = scene.add(900, 0, 0, 0, 900, "STAR")
    show(scene, hole, star, 2600)
    breakup, shedding = edges(scene, tmp_path, hole)
    x, y, unit = middle(scene, hole)
    added = what_the_layer_adds(scene, tmp_path)
    colors = profile(added, x, y)
    disc, breakup, shedding = (round(r / unit) for r in (scene.object(hole)["radius"], breakup, shedding))
    torn, sheds = colors[disc + 5:breakup - 4], colors[breakup + 4:shedding - 4]
    assert all(r > g > b for r, g, b in torn + sheds)
    assert min(r for r, _, _ in sheds) > 12
    assert min(r for r, _, _ in torn) > 1.5 * max(r for r, _, _ in sheds)
    assert max(r for r, _, _ in torn) < 130, "calm"
    assert max(max(c) for c in colors[shedding + 4:]) < 2, "nothing outside"
    assert max(max(c) for c in colors[:disc - 2]) < 2, "the black hole stays dark"
    for start, end in ((disc + 5, breakup - 4), (breakup + 4, shedding - 4)):
        line = [added.getpixel((x, y - p))[0] for p in range(start, end)]
        lines = sum(b > max(a, c) + 15 for a, b, c in zip(line, line[2:], line[4:]))
        assert lines >= (end - start) // 26, "hatched"  # a line every 13 pixels


def test_placing_an_object_shows_rings_without_the_layer(scene, tmp_path):
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    scene.cmd("CAM TO 0 0 640 0")
    scene.flush()
    scene.ui_set("tools", "New Object in orbit (O)")
    scene.ui_set("object_type", "Rocky")
    scene.ui_set("mass", 10)
    scene.move(*scene.world_to_window(0, 0))
    scene.press()
    scene.move(*scene.world_to_window(150, 0))
    assert len(rings(scene, tmp_path, star)) >= 2
    scene.release()
    scene.ui_set("tools", "New Object (N)")


def test_on_for_new_users():
    with Sim() as fresh:
        assert (fresh.cmd("GET layer_roche"), fresh.cmd("GET layer_orbit")) == ("1", "0")


def test_layers_are_saved(scene, tmp_path):
    path = tmp_path / "scene.json"
    scene.batch(["SET layer_roche 0", "SET layer_orbit 1"])
    scene.cmd(f"DUMP {path.as_posix()}")
    scene.batch(["SET layer_roche 1", "SET layer_orbit 0"])
    scene.load(path)
    assert (scene.cmd("GET layer_roche"), scene.cmd("GET layer_orbit")) == ("0", "1")
    text = path.read_text(encoding="utf8")
    for field in ('"layer_roche":0,', '"layer_orbit":1,'):
        assert field in text
        text = text.replace(field, "")
    path.write_text(text, encoding="utf8")
    scene.load(path)
    assert (scene.cmd("GET layer_roche"), scene.cmd("GET layer_orbit")) == ("1", "0"), "older saves"


def test_the_layers_only_look(scene):
    """Showing all three changes nothing, also while a body is torn."""
    results = []
    for shown in (0, 1):
        scene.reset(layer_roche=shown, layer_orbit=shown, layer_lagrange=shown)
        star = scene.add(0, 0, 0, 0, 1000, "STAR")
        planet = scene.add(150, 0, -0.5, 0.05, 40)
        scene.add(0, 400, 0.13, 0, 60)
        scene.cmd("CAM TO 0 0 1280 0")
        scene.flush()
        if shown:
            scene.select(planet)
        scene.play(1000)
        keys = ("x", "y", "xv", "yv", "mass", "radius", "temp")
        results.append(([[o[k] for k in keys] for o in scene.objects()],
                        [(e["kind"], e["iteration"]) for e in scene.history()], scene.metrics()["particles"]))
    assert "BREAKUP" in [kind for kind, _ in results[0][1]]
    assert results[0] == results[1]


def test_options_menu_fits_a_small_window():
    with Sim(width=800, height=600) as small:
        hidden = set(small.ui())
        small.ui_click("options_button")
        shown = small.ui()
        menu = shown["options"]
        assert menu["x"] >= 0 and menu["y"] >= 0
        assert menu["x"] + menu["width"] <= 800 and menu["y"] + menu["height"] <= 600
        inside = [w for n, w in shown.items() if n not in hidden and n != "options"]
        assert len(inside) > 20
        for w in inside:
            assert menu["y"] <= w["y"] and w["y"] + w["height"] <= menu["y"] + menu["height"], w["name"]
        for i, a in enumerate(inside):
            for b in inside[i + 1:]:
                assert (a["x"] + a["width"] <= b["x"] + 1 or b["x"] + b["width"] <= a["x"] + 1
                        or a["y"] + a["height"] <= b["y"] + 2 or b["y"] + b["height"] <= a["y"] + 2), (a["name"], b["name"])


# --- while placing a body -----------------------------------------------------

@pytest.fixture
def placing(scene):
    """A star in the middle and a lighter one on the right, seen 1280 wide."""
    star = scene.add(0, 0, 0, 0, 1000, "STAR")
    other = scene.add(450, 0, 0, 0, 700, "STAR")
    scene.batch(["SET layer_roche 1", "CAM TO 0 0 1280 0"])
    scene.flush()
    scene.ui_set("tools", "New Object (N)")
    scene.ui_set("object_type", "Terrestrial")
    scene.ui_set("mass", 40)
    yield star, other
    scene.release_all()
    scene.ui_set("tools", "New Object (N)")
    scene.ui_set("object_type", "Rocky")
    scene.move(-1, -1)


def limits(sim, heavy):
    """Radii of breakup and shedding of a world with the usual density, from src/roche_limit.h."""
    size = 2 * sim.object(heavy)["mass"] ** (1 / 3)
    return pytest.approx([3.5 * size, 4.5 * size], abs=2)


def has_area(sim, tmp_path, heavy):
    """Like edges() but only whether there is one, which is much faster."""
    x, y, _ = middle(sim, heavy)
    around = what_the_layer_adds(sim, tmp_path).crop((x - 100, y - 100, x + 100, y + 100))
    return max(high for _, high in around.getextrema()) > 20


def cancel(sim):
    """Let go without adding the body."""
    sim.press_key("I")
    sim.release()


def test_every_body_that_would_tear_the_new_one_has_its_area(scene, tmp_path, placing):
    star, other = placing
    small = scene.add(-300, 150, 0, 0, 100, "GASGIANT")  # tears up to mass 30, not 40
    scene.move(*scene.world_to_window(0, 200))
    for heavy in (star, other):
        assert edges(scene, tmp_path, heavy) == limits(scene, heavy), "nothing selected, before the click"
    assert not has_area(scene, tmp_path, small)
    scene.press()
    scene.move(*scene.world_to_window(200, 250))
    assert edges(scene, tmp_path, other) == limits(scene, other), "while throwing"
    cancel(scene)
    assert scene.metrics()["bodies"] == 3
    scene.select(other)
    scene.press_key("N")
    scene.move(*scene.world_to_window(0, 200))
    assert edges(scene, tmp_path, star) == limits(scene, star), "also with another one selected"


def test_a_heavy_new_object_has_the_area_around_itself(scene, tmp_path, placing):
    """It would tear the selected body, whose usual pair is not shown at the same time."""
    star, _ = placing
    planet = scene.add(0, 170, 0, 0, 40)
    scene.select(planet)
    assert has_area(scene, tmp_path, star)
    scene.press_key("N")
    scene.ui_set("object_type", "Star")
    scene.ui_set("mass", 900)

    def around(x, y):
        added = what_the_layer_adds(scene, tmp_path)
        x, y = scene.world_to_window(x, y)
        colors = profile(added, x, y)
        size = 2 * 900 ** (1 / 3)
        assert max(colors[round(4 * size)]) > 8, "inside"
        assert max(max(c) for c in colors[round(4.5 * size) + 3:round(4.5 * size) + 20]) < 2, "outside"
    scene.move(*scene.world_to_window(-250, -100))
    around(-250, -100)
    assert not has_area(scene, tmp_path, star), "not the pair of Object Info at the same time"
    scene.press()
    scene.move(*scene.world_to_window(-150, 0))
    around(-250, -100)
    cancel(scene)
    for key in "OA":
        scene.press_key(key)
        scene.move(*scene.world_to_window(-250, -100))
        around(-250, -100)

    scene.press_key("N")
    scene.ui_set("object_type", "Asteroid")
    scene.ui_set("mass", 3)  # no area with the planet
    scene.move(*scene.world_to_window(-250, -100))
    assert edges(scene, tmp_path, star) == limits(scene, star), "the usual one"


def test_new_object_in_orbit_shows_the_area_instead_of_the_rings(scene, tmp_path, placing):
    star, other = placing
    scene.press_key("O")
    scene.move(*scene.world_to_window(0, 0))
    scene.press()
    scene.move(*scene.world_to_window(150, 0))  # in orbit around the first
    assert edges(scene, tmp_path, star) == limits(scene, star)
    assert edges(scene, tmp_path, other) == limits(scene, other), "not only around the parent"

    def line_at(radius):
        """How bright a circle around the star is, averaged over all directions."""
        image = picture(scene, tmp_path)
        x, y, unit = middle(scene, star)
        angles = [math.radians(d) for d in range(0, 360, 2)]
        return sum(max(image.getpixel((round(x + r * math.cos(a)), round(y + r * math.sin(a))))[0]
                       for r in (radius / unit - 1, radius / unit, radius / unit + 1)) for a in angles) / len(angles)
    hatched = line_at(70)
    scene.cmd("SET layer_roche 0")
    assert line_at(70) > hatched + 50, "the rings are only there without the layer"
    cancel(scene)


def test_advanced_orbit_shows_all_areas(scene, tmp_path, placing):
    star, other = placing
    scene.press_key("A")
    scene.move(*scene.world_to_window(0, 200))
    for heavy in (star, other):
        assert edges(scene, tmp_path, heavy) == limits(scene, heavy)
    scene.click(*scene.world_to_window(450, 0))
    scene.move(*scene.world_to_window(0, 200))
    assert edges(scene, tmp_path, star) == limits(scene, star), "whatever is chosen"


def test_the_area_follows_the_mass_and_the_tool(scene, tmp_path, placing):
    star, _ = placing
    scene.press_key("O")

    def shown():
        scene.move(*scene.world_to_window(0, 200))
        return has_area(scene, tmp_path, star)
    assert shown()
    for kind, mass, seen in (("Asteroid", 3, False), ("Rocky", 10, True), ("Star", 900, False)):  # too small, torn, merges
        scene.ui_set("object_type", kind)
        scene.ui_set("mass", mass)
        assert shown() == seen, (kind, mass)
    scene.ui_set("object_type", "Terrestrial")
    giant = scene.add(-300, 0, 0, 0, 150, "GASGIANT")  # tears up to mass 45
    for mass, seen in ((40, True), (60, False), (40, True)):
        scene.ui_set("mass", mass)
        scene.move(*scene.world_to_window(0, 200))
        assert has_area(scene, tmp_path, giant) == seen, mass
        assert has_area(scene, tmp_path, star), mass
    scene.cmd("SET gravity 0")
    assert not shown(), "no tides without gravity"
    scene.cmd("SET gravity 1")
    for key, seen in dict(D=False, I=False, S=False, G=False, H=False, N=True, O=True, A=True).items():
        scene.press_key(key)
        assert shown() == seen, key
    scene.move(-1, -1)
    assert not has_area(scene, tmp_path, star), "the mouse is outside the window"


def red_around(sim, tmp_path, x, y):
    """Mean of what the layer adds in a square at a place in the world."""
    px, py = sim.world_to_window(x, y)
    pixels = list(what_the_layer_adds(sim, tmp_path).crop((px - 13, py - 13, px + 13, py + 13)).getdata())
    return sum(r for r, _, _ in pixels) / len(pixels)


def test_overlapping_areas_do_not_add_up(scene, tmp_path, placing):
    star, other = placing
    scene.cmd(f"REMOVE {other}")
    scene.add(120, 0, 0, 0, 1000, "STAR")
    scene.batch(["CAM TO 60 0 640 0"])
    scene.flush()
    scene.move(*scene.world_to_window(60, 140))
    alone = red_around(scene, tmp_path, 0, 80)  # 80 from one star: shedding
    both = red_around(scene, tmp_path, 60, 53)  # 80 from both
    assert alone > 12
    assert both == pytest.approx(alone, rel=0.15)


def test_an_area_reaching_into_the_view_from_outside_is_drawn(scene, tmp_path, placing):
    star, _ = placing
    scene.batch(["CAM TO 400 0 640 0"])  # the star in the middle is 80 units left of the view
    scene.flush()
    scene.move(*scene.world_to_window(400, 100))
    px, py = scene.world_to_window(85, 0)
    added = what_the_layer_adds(scene, tmp_path).crop((0, py - 20, px, py + 20))
    assert max(high for _, high in added.getextrema()) > 20


def test_placing_without_an_area_shows_the_pair(scene, tmp_path, placing):
    star, other = placing
    planet = scene.add(0, 170, 0, 0, 40)
    show(scene, star, planet, 1280)
    alone = what_the_layer_adds(scene, tmp_path)
    scene.press_key("O")
    scene.ui_set("object_type", "Asteroid")
    scene.ui_set("mass", 3)  # too small to be torn
    scene.move(*scene.world_to_window(-150, 100))
    box = (560, 260, 700, 440)
    assert max(high for _, high in ImageChops.difference(alone.crop(box), what_the_layer_adds(scene, tmp_path).crop(box)).getextrema()) < 3


@pytest.mark.parametrize("holes", [1, 2])
def test_black_holes_do_not_bend_the_areas_while_placing(tmp_path, holes):
    """With nothing selected. They come out as without shaders, where nothing is bent."""
    pictures = []
    for shaders in True, False:
        with Sim(shaders=shaders) as sim:
            sim.reset()
            for x in (0, 90)[:holes]:
                sim.add(x, 0, 0, 0, 4000, "BLACKHOLE")
            sim.batch(["SET bloom 0", "SET layer_roche 1", "CAM TO 0 0 500 0"])
            sim.flush()
            sim.ui_set("tools", "New Object (N)")
            sim.ui_set("object_type", "Terrestrial")
            sim.ui_set("mass", 40)
            sim.move(*sim.world_to_window(-220, 120))
            sim.cmd("SET gui 0")
            pictures.append(picture(sim, tmp_path))
    bent, straight = pictures
    places = [(x, y) for x in range(440, 840) for y in range(160, 560)
              if min(math.hypot(x - 640, y - 360), math.hypot(x - 870, y - 360)) > 60]
    assert sum(sum(straight.getpixel(p)) > 30 for p in places) > 0.9 * len(places), "no area here"
    wrong = [p for p in places if max(abs(a - b) for a, b in zip(bent.getpixel(p), straight.getpixel(p))) > 6]
    assert len(wrong) < 0.02 * len(places), (len(wrong), len(places), wrong[:3])


def test_no_rings_without_gravity(scene, tmp_path, placing):
    """Without the layer the orbit tool draws rings itself, but not when there are no tides."""
    star, _ = placing
    scene.cmd("SET layer_roche 0")
    scene.press_key("O")
    scene.move(*scene.world_to_window(0, 0))
    scene.press()
    scene.move(*scene.world_to_window(150, 0))
    orbit = pytest.approx(150, abs=3)  # the red circle of the new orbit
    *tides, outer = rings(scene, tmp_path, star)
    assert tides == limits(scene, star) and outer == orbit
    scene.cmd("SET gravity 0")
    assert rings(scene, tmp_path, star) == [orbit]
    scene.cmd("SET gravity 1")
    cancel(scene)
