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
"""Random mazes to train on, so that a network does not only learn a few maps by heart."""

DIRECTIONS = ((1, 0), (-1, 0), (0, 1), (0, -1))


def random_maze(rng):
    """Makes a maze of random size with a random number of ghosts, food and capsules."""
    columns, rows = rng.randrange(5, 14), rng.randrange(4, 8)
    width, height = 2 * columns + 1, 2 * rows + 1
    maze = [["%"] * width for _ in range(height)]

    def neighbors(x, y):
        return [(x + dx, y + dy) for dx, dy in DIRECTIONS]

    def inside(x, y):
        return 0 < x < width - 1 and 0 < y < height - 1

    # Dig corridors until they lead to every second field.
    maze[1][1] = " "
    path = [(1, 1)]
    while path:
        x, y = path[-1]
        new = [
            (dx, dy)
            for dx, dy in DIRECTIONS
            if inside(x + 2 * dx, y + 2 * dy) and maze[y + 2 * dy][x + 2 * dx] == "%"
        ]
        if not new:
            path.pop()
            continue
        dx, dy = rng.choice(new)
        maze[y + dy][x + dx] = maze[y + 2 * dy][x + 2 * dx] = " "
        path.append((x + 2 * dx, y + 2 * dy))

    # Pac-man cannot survive in many dead ends, so open most of them.
    kept_dead_ends = 0.3 * rng.random()
    for y in range(1, height, 2):
        for x in range(1, width, 2):
            walls = [(a, b) for a, b in neighbors(x, y) if maze[b][a] == "%"]
            inner_walls = [wall for wall in walls if inside(*wall)]
            if len(walls) == 3 and inner_walls and rng.random() > kept_dead_ends:
                a, b = rng.choice(inner_walls)
                maze[b][a] = " "

    # Open some more walls between corridors.
    for _ in range(rng.randrange(columns * rows // 3)):
        x, y = rng.randrange(1, width - 1), rng.randrange(1, height - 1)
        if (x + y) % 2 == 1:
            maze[y][x] = " "

    free = [(x, y) for y in range(height) for x in range(width) if maze[y][x] == " "]
    rng.shuffle(free)

    def put(what, places):
        for x, y in places:
            maze[y][x] = what
            free.remove((x, y))

    pacman = free[0]
    put("P", [pacman])
    far_away = [(x, y) for x, y in free if abs(x - pacman[0]) + abs(y - pacman[1]) >= 6]
    put("G", far_away[: rng.randrange(1, 6)])
    put("o", free[: rng.randrange(9)])
    food = rng.choice([0.1, 0.3, 1, 1, 1])
    put(".", free[:1] + [place for place in free[1:] if rng.random() < food])

    return "".join("".join(row) + "\n" for row in maze)


def mirrored_and_rotated(layout):
    """Returns the up to eight different maps that look like this one in a mirror or rotated."""
    rows = layout.strip("\n").split("\n")
    maps = set()
    for turned in (rows, ["".join(column) for column in zip(*rows)]):
        for upside_down in (turned, turned[::-1]):
            for mirrored in (upside_down, [row[::-1] for row in upside_down]):
                maps.add("\n".join(mirrored) + "\n")

    return sorted(maps)
