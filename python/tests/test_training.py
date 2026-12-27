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
from pacman_ai import Game, Pacman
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
    game = Game(layout, ghosts="mixed", seed=3)
    pacman = Pacman("nearest_food")
    while game.ticks < ticks:
        game.step(pacman.act(game))
    return game.view(), game.action_mask()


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

    for order, actions in training.symmetries():
        assert any(
            np.array_equal(view[order], other) and np.array_equal(mask[actions], other_mask)
            for other, other_mask in turned_views
        )


def test_networks_can_be_written_and_read(tmp_path):
    training = pytest.importorskip("train_neural_network")
    torch = pytest.importorskip("torch")
    path = str(tmp_path / "network.bin")
    network = training.make_network((20, 10))
    training.write(network, path)
    same = training.read(path)

    # The Pac-man that is written in C++ has to read the file in the same way.
    game = Game(find_layout("small_2_ghosts"), ghosts="mixed", seed=3)
    pacman = Pacman(f"neural_network:network={path}")
    for _ in range(20):
        if game.over:
            game.reset(4)
        view = torch.from_numpy(game.view())
        values = network(view)
        assert torch.equal(values, same(view))
        values[~torch.from_numpy(game.action_mask())] = -torch.inf
        action = pacman.act(game)
        assert action == int(values.argmax())
        game.step(action)
