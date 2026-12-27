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
"""Trains the memory Pac-man, which has limited sight, and writes its neural network to a file.

It learns from the neural_network Pac-man, which sees all ghosts here and says which move is good.
The new network does not see them all, and has to find out from its memory what the other one would
do. It plays all games itself, so that it learns what to do after its own mistakes.

It starts as a copy of the other network that also gets the memory, but does not know yet what it
means. It plays on the same maps, see train_neural_network.py.

Its teacher cannot show it what to do when nobody knows where the ghosts are. It finds this out by
itself afterwards, see improve_memory_network.py.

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
from pacman_ai import Game, Memory, evaluate
from torch import nn
from train_neural_network import (
    ACTIONS,
    BATCH,
    GHOSTS,
    LONGEST_GAME,
    MEMORY_VIEW,
    VIEW,
    fastest_device,
    get_layers,
    make_network,
    rate,
    read,
    symmetries,
    training_layouts,
    write,
    write_maps,
)

SIGHTS = (1, 1, 2, 3, 5, None)
GAMES_PER_PLAYER = 48

# Often several moves are almost equally good. A larger number makes it more important to find the
# best one, instead of just knowing that they are similar.
SHARPNESS = 5.0


def with_memory(network):
    """The same network with more inputs, which do not change anything before it is trained"""
    layers = [layer for layer in network if isinstance(layer, nn.Linear)]
    larger = make_network([layer.out_features for layer in layers[:-1]], MEMORY_VIEW)
    weights = torch.zeros(layers[0].out_features, MEMORY_VIEW)
    weights[:, :VIEW] = layers[0].weight.detach()
    larger.load_state_dict({**network.state_dict(), "0.weight": weights})

    return larger


def new_game(generator, maps, mazes):
    layout = generator.choice(maps if generator.random() < 0.6 else mazes)
    ghosts = generator.choice(GHOSTS + GHOSTS[1:])
    seed = generator.randrange(2**32)

    return Game(layout, ghosts, seed=seed, sight=generator.choice(SIGHTS))


class Player:
    """Plays many games at the same time."""

    def __init__(self, seed, maps, mazes, teacher):
        self.choices = (random.Random(seed), maps, mazes)
        self.teacher = teacher
        self.games = [new_game(*self.choices) for _ in range(GAMES_PER_PLAYER)]
        self.memories = [Memory() for _ in self.games]
        self.results = []

    def play(self, layers):
        """Makes one move in each game. Returns the views and what the teacher thinks about them."""
        views = np.stack([m.view(game) for m, game in zip(self.memories, self.games)])
        possible = np.stack([game.action_mask() for game in self.games])
        ratings = rate(self.teacher, np.stack([game.view(see_all=True) for game in self.games]))

        moves = np.where(possible, rate(layers, views), -np.inf).argmax(axis=1)
        for i, game in enumerate(self.games):
            game.step(int(moves[i]))
            if game.over or game.ticks >= LONGEST_GAME:
                self.results.append(game.won)
                self.games[i] = new_game(*self.choices)

        return views.astype(np.float16), np.where(possible, ratings, np.nan).astype(np.float32)


def play(seed, maps, mazes, teacher, networks, examples):
    """Plays until the process is stopped."""
    player = Player(seed, maps, mazes, teacher)
    layers = networks.get()
    while True:
        moves = []
        for _ in range(12):
            while not networks.empty():
                layers = networks.get()
            moves.append(player.play(layers))
        examples.put([np.concatenate(part) for part in zip(*moves)] + [player.results])
        player.results = []


def loss_of(values, ratings):
    """How different the preferences of the network and of its teacher are"""
    impossible = torch.isnan(ratings)
    wanted = torch.log_softmax((SHARPNESS * ratings).masked_fill(impossible, -1e9), dim=1)
    preferences = torch.log_softmax((SHARPNESS * values).masked_fill(impossible, -1e9), dim=1)
    difference = wanted.clamp(min=-50) - preferences.clamp(min=-50)

    return (wanted.exp() * difference).sum(dim=1).mean()


def train(network, teacher, arguments, maps, mazes):
    device = fastest_device()
    network.to(device)
    optimizer = torch.optim.AdamW(network.parameters(), lr=arguments.rate, weight_decay=0.01)
    orders = [(order.to(device), actions.to(device)) for order, actions in symmetries(MEMORY_VIEW)]

    context = multiprocessing.get_context("spawn")
    new_examples = context.Queue(maxsize=40)
    networks = [context.Queue() for _ in range(arguments.workers)]
    players = [
        context.Process(
            target=play,
            args=(arguments.seed + i, maps, mazes, get_layers(teacher), own, new_examples),
            daemon=True,
        )
        for i, own in enumerate(networks)
    ]
    for player, own in zip(players, networks):
        own.put(get_layers(network))
        player.start()

    all_views = np.zeros((arguments.examples, MEMORY_VIEW), np.float16)
    all_ratings = np.zeros((arguments.examples, ACTIONS), np.float32)
    count = updates = 0
    results = []
    start = sent = reported = time.monotonic()
    done = 0.0
    while done < 1.0:
        while not new_examples.empty() or count < 10 * BATCH:
            views, ratings, new_results = new_examples.get(timeout=300)
            places = np.arange(count, count + len(views)) % arguments.examples
            all_views[places] = views
            all_ratings[places] = ratings
            count += len(views)
            results += new_results

        # The network learns less and less from each example towards the end.
        for group in optimizer.param_groups:
            group["lr"] = arguments.rate * min(1.0, 1.5 * (1.0 - done) + 0.01)
        for _ in range(20):
            places = np.random.randint(0, min(count, arguments.examples), BATCH)
            views = torch.from_numpy(all_views[places].astype(np.float32)).to(device)
            ratings = torch.from_numpy(all_ratings[places]).to(device)
            order, actions = orders[updates % len(orders)]
            loss = loss_of(network(views[:, order]), ratings[:, actions])
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()
            updates += 1

        now = time.monotonic()
        done = (now - start) / (60 * arguments.minutes)
        if now - sent > 5:
            sent = now
            for own in networks:
                own.put(get_layers(network))
        if now - reported > 60:
            reported = now
            won = f", wins {100 * np.mean(results):.0f}% of {len(results)} games" if results else ""
            print(
                f"{(now - start) / 60:.0f} minutes: {count} examples, {updates} updates, "
                f"loss {loss.item():.3f}{won}",
                flush=True,
            )
            results = []

    for player, own in zip(players, networks):
        player.terminate()
        own.cancel_join_thread()  # Nobody reads the last networks anymore.


def show_results(file, games):
    pacman = f"memory:network={file}"
    for sight in (None, 3, 1):
        for name in training_layouts():
            won = evaluate(pacman, name, ghosts="mixed", games=games, sight=sight)
            sees = "all ghosts" if sight is None else f"ghosts up to {sight} steps away"
            print(f"wins {won} on {name} against mixed ghosts, seeing {sees}", flush=True)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("teacher", help="the file with the network of the neural_network Pac-man")
    parser.add_argument("network", help="the file to write")
    parser.add_argument("--start", help="improve the network in this file")
    parser.add_argument("--minutes", type=float, default=30)
    parser.add_argument("--workers", type=int, default=os.cpu_count(), help="how many play")
    parser.add_argument("--examples", type=int, default=1_000_000, help="how many to remember")
    parser.add_argument("--rate", type=float, default=0.0005, help="how fast it learns")
    parser.add_argument("--games", type=int, default=100, help="for each test at the end")
    parser.add_argument("--seed", type=int, default=1)
    arguments = parser.parse_args()

    os.environ.setdefault("OMP_NUM_THREADS", "1")  # For the players
    torch.manual_seed(arguments.seed)
    np.random.seed(arguments.seed)
    teacher = read(arguments.teacher)
    network = read(arguments.start) if arguments.start else with_memory(teacher)

    with tempfile.TemporaryDirectory() as directory:
        maps, mazes = write_maps(directory, random.Random(arguments.seed))
        train(network, teacher, arguments, maps, mazes)

    write(network, arguments.network)
    show_results(arguments.network, arguments.games)


if __name__ == "__main__":
    main()
