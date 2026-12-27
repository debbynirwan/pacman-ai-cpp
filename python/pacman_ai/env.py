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
"""A Gymnasium environment in which an agent controls Pac-man."""

from pathlib import Path

import gymnasium
import numpy as np

from ._core import Game

_LAYOUTS = Path(__file__).parent / "layout_files"


def layouts():
    """The names of all maps that come with this package.

    Do not train on those that start with "test/", so that they show how well an agent plays on maps
    that it has never seen.
    """
    return sorted(p.relative_to(_LAYOUTS).with_suffix("").as_posix() for p in _LAYOUTS.rglob("*.lay"))


def find_layout(layout):
    """The file of a map, which is a name from layouts() or a path to your own."""
    for path in (_LAYOUTS / f"{layout}.lay", Path(layout)):
        if path.is_file():
            return str(path)
    raise FileNotFoundError(f'no layout "{layout}", use your own file or one of: {", ".join(layouts())}')


class PacmanEnv(gymnasium.Env):
    """Pac-man has to eat all food without being caught.

    Observations are pictures of the map, with the shape (6, height, width) and values from 0 to 1:
    walls, food, capsules, Pac-man, dangerous ghosts and scared ghosts. For scared ghosts, the value
    is how much of the time is left until they are dangerous again.

    Actions are the values of pacman_ai.Action. Pac-man stays where it is if a wall is in the way.
    info["action_mask"] tells which actions are not blocked.

    The reward is the change of the score divided by the score for food, plus win_reward or
    lose_reward at the end. The defaults are those that the q_learning Pac-man was trained with.
    """

    metadata = {"render_modes": ["ansi"], "render_fps": 5}

    def __init__(
        self,
        layout="medium_5_ghosts",
        ghosts="random",
        *,
        win_reward=5.0,
        lose_reward=-40.0,
        max_steps=2000,
        sight=None,
        render_mode=None,
    ):
        """ghosts is a name from ghost_names(), and can have settings, such as chase:skill=0.5.

        sight is how many steps away a ghost can be so that Pac-man still sees it. Pac-man sees all
        ghosts by default.
        """
        if render_mode is not None and render_mode not in self.metadata["render_modes"]:
            raise ValueError(f"unknown render mode: {render_mode}")

        self.render_mode = render_mode
        self.game = Game(find_layout(layout), ghosts, sight=sight)
        self._win_reward = win_reward
        self._lose_reward = lose_reward
        self._max_steps = max_steps

        shape = (6, self.game.height, self.game.width)
        self.observation_space = gymnasium.spaces.Box(0.0, 1.0, shape, np.float32)
        self.action_space = gymnasium.spaces.Discrete(5)

    def reset(self, *, seed=None, options=None):
        """Starts a new game. options={"game_seed": 7} chooses a certain one, see evaluate()."""
        super().reset(seed=seed)
        game_seed = (options or {}).get("game_seed")
        if game_seed is None:
            game_seed = int(self.np_random.integers(2**32))
        self.game.reset(game_seed)

        return self.game.observation(), self._info()

    def step(self, action):
        before = self.game.score
        self.game.step(int(action))

        reward = (self.game.score - before) / 100.0
        if self.game.won:
            reward += self._win_reward
        if self.game.lost:
            reward += self._lose_reward

        terminated = self.game.over
        truncated = not terminated and self.game.ticks >= self._max_steps

        return self.game.observation(), reward, terminated, truncated, self._info()

    def render(self):
        return str(self.game) if self.render_mode == "ansi" else None

    def action_masks(self):
        """Which actions are not blocked by a wall. sb3-contrib looks for this method."""
        return self.game.action_mask()

    def _info(self):
        return {
            "score": self.game.score,
            "won": self.game.won,
            "action_mask": self.game.action_mask(),
        }
