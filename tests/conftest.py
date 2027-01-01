import sys
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).parent))
from sim import Sim


@pytest.fixture(scope="module")
def game():
    """One hidden game per test file."""
    with Sim() as sim:
        yield sim


@pytest.fixture
def sim(game):
    """The game, emptied and with known settings. Fails the test if the game reported a new problem."""
    game.reset()
    game.cmd("SET clouds 1")
    before = game.errors()
    yield game
    assert game.errors() == before, "the game reported warnings or errors"
