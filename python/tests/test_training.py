# Copyright 2023 Debby Nirwan
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
import random
import sys
from pathlib import Path

import numpy as np
import pytest
from pacman_ai import Game, Memory, Pacman
from pacman_ai.env import find_layout

sys.path.insert(0, str(Path(__file__).parents[1] / "training"))

from mazes import mirrored_and_rotated, random_maze  # noqa: E402


def test_random_mazes_can_be_played(tmp_path):
    generator = random.Random(1)
    path = tmp_path / "maze.lay"
    for _ in range(200):
        maze = random_maze(generator)
        path.write_text(maze)

        assert maze.count("P") == 1
        assert 1 <= maze.count("G") <= 5
        assert Game(str(path)).food_left == maze.count(".") > 0


def test_mirrors_and_rotates_maps():
    maps = mirrored_and_rotated("%%%%\n%P.%\n%%%%\n")

    assert len(maps) == 4
    assert "%%%%\n%.P%\n%%%%\n" in maps
    assert "%%%\n%P%\n%.%\n%%%\n" in maps


def play_until(ticks, layout):
    game = Game(layout, ghosts="mixed", seed=3, sight=2)
    pacman = Pacman("nearest_food")
    while game.ticks < ticks:
        game.step(pacman.act(game))
    return Memory().view(game), game.action_mask()


# These need PyTorch, which is too large to install it only for them.
def test_symmetries_agree_with_turned_maps(tmp_path):
    training = pytest.importorskip("train_neural_network")
    original = Path(find_layout("medium_5_ghosts")).read_text()
    view, mask = play_until(0, find_layout("medium_5_ghosts"))

    turned_views = []
    for i, turned in enumerate(mirrored_and_rotated(original)):
        path = tmp_path / f"{i}.lay"
        path.write_text(turned)
        turned_views.append(play_until(0, str(path)))

    for order, actions in training.symmetries(training.MEMORY_VIEW):
        assert any(
            np.array_equal(view[order], other) and np.array_equal(mask[actions], other_mask)
            for other, other_mask in turned_views
        )


@pytest.mark.parametrize("name", ["neural_network", "memory"])
def test_networks_can_be_written_and_read(tmp_path, name):
    training = pytest.importorskip("train_neural_network")
    torch = pytest.importorskip("torch")
    path = str(tmp_path / "network.bin")
    with_memory = name == "memory"
    inputs = training.MEMORY_VIEW if with_memory else training.VIEW
    network = training.make_network((20, 10), inputs)
    training.write(network, path)
    same = training.read(path)

    # The Pac-man that is written in C++ has to read the file in the same way.
    game = Game(find_layout("small_2_ghosts"), ghosts="mixed", seed=3, sight=2)
    pacman = Pacman(f"{name}:network={path}")
    memory = Memory()
    for _ in range(20):
        if game.over:
            game.reset(4)
        view = torch.from_numpy(memory.view(game) if with_memory else game.view())
        values = network(view)
        assert torch.equal(values, same(view))
        values[~torch.from_numpy(game.action_mask())] = -torch.inf
        action = pacman.act(game)
        assert action == int(values.argmax())
        game.step(action)


def test_memory_can_be_added_to_a_network():
    training = pytest.importorskip("train_neural_network")
    memory_training = pytest.importorskip("train_memory_network")
    torch = pytest.importorskip("torch")
    network = training.make_network((20, 10))
    larger = memory_training.with_memory(network)
    views = torch.rand(5, training.MEMORY_VIEW)

    assert torch.allclose(larger(views), network(views[:, : training.VIEW]), atol=1e-5)


def test_the_loss_is_zero_if_the_network_agrees_with_its_teacher():
    training = pytest.importorskip("train_memory_network")
    torch = pytest.importorskip("torch")
    ratings = torch.tensor([[0.5, torch.nan, 0.1, 0.4, torch.nan]])
    same = torch.tensor([[0.7, 9.0, 0.3, 0.6, 9.0]])  # Only differences between moves matter.
    other = torch.tensor([[0.5, 0.0, 0.9, 0.4, 0.0]])

    assert training.loss_of(same, ratings).item() == pytest.approx(0.0, abs=1e-6)
    assert training.loss_of(other, ratings).item() > 0.1


def test_advantages_end_with_the_game():
    training = pytest.importorskip("improve_memory_network")
    torch = pytest.importorskip("torch")
    # Two games: one is lost after the second move and a new one starts, the other one goes on.
    rewards = torch.tensor([[0.0, 0.0], [-1.0, 0.0], [0.0, 1.0]])
    over = torch.tensor([[False, False], [True, False], [False, False]])
    values = torch.tensor([[0.5, 0.0], [0.5, 0.0], [0.5, 0.0], [0.5, 2.0]])
    advantages = training.advantages_of(rewards, over, values)

    ahead = training.DISCOUNT * training.SMOOTHING
    assert advantages[1, 0].item() == pytest.approx(-1.5)
    assert advantages[0, 0].item() == pytest.approx(training.DISCOUNT * 0.5 - 0.5 - 1.5 * ahead)
    assert advantages[2, 1].item() == pytest.approx(1 + 2 * training.DISCOUNT)
    assert advantages[0, 1].item() == pytest.approx(ahead**2 * advantages[2, 1].item())


def test_good_moves_become_more_likely():
    training = pytest.importorskip("improve_memory_network")
    torch = pytest.importorskip("torch")
    ratings = torch.zeros(2, 5, requires_grad=True)
    possible = torch.tensor([[True, True, True, False, False]] * 2)
    chosen = torch.log(torch.tensor([1 / 3, 1 / 3]))
    loss = training.loss_of(
        ratings, possible, torch.tensor([0, 1]), chosen, torch.tensor([1.0, -1.0])
    )
    loss.backward()

    # Learning goes against the gradient.
    assert ratings.grad[0, 0] < 0 < ratings.grad[1, 1]
    assert (ratings.grad[:, 3:] == 0).all()
