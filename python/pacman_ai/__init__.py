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
"""Pac-Man for training and comparing agents."""

from enum import IntEnum
from pathlib import Path

import gymnasium

from . import _core
from ._core import Game, Memory, Pacman, ghost_names, pacman_names

__all__ = [
    "Action",
    "Evaluation",
    "Game",
    "Memory",
    "Pacman",
    "PacmanEnv",
    "PacmanVectorEnv",
    "evaluate",
    "ghost_names",
    "layouts",
    "pacman_names",
]

_DIRECTORY = Path(__file__).parent
_core._register_trained_pacmen(
    str(_DIRECTORY / "q_learning_weights.txt"),
    str(_DIRECTORY / "neural_network.bin"),
    str(_DIRECTORY / "memory_network.bin"),
)
_core._register_learned_ghosts(str(_DIRECTORY / "ghost_weights.txt"))


class Action(IntEnum):
    STOP = 0
    NORTH = 1
    SOUTH = 2
    EAST = 3
    WEST = 4


from .env import PacmanEnv, layouts  # noqa: E402
from .evaluation import Evaluation, evaluate  # noqa: E402
from .vector_env import PacmanVectorEnv  # noqa: E402

gymnasium.register(
    id="pacman_ai/Pacman-v0",
    entry_point="pacman_ai.env:PacmanEnv",
    vector_entry_point="pacman_ai.vector_env:PacmanVectorEnv",
)
