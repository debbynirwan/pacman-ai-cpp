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
"""Trains the neural_network Pac-man, and writes it to a file.

It learns from the simulation Pac-man, which rates each possible move by simulating what could happen
next. The network learns to predict from a single look which move is good, so it plays much faster.
From time to time, the players get the network as it is at that moment. This way, it also learns what
to do in the situations into which its own mistakes lead.

It plays on random mazes and on the maps in layout_files, but not on those in layout_files/test.

Install what it needs with: pip install ".[training]"
"""

import argparse
import multiprocessing
import os
import queue
import random
import tempfile
import time
from pathlib import Path

import numpy as np
import torch
from mazes import mirrored_and_rotated, random_maze
from pacman_ai import Game, Pacman, evaluate, layouts
from pacman_ai.env import find_layout
from torch import nn

# What the network sees, see agent/pacman_view.h
PICTURES, WIDTH, ACTIONS, FEATURES, GAME_NUMBERS = 7, 13, 5, 14, 4
VIEW = PICTURES * WIDTH * WIDTH + ACTIONS * FEATURES + GAME_NUMBERS

# What a network with a memory sees after that, see agent/ghost_memory.h
MEMORY_PICTURES, MEMORY_NUMBERS = 4, 3
MEMORY_VIEW = VIEW + MEMORY_PICTURES * WIDTH * WIDTH + MEMORY_NUMBERS

LAYERS = (512, 256)
FIRST_LINE = b"pacman-ai-cpp neural network 1\n"

# Few simulations for each move are enough, because the network learns the average of many moves.
TEACHER = "simulation:futures=12,simulations=1,seed={}"
USUAL_MOVE = "simulation:simulations=0,samples=0"

GHOSTS = ("random", "chase", "ambush", "mixed")
GAMES_PER_PLAYER = 16
LONGEST_GAME = 1000

# How often a game is played by the network instead of its teacher
PLAYED_BY_NETWORK = 0.8

# The usual move of the teacher counts as a little better than the others. Without this, the network
# wavers between moves that are equally safe, and never eats all food.
BONUS = 0.04

# Ratings that differ less than this are almost the same, because few simulations are not exact.
SOFTNESS = 0.1

BATCH = 2048


def make_network(layers=LAYERS, inputs=VIEW):
    sizes = (inputs, *layers)
    modules = []
    for inputs, outputs in zip(sizes, sizes[1:]):
        modules += [nn.Linear(inputs, outputs), nn.ReLU()]

    return nn.Sequential(*modules, nn.Linear(sizes[-1], ACTIONS))


def get_layers(network):
    """Returns the weights (inputs x outputs) and biases of each layer."""
    return [
        (
            layer.weight.detach().cpu().numpy().T.copy(),
            layer.bias.detach().cpu().numpy().copy(),
        )
        for layer in network
        if isinstance(layer, nn.Linear)
    ]


def rate(layers, views):
    """Does the same as the network, but without PyTorch, which is slow for a few views."""
    values = views
    for number, (weights, biases) in enumerate(layers):
        values = values @ weights + biases
        if number < len(layers) - 1:
            values = np.maximum(values, 0)

    return values


def write(network, file_name):
    """Writes the file that agent/neural_network_pacman_impl.h describes."""
    layers = get_layers(network)
    sizes = [layers[0][0].shape[0]] + [len(biases) for _, biases in layers]
    with open(file_name, "wb") as file:
        file.write(FIRST_LINE + " ".join(map(str, sizes)).encode() + b"\n")
        for weights, biases in layers:
            file.write(weights.astype("<f4").tobytes() + biases.astype("<f4").tobytes())


def read(file_name):
    with open(file_name, "rb") as file:
        if file.readline() != FIRST_LINE:
            raise ValueError(f"{file_name} is not a neural network")
        sizes = [int(size) for size in file.readline().split()]
        network = make_network(sizes[1:-1], sizes[0])
        with torch.no_grad():
            for layer in network:
                if isinstance(layer, nn.Linear):
                    inputs, outputs = layer.in_features, layer.out_features
                    weights = np.frombuffer(file.read(4 * inputs * outputs), "<f4")
                    layer.weight.copy_(torch.from_numpy(weights.reshape(inputs, outputs).T.copy()))
                    biases = np.frombuffer(file.read(4 * outputs), "<f4")
                    layer.bias.copy_(torch.from_numpy(biases.copy()))

    return network


def symmetries(inputs=VIEW):
    """What a view and its ratings look like in a mirror or rotated: eight orders of their numbers"""
    numbers = torch.arange(MEMORY_VIEW)
    pictures, features, game, memory, memory_numbers = numbers.split(
        [
            PICTURES * WIDTH * WIDTH,
            ACTIONS * FEATURES,
            GAME_NUMBERS,
            MEMORY_PICTURES * WIDTH * WIDTH,
            MEMORY_NUMBERS,
        ]
    )
    pictures = torch.cat([pictures, memory]).view(-1, WIDTH, WIDTH)
    features = features.view(ACTIONS, FEATURES)

    orders = []
    for transposed in (False, True):
        for upside_down in (False, True):
            for mirrored in (False, True):
                turned = pictures
                actions = [0, 1, 2, 3, 4]  # Stop, north, south, east and west
                if mirrored:
                    turned = turned.flip(2)
                    actions = [actions[i] for i in (0, 1, 2, 4, 3)]
                if upside_down:
                    turned = turned.flip(1)
                    actions = [actions[i] for i in (0, 2, 1, 3, 4)]
                if transposed:
                    turned = turned.transpose(1, 2)
                    actions = [actions[i] for i in (0, 4, 3, 2, 1)]
                order = torch.cat(
                    [
                        turned[:PICTURES].reshape(-1),
                        features[actions].reshape(-1),
                        game,
                        turned[PICTURES:].reshape(-1),
                        memory_numbers,
                    ]
                )
                orders.append((order[:inputs], torch.tensor(actions)))

    return orders


class Player:
    """Plays many games at the same time, and asks the teacher how good each move is."""

    def __init__(self, seed, maps, mazes):
        self.random = random.Random(seed)
        self.maps = maps
        self.mazes = mazes
        self.usual_move = [Pacman(USUAL_MOVE) for _ in range(GAMES_PER_PLAYER)]
        self.games = [self.new_game() for _ in range(GAMES_PER_PLAYER)]
        self.results = []

    def new_game(self):
        layout = self.random.choice(self.maps if self.random.random() < 0.6 else self.mazes)
        # Random ghosts are easier to play against, so play less often against them.
        ghosts = self.random.choice(GHOSTS + GHOSTS[1:])
        teacher = Pacman(TEACHER.format(self.random.randrange(1, 1_000_000)))
        by_network = self.random.random() < PLAYED_BY_NETWORK

        return Game(layout, ghosts, seed=self.random.randrange(2**32)), teacher, by_network

    def play(self, layers):
        """Makes one move in each game. Returns the views, ratings and usual moves."""
        views = np.stack([game.view() for game, _, _ in self.games])
        moves = np.array([teacher.act(game) for game, teacher, _ in self.games])
        ratings = np.stack([teacher.advantages() for _, teacher, _ in self.games])
        usual = np.array([p.act(game) for p, (game, _, _) in zip(self.usual_move, self.games)])

        if layers is not None:
            values = np.where(np.isnan(ratings), -np.inf, rate(layers, views))
            by_network = [by_network for _, _, by_network in self.games]
            moves = np.where(by_network, values.argmax(axis=1), moves)

        for i, (game, _, by_network) in enumerate(self.games):
            game.step(int(moves[i]))
            if game.over or game.ticks >= LONGEST_GAME:
                if by_network and layers is not None:
                    self.results.append(game.won)
                self.games[i] = self.new_game()

        return views.astype(np.float16), ratings.astype(np.float32), usual


def play(seed, maps, mazes, networks, examples):
    """Plays until the process is stopped."""
    player = Player(seed, maps, mazes)
    layers = None
    while True:
        moves = []
        for _ in range(20):
            while not networks.empty():
                layers = networks.get()
            moves.append(player.play(layers))
        examples.put([np.concatenate(part) for part in zip(*moves)] + [player.results])
        player.results = []


class Examples:
    """Remembers the last examples."""

    def __init__(self, capacity):
        self.views = np.zeros((capacity, VIEW), np.float16)
        self.ratings = np.zeros((capacity, ACTIONS), np.float32)
        self.count = 0  # All examples so far

    def add(self, views, ratings, usual):
        ratings[np.arange(len(usual)), usual] += BONUS
        places = np.arange(self.count, self.count + len(usual)) % len(self.views)
        self.views[places] = views
        self.ratings[places] = ratings
        self.count += len(usual)

    def choose(self, size, device):
        places = np.random.randint(0, min(self.count, len(self.views)), size)
        views = torch.from_numpy(self.views[places].astype(np.float32))

        return views.to(device), torch.from_numpy(self.ratings[places]).to(device)


def loss_of(values, ratings):
    """How different the preferences of the network and of its teacher are"""
    impossible = torch.isnan(ratings)
    wanted = torch.softmax((ratings / SOFTNESS).masked_fill(impossible, -1e9), dim=1)
    preferences = torch.log_softmax(values.masked_fill(impossible, -1e9), dim=1)

    return -(wanted * preferences).sum(dim=1).mean()


def fastest_device():
    if torch.cuda.is_available():
        return "cuda"

    return "mps" if torch.backends.mps.is_available() else "cpu"


def write_maps(directory, generator):
    """Writes the files of all maps to train on. Returns the names of the real ones and the mazes."""

    def save(contents, name):
        paths = [str(Path(directory) / f"{name}_{i}.lay") for i in range(len(contents))]
        for path, content in zip(paths, contents):
            Path(path).write_text(content)
        return paths

    maps = []
    for name in training_layouts():
        maps += save(mirrored_and_rotated(Path(find_layout(name)).read_text()), name)

    return maps, save([random_maze(generator) for _ in range(1500)], "maze")


def training_layouts():
    return [name for name in layouts() if "test" not in name]


def train(network, arguments, maps, mazes):
    device = fastest_device()
    network.to(device)
    optimizer = torch.optim.AdamW(network.parameters(), lr=arguments.rate, weight_decay=0.01)
    orders = [(order.to(device), actions.to(device)) for order, actions in symmetries()]

    context = multiprocessing.get_context("spawn")
    new_examples = context.Queue(maxsize=100)
    networks = [context.Queue() for _ in range(arguments.workers)]
    players = [
        context.Process(
            target=play, args=(arguments.seed + i, maps, mazes, own, new_examples), daemon=True
        )
        for i, own in enumerate(networks)
    ]
    for player in players:
        player.start()

    examples = Examples(arguments.examples)
    results = []
    start = sent = reported = time.monotonic()
    done = 0.0
    updates = 0
    while done < 1.0:
        while not new_examples.empty() or examples.count < 4 * BATCH:
            *new, new_results = new_examples.get(timeout=120)
            examples.add(*new)
            results += new_results

        # The network learns less and less from each example towards the end.
        for group in optimizer.param_groups:
            group["lr"] = arguments.rate * min(1.0, 1.5 * (1.0 - done) + 0.01)
        for _ in range(20):
            views, ratings = examples.choose(BATCH, device)
            order, actions = orders[updates % len(orders)]
            loss = loss_of(network(views[:, order]), ratings[:, actions])
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()
            updates += 1

        now = time.monotonic()
        done = (now - start) / (60 * arguments.minutes)
        if now - sent > 5 and (done > 0.05 or arguments.start):
            sent = now
            for own in networks:
                own.put(get_layers(network))
        if now - reported > 60:
            reported = now
            won = f", wins {100 * np.mean(results):.0f}% of {len(results)} games" if results else ""
            print(
                f"{(now - start) / 60:.0f} minutes: {examples.count} examples, {updates} updates, "
                f"loss {loss.item():.3f}{won}",
                flush=True,
            )
            results = []

    for player, own in zip(players, networks):
        player.terminate()
        own.cancel_join_thread()  # Nobody reads the last networks anymore.


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("network", help="the file to write")
    parser.add_argument("--start", help="improve the network in this file")
    parser.add_argument("--minutes", type=float, default=40)
    parser.add_argument("--workers", type=int, default=os.cpu_count(), help="how many processes play")
    parser.add_argument("--examples", type=int, default=1_000_000, help="how many to remember")
    parser.add_argument("--rate", type=float, default=0.001, help="how fast it learns")
    parser.add_argument("--games", type=int, default=100, help="for each test at the end")
    parser.add_argument("--seed", type=int, default=1)
    arguments = parser.parse_args()

    os.environ.setdefault("OMP_NUM_THREADS", "1")  # For the players
    torch.manual_seed(arguments.seed)
    np.random.seed(arguments.seed)
    generator = random.Random(arguments.seed)
    network = read(arguments.start) if arguments.start else make_network()

    with tempfile.TemporaryDirectory() as directory:
        train(network, arguments, *write_maps(directory, generator))

    write(network, arguments.network)
    for name in training_layouts():
        for ghosts in GHOSTS:
            pacman = f"neural_network:network={arguments.network}"
            won = evaluate(pacman, name, ghosts=ghosts, games=arguments.games)
            print(f"wins {won} on {name} against {ghosts} ghosts", flush=True)


if __name__ == "__main__":
    main()
