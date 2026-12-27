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
import gymnasium
import numpy as np
import pytest
from gymnasium.vector import AutoresetMode, SyncVectorEnv
from pacman_ai import Action, PacmanEnv, PacmanVectorEnv

GAMES = 7


def assert_same(ours, theirs):
    """Compares everything that reset() and step() return, also the types of arrays."""
    assert type(ours) is type(theirs)
    if isinstance(ours, dict):
        assert ours.keys() == theirs.keys()
        for key in ours:
            assert_same(ours[key], theirs[key])
    elif isinstance(ours, tuple) or (isinstance(ours, np.ndarray) and ours.dtype == object):
        assert len(ours) == len(theirs)
        for our, their in zip(ours, theirs):
            assert_same(our, their)
    elif isinstance(ours, np.ndarray):
        assert ours.dtype == theirs.dtype
        assert np.array_equal(ours, theirs)
    else:
        assert ours == theirs


@pytest.mark.parametrize("jobs", [1, 3, 20])
@pytest.mark.parametrize("mode", [AutoresetMode.NEXT_STEP, AutoresetMode.SAME_STEP])
@pytest.mark.parametrize("ghosts, sight", [("mixed", None), ("learned", 3)])
def test_plays_the_same_games_as_many_environments(ghosts, sight, mode, jobs):
    # Few steps, so that some games take too long and others are lost
    options = {"layout": "small_2_ghosts", "ghosts": ghosts, "sight": sight, "max_steps": 9}
    ours = PacmanVectorEnv(GAMES, **options, jobs=jobs, autoreset_mode=mode)
    theirs = SyncVectorEnv([lambda: PacmanEnv(**options)] * GAMES, autoreset_mode=mode)
    assert ours.observation_space == theirs.observation_space
    assert ours.action_space == theirs.action_space
    assert ours.metadata["autoreset_mode"] == theirs.metadata["autoreset_mode"]

    generator = np.random.default_rng(1)
    ended = np.zeros(2)
    for seed in (5, None, [1, 2, None, 4, 5, 6, 7]):
        assert_same(ours.reset(seed=seed), theirs.reset(seed=seed))
        for _ in range(60):
            actions = generator.integers(5, size=GAMES)
            result = ours.step(actions)
            assert_same(result, theirs.step(actions))
            assert np.array_equal(ours.action_masks(), result[4]["action_mask"])
            ended += [result[2].sum(), result[3].sum()]

    assert ended.min() > 0


def test_games_that_are_won(tmp_path):
    path = tmp_path / "test.lay"
    path.write_text("%%%%%\n%P..%\n%%%%%\n")
    env = PacmanVectorEnv(2, str(path), win_reward=7.0, autoreset_mode="SameStep")
    env.reset(seed=1)
    env.step([Action.EAST, Action.STOP])
    observations, rewards, terminated, _, info = env.step([Action.EAST, Action.EAST])

    assert rewards.tolist() == pytest.approx([7.9, 0.9])
    assert terminated.tolist() == [True, False]
    assert info["final_info"]["won"].tolist() == [True, False]
    assert info["final_obs"][0][1].sum() == 0 and info["final_obs"][1] is None
    assert observations[:, 1].sum(axis=(1, 2)).tolist() == [2, 1]


def test_observations_are_not_changed_later():
    env = PacmanVectorEnv(2, "small_2_ghosts")
    observations, _ = env.reset(seed=1)
    before = observations.copy()
    env.step([Action.STOP, Action.STOP])

    assert np.array_equal(observations, before)


def test_can_choose_games():
    env = PacmanVectorEnv(3, "small_2_ghosts")
    single = PacmanEnv("small_2_ghosts")

    def play(game_seed):
        env.reset(options={"game_seed": game_seed})
        return [env.step([Action.STOP] * 3)[0] for _ in range(5)][-1]

    observations = play([7, 8, 7])
    single.reset(options={"game_seed": 8})
    for _ in range(5):
        expected = single.step(Action.STOP)[0]

    assert np.array_equal(observations[0], observations[2])
    assert not np.array_equal(observations[0], observations[1])
    assert np.array_equal(observations[1], expected)
    assert np.array_equal(play(8)[2], expected)


@pytest.mark.filterwarnings("error::UserWarning")
def test_can_be_made_by_name():
    env = gymnasium.make_vec("pacman_ai/Pacman-v0", num_envs=4, layout="small_2_ghosts", jobs=2)
    env = gymnasium.wrappers.vector.RecordEpisodeStatistics(env)
    env.reset(seed=1)

    assert isinstance(env.unwrapped, PacmanVectorEnv)
    assert env.step(env.action_space.sample())[0].shape == (4, 6, 11, 13)


def test_wrong_actions_change_nothing():
    env = PacmanVectorEnv(3, "small_2_ghosts")
    env.reset(seed=1)
    for error, actions in (
        (ValueError, [0, 0, 5]),
        (ValueError, [0, -1, 0]),
        (ValueError, [0, 0]),
        (ValueError, 0),
        (TypeError, [0.5, 0, 0]),
    ):
        with pytest.raises(error):
            env.step(actions)

    after_errors, *_ = env.step([0, 0, 0])
    env.reset(seed=1)
    assert np.array_equal(env.step([0, 0, 0])[0], after_errors)


def test_reports_wrong_settings():
    for options in (
        {"num_envs": 0},
        {"num_envs": 2, "jobs": 0},
        {"num_envs": 2, "ghosts": "friendly"},
        {"num_envs": 2, "autoreset_mode": AutoresetMode.DISABLED},
    ):
        with pytest.raises(ValueError):
            PacmanVectorEnv(**options)
    with pytest.raises(ValueError, match="seeds"):
        PacmanVectorEnv(2).reset(seed=[1])
