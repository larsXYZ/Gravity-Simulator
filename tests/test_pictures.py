"""SHOT, and that the main things are drawn. Broad checks: looks are judged by eye."""
import pytest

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


def test_unwritable_path_is_an_error(game):
    assert "ERR" in game.ask("SHOT Z:/no/such/folder/a.png")
