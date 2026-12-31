"""The same seed and the same start must give exactly the same result."""
import math
import random

from sim import Sim


def state(sim):
    """Everything that is simulated, without ids (they keep counting after RESET) and generated names."""
    dump = sim.dump()
    for body in dump["bodies"]:
        for key in ("id", "name", "civ_id"):
            body.pop(key)
    return dump["bodies"], dump["particles"], dump["iteration"]


def touching_pairs(sim, pairs=60):
    """Many collisions in one and the same step, with enough bodies to use several threads."""
    commands = []
    for i in range(pairs):
        x, y = i % 10 * 400, i // 10 * 400
        commands += [f"ADD {x} {y} 0 0 {8 + i % 5}", f"ADD {x + 3} {y} 0 0 2"]
    sim.batch(commands)


def disk(sim, bodies=80):
    rng = random.Random(3)
    commands = ["ADD 0 0 0 0 1000 STAR"]
    for _ in range(bodies):
        angle, distance = rng.random() * 2 * math.pi, 150 + rng.random() * 500
        speed = math.sqrt(0.00667 * 1000 / distance)
        commands.append(f"ADD {distance * math.cos(angle)} {distance * math.sin(angle)} "
                        f"{-speed * math.sin(angle)} {speed * math.cos(angle)} {1 + rng.random() * 8}")
    sim.batch(commands)


def run(sim, scene, steps):
    sim.reset(seed=42)
    scene(sim)
    sim.step(steps)
    return state(sim)


def test_many_collisions_at_once(sim):
    first = run(sim, touching_pairs, 20)
    assert len(first[0]) == 60 and first[1], "expected every pair to merge and leave dust"
    for attempt in range(15):
        assert run(sim, touching_pairs, 20) == first, f"run {attempt + 2} differs from the first"


def test_disk_over_time(sim):
    first = run(sim, disk, 1500)
    assert len(first[0]) > 50
    assert run(sim, disk, 1500) == first


def test_reset_forgets_whose_turn_it_was(sim):
    """Dust is updated in turns: a reset starts them again, however many updates came before."""
    first = run(sim, disk, 500)
    for steps in (1, 2, 3):
        sim.step(steps)
        assert run(sim, disk, 500) == first


def test_another_process_and_thread_count(sim):
    first = run(sim, disk, 500)
    with Sim(threads=1) as other:
        assert run(other, disk, 500) == first


def test_different_seed_differs(sim):
    first = run(sim, touching_pairs, 20)
    sim.reset(seed=43)
    touching_pairs(sim)
    sim.step(20)
    assert state(sim) != first


def test_drawn_frames_do_not_matter(sim):
    """The interface must not use up the random numbers of the simulation."""
    def run(frames):
        sim.reset(seed=42)
        touching_pairs(sim)
        for _ in range(4):
            for _ in range(frames):
                sim.cmd("PING")  # one frame each
            sim.step(5)
        return state(sim)
    assert run(0) == run(5)
