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
"""Trains a neural network with PPO, and shows how many games it wins before and after.

Install what it needs with: pip install ".[examples]"
"""

import argparse

import gymnasium
import numpy as np
from pacman_ai import PacmanEnv, evaluate, ghost_names, layouts
from stable_baselines3 import PPO
from stable_baselines3.common.env_util import make_vec_env

PACMAN = 3  # Where Pac-man is in an observation
RADIUS = 5  # How far it sees


def look_around(observation):
    """Cuts out what is around Pac-man.

    A network learns much faster if Pac-man is always in the center, because it does not have to
    learn the same again for every place.
    """
    y, x = np.argwhere(observation[PACMAN])[0]
    padded = np.pad(observation, ((0, 0), (RADIUS, RADIUS), (RADIUS, RADIUS)))
    view = padded[:, y : y + 2 * RADIUS + 1, x : x + 2 * RADIUS + 1]

    return np.delete(view, PACMAN, axis=0)


class LookAround(gymnasium.ObservationWrapper):
    def __init__(self, env):
        super().__init__(env)
        shape = (env.observation_space.shape[0] - 1, 2 * RADIUS + 1, 2 * RADIUS + 1)
        self.observation_space = gymnasium.spaces.Box(0.0, 1.0, shape, np.float32)

    def observation(self, observation):
        return look_around(observation)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--layout", default="small_2_ghosts", help=", ".join(layouts()))
    parser.add_argument("--ghosts", default="random", help=", ".join(ghost_names()))
    parser.add_argument("--steps", type=int, default=500_000)
    parser.add_argument("--save", help="write the trained network to this file")
    arguments = parser.parse_args()

    env = make_vec_env(
        lambda: LookAround(PacmanEnv(arguments.layout, arguments.ghosts, lose_reward=-5.0)),
        n_envs=16,
        seed=1,
    )
    model = PPO(
        "MlpPolicy",
        env,
        learning_rate=1e-3,
        n_steps=128,
        batch_size=512,
        n_epochs=4,
        gamma=0.95,
        ent_coef=0.01,
        policy_kwargs={"net_arch": [128, 128]},
        seed=1,
        device="cpu",
    )

    def policy(observation, _action_mask):
        return model.predict(look_around(observation), deterministic=True)[0]

    def show(name, player):
        result = evaluate(player, arguments.layout, arguments.ghosts, games=200)
        print(f"{name:<14} wins {result}, average score {result.average_score:.0f}", flush=True)

    show("nearest_food", "nearest_food")
    show("before", policy)
    model.learn(arguments.steps)
    show("after", policy)

    if arguments.save:
        model.save(arguments.save)


if __name__ == "__main__":
    main()
