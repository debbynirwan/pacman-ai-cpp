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
"""Lets the memory Pac-man learn from its own wins and losses. Writes its new network to a file.

Start with a network from train_memory_network.py. It already plays well, but its teacher saw all
ghosts, and so it does not know how careful to be when it cannot know where they are. Here nobody
tells it what to do. It plays many games, and makes those moves more likely after which the game
went better than expected (proximal policy optimization, https://arxiv.org/abs/1707.06347).

A second network, the critic, learns what to expect. It sees all ghosts, which makes its judgement
better. This is fair, because it is only used for training.

It plays on the same maps as before, see train_neural_network.py.

Install what it needs with: pip install ".[training]"
"""

import argparse
import multiprocessing
import os
import random
import tempfile
import time

import numpy as np
import torch
from pacman_ai import Memory
from torch import nn
from train_memory_network import new_game, show_results
from train_neural_network import (
    LONGEST_GAME,
    MEMORY_VIEW,
    VIEW,
    fastest_device,
    get_layers,
    rate,
    read,
    write,
    write_maps,
)

GAMES_PER_PLAYER = 48
MOVES = 128  # in each game, before the networks learn from them
BATCH = 6144
EPOCHS = 3
CRITIC_FIRST = 6  # How often only the critic learns at the start

# The network rates moves, and good ones are often only a little better. It almost always makes the
# best one if the ratings are multiplied by this, but still tries others.
DECISIVENESS = 20.0

# What counts: mostly to win and not to be caught
WON, LOST, FOOD, MOVE = 1.0, -1.0, 0.005, -0.0005

DISCOUNT = 0.995  # How much less it counts what happens one move later
SMOOTHING = 0.95  # The lambda of generalized advantage estimation
LARGEST_CHANGE = 0.15  # of the probability of a move, before new games are played
CURIOSITY = 0.003


class Player:
    """Plays many games at the same time."""

    def __init__(self, seed, maps, mazes):
        self.numbers = np.random.default_rng(seed)
        self.choices = (random.Random(seed), maps, mazes)
        self.games = [new_game(*self.choices) for _ in range(GAMES_PER_PLAYER)]
        self.memories = [Memory() for _ in self.games]
        self.look()

    def look(self):
        # The critic also gets what Pac-man would see with unlimited sight.
        self.views = np.stack(
            [
                np.concatenate([memory.view(game), game.view(see_all=True)])
                for memory, game in zip(self.memories, self.games)
            ]
        ).astype(np.float16)
        self.possible = np.stack([game.action_mask() for game in self.games])

    def play(self, layers):
        """Makes one move in each game. Returns everything that is needed to learn from it."""
        views, possible = self.views, self.possible
        ratings = DECISIVENESS * rate(layers, views[:, :MEMORY_VIEW].astype(np.float32))
        ratings = np.where(possible, ratings, -np.inf)
        probabilities = np.exp(ratings - ratings.max(axis=1, keepdims=True))
        probabilities /= probabilities.sum(axis=1, keepdims=True)
        limits = self.numbers.random((len(self.games), 1)) * 0.999999
        moves = (probabilities.cumsum(axis=1) > limits).argmax(axis=1)
        chosen = np.log(probabilities[np.arange(len(moves)), moves])

        rewards = np.zeros(len(moves), np.float32)
        over = np.zeros(len(moves), bool)
        results = []
        for i, game in enumerate(self.games):
            food = game.food_left
            game.step(int(moves[i]))
            rewards[i] = MOVE + FOOD * (food - game.food_left) + WON * game.won + LOST * game.lost
            over[i] = game.over or game.ticks >= LONGEST_GAME
            if over[i]:
                results.append((game.sight, game.won))
                self.games[i] = new_game(*self.choices)
        self.look()

        return (views, possible, moves, chosen.astype(np.float32), rewards, over), results


def play(seed, maps, mazes, connection):
    """Plays whenever it gets a network."""
    player = Player(seed, maps, mazes)
    while True:
        layers = connection.recv()
        moves = []
        results = []
        for _ in range(MOVES):
            move, new_results = player.play(layers)
            moves.append(move)
            results += new_results
        connection.send(([np.stack(part) for part in zip(*moves)], player.views, results))


def advantages_of(rewards, over, values):
    """How much better than expected the game went after each move. There is one more value than
    moves, because the last one tells what to expect after the last move."""
    advantages = torch.zeros_like(rewards)
    later = torch.zeros_like(rewards[0])
    for i in reversed(range(len(rewards))):
        goes_on = (~over[i]).float()
        surprise = rewards[i] + DISCOUNT * goes_on * values[i + 1] - values[i]
        later = surprise + DISCOUNT * SMOOTHING * goes_on * later
        advantages[i] = later

    return advantages


def make_critic():
    return nn.Sequential(
        nn.Linear(MEMORY_VIEW + VIEW, 256),
        nn.ReLU(),
        nn.Linear(256, 128),
        nn.ReLU(),
        nn.Linear(128, 1),
    )


def loss_of(ratings, possible, moves, chosen, advantages):
    """Small if good moves became more likely, but it does not help to change too much at once."""
    logarithms = torch.log_softmax((DECISIVENESS * ratings).masked_fill(~possible, -1e9), dim=1)
    ratio = (logarithms.gather(1, moves[:, None])[:, 0] - chosen).exp()
    limited = ratio.clamp(1 - LARGEST_CHANGE, 1 + LARGEST_CHANGE)
    entropy = -(logarithms.exp() * logarithms.clamp(min=-50)).sum(dim=1).mean()

    return -torch.min(ratio * advantages, limited * advantages).mean() - CURIOSITY * entropy


def rate_in_parts(critic, views, device):
    with torch.no_grad():
        parts = [critic(part.to(device).float())[:, 0].cpu() for part in views.split(4 * BATCH)]

    return torch.cat(parts)


def train(network, arguments, maps, mazes):
    device = fastest_device()
    network.to(device)
    critic = make_critic().to(device)
    optimizer = torch.optim.Adam(network.parameters(), lr=arguments.rate, eps=1e-5)
    critic_optimizer = torch.optim.Adam(critic.parameters(), lr=0.0005, eps=1e-5)

    context = multiprocessing.get_context("spawn")
    connections = []
    players = []
    for i in range(arguments.workers):
        connection, other_end = context.Pipe()
        seed = 1000 * arguments.seed + i
        player = context.Process(target=play, args=(seed, maps, mazes, other_end), daemon=True)
        player.start()
        connections.append(connection)
        players.append(player)

    results = []
    rounds = count = 0
    start = reported = time.monotonic()
    done = 0.0
    while done < 1.0:
        layers = get_layers(network)
        for connection in connections:
            connection.send(layers)
        played = [connection.recv() for connection in connections]
        for part in played:
            results += part[2]
        views, possible, moves, chosen, rewards, over = (
            torch.from_numpy(np.concatenate([part[0][i] for part in played], axis=1))
            for i in range(6)
        )
        last_views = torch.from_numpy(np.concatenate([part[1] for part in played]))

        values = rate_in_parts(critic, torch.cat([views, last_views[None]]).flatten(0, 1), device)
        values = values.view(MOVES + 1, -1)
        advantages = advantages_of(rewards, over, values)
        wanted = (advantages + values[:-1]).flatten().to(device)
        advantages = ((advantages - advantages.mean()) / advantages.std()).flatten().to(device)
        views = views.flatten(0, 1).to(device)
        possible = possible.flatten(0, 1).to(device)
        moves = moves.flatten().to(device)
        chosen = chosen.flatten().to(device)

        # The network changes less and less towards the end.
        for group in optimizer.param_groups:
            group["lr"] = arguments.rate * min(1.0, 1.5 * (1.0 - done) + 0.02)
        for _ in range(EPOCHS):
            for some in torch.randperm(len(moves), device=device).split(BATCH):
                seen = views[some].float()
                critic_loss = (critic(seen)[:, 0] - wanted[some]).pow(2).mean()
                critic_optimizer.zero_grad()
                critic_loss.backward()
                critic_optimizer.step()
                if rounds < CRITIC_FIRST:
                    continue

                ratings = network(seen[:, :MEMORY_VIEW])
                loss = loss_of(
                    ratings, possible[some], moves[some], chosen[some], advantages[some]
                )
                optimizer.zero_grad()
                loss.backward()
                nn.utils.clip_grad_norm_(network.parameters(), 0.5)
                optimizer.step()

        rounds += 1
        count += len(moves)
        now = time.monotonic()
        done = (now - start) / (60 * arguments.minutes)
        if now - reported > 60:
            reported = now
            near = [won for sight, won in results if sight is not None and sight <= 3]
            print(
                f"{(now - start) / 60:.0f} minutes: {count} moves, "
                f"wins {100 * np.mean([won for _, won in results]):.0f}% of {len(results)} games, "
                f"{100 * np.mean(near):.0f}% if it sees up to 3 steps",
                flush=True,
            )
            results = []

    for player in players:
        player.terminate()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("start", help="the file with the network to improve")
    parser.add_argument("network", help="the file to write")
    parser.add_argument("--minutes", type=float, default=60)
    parser.add_argument("--workers", type=int, default=os.cpu_count(), help="how many play")
    parser.add_argument("--rate", type=float, default=0.0001, help="how fast it learns")
    parser.add_argument("--games", type=int, default=100, help="for each test at the end")
    parser.add_argument("--seed", type=int, default=1)
    arguments = parser.parse_args()

    os.environ.setdefault("OMP_NUM_THREADS", "1")  # For the players
    torch.manual_seed(arguments.seed)
    network = read(arguments.start)

    with tempfile.TemporaryDirectory() as directory:
        maps, mazes = write_maps(directory, random.Random(arguments.seed))
        train(network, arguments, maps, mazes)

    write(network, arguments.network)
    show_results(arguments.network, arguments.games)


if __name__ == "__main__":
    main()
