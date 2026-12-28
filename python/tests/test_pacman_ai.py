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
import copy
import os
import subprocess

import gymnasium
import numpy as np
import pacman_ai
import pytest
from gymnasium.utils.env_checker import check_env
from pacman_ai import Action, Game, Memory, Pacman, PacmanEnv, evaluate
from pacman_ai.env import find_layout

WALLS, FOOD, CAPSULES, PACMAN, GHOSTS, SCARED_GHOSTS = range(6)


@pytest.fixture
def layout(tmp_path):
    def write(text):
        path = tmp_path / "test.lay"
        path.write_text(text)
        return str(path)

    return write


@pytest.mark.filterwarnings("error::UserWarning")
@pytest.mark.parametrize("name", pacman_ai.layouts())
def test_follows_the_rules_of_gymnasium(name):
    check_env(PacmanEnv(name, "mixed", render_mode="ansi"), skip_render_check=True)


def test_can_be_made_by_name():
    env = gymnasium.make("pacman_ai/Pacman-v0", layout="small_2_ghosts", ghosts="chase:skill=0.5")
    observation, info = env.reset(seed=1)

    assert observation.shape == env.observation_space.shape
    assert info["score"] == 0


def test_observation_shows_the_map(layout):
    env = PacmanEnv(layout("%%%%%%\n%P. o%\n%   G%\n%%%%%%\n"), render_mode="ansi")
    observation, _ = env.reset(seed=1)

    assert observation.shape == (6, 4, 6)
    assert observation[WALLS].sum() == 16
    assert np.argwhere(observation[FOOD]).tolist() == [[1, 2]]
    assert np.argwhere(observation[CAPSULES]).tolist() == [[1, 4]]
    assert np.argwhere(observation[PACMAN]).tolist() == [[1, 1]]
    assert np.argwhere(observation[GHOSTS]).tolist() == [[2, 4]]
    assert observation[SCARED_GHOSTS].sum() == 0
    assert env.render() == "%%%%%%\n%P. o%\n%   G%\n%%%%%%\n"


def test_actions_move_pacman(layout):
    game = Game(layout("%%%%%\n%   %\n% P %\n%  .%\n%%%%%\n"))
    for action, position in [
        (Action.NORTH, (2, 1)),
        (Action.WEST, (1, 1)),
        (Action.WEST, (1, 1)),  # There is a wall.
        (Action.SOUTH, (1, 2)),
        (Action.EAST, (2, 2)),
        (Action.STOP, (2, 2)),
    ]:
        game.step(action)
        assert game.pacman == position
    assert game.ticks == 6


def test_mask_tells_what_is_blocked(layout):
    env = PacmanEnv(layout("%%%%%\n%P .%\n% %%%\n%%%%%\n"))
    _, info = env.reset(seed=1)

    assert info["action_mask"].tolist() == [True, False, True, True, False]
    assert env.action_masks().tolist() == info["action_mask"].tolist()


def test_rewards(layout):
    env = PacmanEnv(layout("%%%%%\n%P..%\n%%%%%\n"), win_reward=7.0)
    env.reset(seed=1)
    _, reward, terminated, _, _ = env.step(Action.EAST)
    assert reward == pytest.approx(0.9)
    assert not terminated
    _, reward, terminated, truncated, info = env.step(Action.EAST)
    assert reward == pytest.approx(7.9)
    assert terminated and not truncated and info["won"]
    with pytest.raises(RuntimeError, match="reset"):
        env.step(Action.EAST)

    env = PacmanEnv(layout("%%%%%\n%PG.%\n%%%%%\n"), lose_reward=-9.0)
    env.reset(seed=1)
    _, reward, terminated, _, info = env.step(Action.EAST)
    assert reward == pytest.approx(-9.1)
    assert terminated and not info["won"]


def test_long_games_are_truncated(layout):
    env = PacmanEnv(layout("%%%%%\n%P .%\n%%%%%\n"), max_steps=3)
    env.reset(seed=1)
    truncated = [env.step(Action.STOP)[3] for _ in range(3)]

    assert truncated == [False, False, True]


def test_capsules_scare_ghosts(layout):
    game = Game(layout("%%%%%%%\n%Po  .%\n%%%%%%%\n%G    %\n%%%%%%%\n"), scared_ticks=4)
    game.step(Action.EAST)
    left = []
    while game.observation()[SCARED_GHOSTS].any():
        left.append(float(game.observation()[SCARED_GHOSTS].max()))
        assert game.observation()[GHOSTS].sum() == 0
        assert "S" in str(game)
        game.step(Action.STOP)

    assert left == [1.0, 0.75, 0.5, 0.25]
    assert game.observation()[GHOSTS].sum() == 1


def test_pacman_can_have_limited_sight(layout):
    path = layout("%%%%%%%%\n%P  G .%\n%%%%%%%%\n")
    for sight, seen in ((None, 1), (3, 1), (2, 0)):
        game = Game(path, sight=sight)
        env = PacmanEnv(path, sight=sight)
        observation, _ = env.reset(seed=1)

        assert game.observation()[GHOSTS].sum() == seen
        assert observation[GHOSTS].sum() == seen
        assert game.view()[3 * 13 * 13 : 4 * 13 * 13].sum() == seen
        assert len(game.ghosts) == 1

    results = [
        evaluate("nearest_food", "small_2_ghosts", ghosts="chase", games=30, sight=sight)
        for sight in (None, 0)
    ]
    assert results[0].won > results[1].won


def test_view_is_centered_on_pacman():
    game = Game(find_layout("small_2_ghosts"))
    view = game.view()

    assert view.dtype == np.float32
    walls = view[: 13 * 13].reshape(13, 13)
    blocked = [walls[5, 6], walls[7, 6], walls[6, 7], walls[6, 5]]
    assert [not wall for wall in blocked] == game.action_mask()[1:].tolist()


def test_memory_shows_hidden_ghosts(layout):
    path = layout("%%%%%%%%\n%P  G .%\n%%%%%%%%\n")
    game = Game(path, sight=1)
    memory = Memory()
    view = memory.view(game)
    without = game.view()
    assert np.array_equal(view[: len(without)], without)

    # Pac-man is in the center, and the ghost starts three steps to the right.
    places = view[len(without) :][: 13 * 13].reshape(13, 13)
    assert np.argwhere(places).tolist() == [[6, 9]]
    game.step(Action.STOP)
    places = memory.view(game)[len(without) :][: 13 * 13].reshape(13, 13)
    assert np.argwhere(places).tolist() == [[6, 8], [6, 10]]

    # It forgets everything in a new game.
    game.reset(2)
    assert np.array_equal(memory.view(game), view)


def test_views_can_show_everything(layout):
    path = layout("%%%%%%%%\n%P  G .%\n%%%%%%%%\n")
    limited = Game(path, sight=1)
    expected = Game(path).view()

    assert limited.sight == 1
    assert Game(path).sight is None
    assert not np.array_equal(limited.view(), expected)
    assert np.array_equal(limited.view(see_all=True), expected)


def test_simulation_rates_actions():
    game = Game(find_layout("small_2_ghosts"))
    pacman = Pacman("simulation")
    pacman.act(game)

    advantages = pacman.advantages()
    assert np.nanmax(advantages) >= 0
    assert np.isnan(advantages).tolist() == (~game.action_mask()).tolist()
    with pytest.raises(ValueError):
        Pacman("tfd").advantages()


def test_same_seed_gives_same_game():
    def play(seed, game_seed=None):
        env = PacmanEnv("medium_5_ghosts")
        env.reset(seed=seed, options=game_seed and {"game_seed": game_seed})
        ghosts = []
        for _ in range(5):
            env.step(Action.STOP)
            ghosts.append(env.game.ghosts)
        return ghosts

    assert play(1) == play(1)
    assert play(1) != play(2)
    assert play(1, game_seed=5) == play(2, game_seed=5)


def play_on(game, steps=40):
    """What happens if Pac-man walks around in circles from now on"""
    states = []
    for step in range(steps):
        if game.over:
            break
        game.step(1 + step % 4)
        states.append((str(game), game.score, game.ticks, game.won, game.lost))
    return states


@pytest.mark.parametrize("ghosts", pacman_ai.ghost_names())
@pytest.mark.parametrize("make_copy", [Game.copy, copy.copy, copy.deepcopy])
def test_copies_continue_in_the_same_way(ghosts, make_copy):
    game = Game(find_layout("medium_5_ghosts"), ghosts, seed=3, sight=4)
    play_on(game, 6)
    before = str(game)
    same = make_copy(game)
    others = [game.copy(seed) for seed in (1, 1, 2)]

    # They do not change each other, even if they are played in turns.
    assert str(same) == before and same.ticks == 6
    after = play_on(same)
    assert str(game) == before and game.ticks == 6
    futures = [play_on(other) for other in others]
    assert futures[0] == futures[1] != futures[2]
    assert after not in futures
    assert play_on(game) == after

    # A copy can also start again.
    game.reset(9)
    same.reset(9)
    assert play_on(same) == play_on(game)


def test_copies_outlive_the_original():
    game = Game(find_layout("small_2_ghosts"), "learned", seed=1)
    expected = play_on(game.copy())
    same = game.copy()
    del game

    assert play_on(same) == expected


def test_environments_can_be_copied():
    env = PacmanEnv("small_2_ghosts", "mixed")
    env.reset(seed=1)
    same = copy.deepcopy(env)
    for action in (1, 2, 3):
        assert env.step(action)[1] == same.step(action)[1]
    assert env.game.ghosts == same.game.ghosts
    env.reset()
    same.reset()
    env.step(0)
    same.step(0)
    assert env.game.ghosts == same.game.ghosts


def test_pacman_notices_copies():
    game = Game(find_layout("small_2_ghosts"), "chase", seed=2)
    pacman = Pacman("simulation:simulations=30")
    pacman.act(game)

    # It starts again, so that it thinks the same as one that has not played before.
    new = Pacman("simulation:simulations=30")
    assert pacman.act(game.copy()) == new.act(game)
    assert np.array_equal(pacman.advantages(), new.advantages(), equal_nan=True)


@pytest.mark.parametrize("name", pacman_ai.pacman_names())
def test_built_in_pacmen_can_play(name):
    assert evaluate(name, "small_2_ghosts", games=2).games == 2


def test_built_in_pacmen_notice_new_games():
    pacman = Pacman("simulation:simulations=30")
    game = Game(pacman_ai.env.find_layout("small_2_ghosts"), "chase")

    def play():
        game.reset(3)
        actions = []
        while not game.over and game.ticks < 60:
            actions.append(pacman.act(game))
            game.step(actions[-1])
        return actions

    assert play() == play()


@pytest.mark.skipif("PACMAN_COMPARE" not in os.environ, reason="needs the command line tool")
@pytest.mark.parametrize("name", ["nearest_food", "planning_graph", "tfd"])
def test_evaluation_is_the_same_as_in_the_command_line_tool(name):
    layout = pacman_ai.env.find_layout("medium_5_ghosts")
    command = [os.environ["PACMAN_COMPARE"], "-n", "100", "-g", "mixed", layout, name]
    output = subprocess.run(command, capture_output=True, check=True, text=True).stdout

    assert str(evaluate(name, ghosts="mixed", games=100)).replace("%", "") in output


def test_evaluates_own_policies():
    seen = []

    def go_somewhere(observation, action_mask):
        seen.append(observation.shape)
        return int(np.flatnonzero(action_mask)[-1])

    result = evaluate(go_somewhere, "small_2_ghosts", games=3)
    assert result.games == 3
    assert set(seen) == {(6, 11, 13)}


def test_reports_wrong_names():
    with pytest.raises(FileNotFoundError, match="small_2_ghosts"):
        PacmanEnv("nowhere")
    with pytest.raises(ValueError, match="choose one of"):
        PacmanEnv(ghosts="friendly")
    with pytest.raises(ValueError, match="skill"):
        PacmanEnv(ghosts="chase:skil=1")
    with pytest.raises(ValueError, match="nearest_food"):
        Pacman("unknown")
    with pytest.raises(ValueError, match="render mode"):
        PacmanEnv(render_mode="hologram")
    with pytest.raises(ValueError, match="from 0 to 4"):
        PacmanEnv().game.step(5)
    with pytest.raises(ValueError, match="games"):
        evaluate("tfd", games=0)
