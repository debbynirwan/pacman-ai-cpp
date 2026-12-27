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
"""Many games at the same time, for agents that learn from many games."""

import gymnasium
import numpy as np
from gymnasium.vector import AutoresetMode
from gymnasium.vector.utils import batch_space

from ._core import _GameBatch
from .env import find_layout


class PacmanVectorEnv(gymnasium.vector.VectorEnv):
    """Plays the same games as gymnasium.vector.SyncVectorEnv with many PacmanEnv, but faster.

    Observations, actions and rewards are those of PacmanEnv, with one more dimension for the games.

    A game that is over starts again by itself. With AutoresetMode.NEXT_STEP, this happens in the
    next step, which ignores the action for this game. With AutoresetMode.SAME_STEP, it happens at
    once, and info["final_obs"] and info["final_info"] show how the game ended.
    """

    metadata = {"render_modes": [], "autoreset_mode": AutoresetMode.NEXT_STEP}

    def __init__(
        self,
        num_envs,
        layout="medium_5_ghosts",
        ghosts="random",
        *,
        win_reward=5.0,
        lose_reward=-40.0,
        max_steps=2000,
        sight=None,
        jobs=1,
        autoreset_mode=AutoresetMode.NEXT_STEP,
    ):
        """jobs is how many threads play the games. It does not change the results, and is only
        faster if there are many games.

        See PacmanEnv for the others.
        """
        autoreset_mode = AutoresetMode(autoreset_mode)
        if autoreset_mode == AutoresetMode.DISABLED:
            raise ValueError("games always start again by themselves")

        self._games = _GameBatch(find_layout(layout), ghosts, size=num_envs, jobs=jobs, sight=sight)
        self._win_reward = win_reward
        self._lose_reward = lose_reward
        self._max_steps = max_steps

        self.num_envs = num_envs
        self.metadata = {**self.metadata, "autoreset_mode": autoreset_mode}
        self.single_observation_space = gymnasium.spaces.Box(
            0.0, 1.0, self._games.observations().shape[1:], np.float32
        )
        self.single_action_space = gymnasium.spaces.Discrete(5)
        self.observation_space = batch_space(self.single_observation_space, num_envs)
        self.action_space = batch_space(self.single_action_space, num_envs)

        # Every game has its own generator, so that it does not depend on the others.
        self._generators = [np.random.default_rng() for _ in range(num_envs)]
        self._over = np.zeros(num_envs, dtype=bool)

    def reset(self, *, seed=None, options=None):
        """Starts all games again.

        seed is either one number for all games, or a list with one for each. options={"game_seed":
        7} or {"game_seed": [7, 8, 9]} chooses certain games, see PacmanEnv.reset().
        """
        if seed is not None:
            seeds = [seed + i for i in range(self.num_envs)] if np.isscalar(seed) else list(seed)
            if len(seeds) != self.num_envs:
                raise ValueError(f"there must be {self.num_envs} seeds")
            for i, single_seed in enumerate(seeds):
                if single_seed is not None:
                    self._generators[i], _ = gymnasium.utils.seeding.np_random(single_seed)

        self._over[:] = False
        game_seeds = (options or {}).get("game_seed")
        if game_seeds is None:
            self._reset(np.ones(self.num_envs, dtype=bool))
        else:
            game_seeds = np.broadcast_to(np.asarray(game_seeds, dtype=np.uint32), self.num_envs)
            self._games.reset(np.arange(self.num_envs), game_seeds)

        return self._games.observations(), self._info()

    def step(self, actions):
        actions = np.asarray(actions)
        if actions.shape != (self.num_envs,):
            raise ValueError(f"there must be {self.num_envs} actions")

        before = self._games.scores()
        playing = ~self._over
        self._games.step(actions, playing)

        won = self._games.won()
        lost = self._games.lost()
        rewards = (self._games.scores() - before) / 100.0
        rewards += np.where(won, self._win_reward, 0.0) + np.where(lost, self._lose_reward, 0.0)
        terminated = won | lost
        truncated = ~terminated & (self._games.ticks() >= self._max_steps)

        info = {}
        if self.metadata["autoreset_mode"] == AutoresetMode.NEXT_STEP:
            self._reset(self._over)
            for values in (rewards, terminated, truncated):
                values[self._over] = 0
            self._over = terminated | truncated
        else:
            over = terminated | truncated
            if over.any():
                info = self._final_info(over)
                self._reset(over)

        return self._games.observations(), rewards, terminated, truncated, info | self._info()

    def action_masks(self):
        """Which actions are not blocked by a wall, with the shape (num_envs, 5)"""
        return self._games.action_masks()

    def _reset(self, which):
        which = np.flatnonzero(which)
        seeds = [self._generators[i].integers(2**32) for i in which]
        self._games.reset(which, np.array(seeds, dtype=np.uint32))

    def _info(self, which=None):
        """The information of PacmanEnv in the format of Gymnasium: _name tells which games have it."""
        if which is None:
            which = np.ones(self.num_envs, dtype=bool)

        info = {}
        for name, values in (
            ("score", self._games.scores()),
            ("won", self._games.won()),
            ("action_mask", self._games.action_masks()),
        ):
            values[~which] = 0
            info[name] = values
            info[f"_{name}"] = which.copy()

        return info

    def _final_info(self, over):
        observations = self._games.observations()
        final = np.full(self.num_envs, None, dtype=object)
        for i in np.flatnonzero(over):
            final[i] = observations[i]

        return {
            "final_obs": final,
            "_final_obs": over.copy(),
            "final_info": self._info(over),
            "_final_info": over.copy(),
        }
