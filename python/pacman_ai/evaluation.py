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
"""Measures how good a Pac-man is."""

from dataclasses import dataclass

from ._core import Pacman, win_rate_interval
from .env import PacmanEnv


@dataclass(frozen=True)
class Evaluation:
    games: int
    won: int
    lost: int  # The others took too long.
    average_score: float

    @property
    def win_rate(self):
        return self.won / self.games

    @property
    def interval(self):
        """Where the real win rate is with a confidence of 95%"""
        return win_rate_interval(self.won, self.games)

    def __str__(self):
        low, high = self.interval
        return f"{self.win_rate:.1%} ({low:.1%} - {high:.1%})"


def evaluate(
    policy, layout="medium_5_ghosts", ghosts="random", *, games=1000, seed=1000000, sight=None
):
    """Plays many games.

    policy is either the name of a built-in Pac-man, or a function that gets the observation and the
    action mask and returns an action. The ghosts are the same as in the command line tool "compare"
    if the seed is the same, so that the results can be compared. sight limits how far Pac-man can
    see ghosts, see PacmanEnv.
    """
    if games < 1:
        raise ValueError("games must be at least 1")

    env = PacmanEnv(layout, ghosts, sight=sight)
    won = lost = score = 0
    for game in range(games):
        if isinstance(policy, str):
            pacman = Pacman(policy)
            choose = lambda observation, mask: pacman.act(env.game)  # noqa: B023, E731
        else:
            choose = policy

        observation, info = env.reset(options={"game_seed": seed + game})
        over = False
        while not over:
            action = choose(observation, info["action_mask"])
            observation, _, terminated, truncated, info = env.step(action)
            over = terminated or truncated

        won += env.game.won
        lost += env.game.lost
        score += env.game.score

    return Evaluation(games, won, lost, score / games)
