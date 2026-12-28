[![CI](https://github.com/debbynirwan/pacman-ai-cpp/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/debbynirwan/pacman-ai-cpp/actions/workflows/ci.yml)
# pacman-ai-cpp
Pac-man AI Framework written in c++17.

This framework can be used to evaluate AI Planning algorithms. All you need to do is write your pac-man implementation and provide a layout file.

More importantly, this framework can be used to learn AI Planning algorithms by writing their implementation in C++.

![pacman-ai-cpp](main/resources/pacman_screenshot.png)

## Related project
This project is inspired by [The Pac-Man Projects](https://web.archive.org/web/2023/http://ai.berkeley.edu/project_overview.html) of UC Berkeley.

# How to build and run the application
## Dependencies
To build the project you need to install the following dependencies:
* Compiler that supports C++17
* CMake 3.16 or newer
* clang-tidy (optional, for linter)
* Qt6 or Qt5 (for display)
* GTest (for building unit tests)
* spdlog (for logging)
* yaml-cpp (for configs)
* [tfd_cpp](https://github.com/debbynirwan/tfd_cpp) (for the `tfd` Pac-man). CMake downloads it if it is not installed, which requires git.

## Use docker container
The easiest way for you is to use the docker container to build and run the pacman-ai-cpp application.
After installing docker on your system, you can run the following command to build the docker image:

    docker build --tag pacman-ai-cpp:latest --file Dockerfile . 

### Starting container
To build the software, start your container at the root of the project by executing ```./setup.sh```.
It supports both Linux and Mac OS.

#### Using Docker container on Mac OS
If you are using the docker container on Mac OS, you must install [xquartz](https://www.xquartz.org/) before executing ```./setup.sh```. It is required to run GUI applications on containers. In the settings of XQuartz, under Security, turn on "Allow connections from network clients" and restart it.

In the container shell, you can then build and run the application as described below.

If you modify config or layout files, you have to execute ```cmake ..``` to copy them to the build directory.


## Build
To build the application, from the root directory, execute:

     mkdir build && cd build
     cmake ..
     make

This makes an optimized build. To debug it, execute ```cmake -DCMAKE_BUILD_TYPE=Debug ..``` instead. The `simulation` Pac-man then has less time to simulate, and plays worse.

To run the unit tests, execute ```ctest``` in the same directory.

Without Qt and spdlog, you can still build the command line tools to [train](#train-it-yourself) and [compare](#compare-pac-men) Pac-men. Execute ```cmake -DBUILD_DISPLAY=OFF ..``` instead.

To also run clang-tidy and treat its warnings as errors, execute ```cmake -DENABLE_CLANG_TIDY=ON ..``` instead.

# Examples
This framework comes with eight Pac-men:
* `random`, see [random_pacman_impl.cpp](agent/random_pacman_impl.cpp). It simply checks the state of the world, get possible actions (not blocked by walls) and randomly chooses one.
* `nearest_food`, see [nearest_food_pacman_impl.cpp](agent/nearest_food_pacman_impl.cpp). It searches for the nearest food and keeps away from ghosts.
* `tfd`, see [tfd_pacman_impl.cpp](agent/tfd_pacman_impl.cpp). It plans its next moves with the hierarchical planner [tfd_cpp](https://github.com/debbynirwan/tfd_cpp).
* `planning_graph`, see [planning_graph_pacman_impl.cpp](agent/planning_graph_pacman_impl.cpp). It looks for a safe way to the food in a planning graph, like the planner Graphplan.
* `q_learning`, see [q_learning_pacman_impl.cpp](agent/q_learning_pacman_impl.cpp). It has learned what to do by playing many games, which is called reinforcement learning.
* `simulation`, see [simulation_pacman_impl.cpp](agent/simulation_pacman_impl.cpp). It simulates what could happen after each move, and makes the one that works out best.
* `neural_network`, see [neural_network_pacman_impl.cpp](agent/neural_network_pacman_impl.cpp). It has learned from `simulation` which moves are good, but does not need to simulate anything while it plays.
* `memory`, see [ghost_memory.cpp](agent/ghost_memory.cpp). It is a neural network that also remembers the ghosts it no longer sees, for games with [limited sight](#limited-sight).

## Ghosts
Choose who to play against with `-g`:
* `random`, see [random_ghost_impl.cpp](agent/random_ghost_impl.cpp). They move randomly, which is the default.
* `chase`, see [hunting_ghost_impl.cpp](agent/hunting_ghost_impl.cpp). They take the shortest way to Pac-man.
* `ambush`, see [hunting_ghost_impl.cpp](agent/hunting_ghost_impl.cpp). They block Pac-man's ways out, each a different one, and chase it when they are near.
* `mixed`: the first one chases, the second one ambushes, the third one moves randomly, and so on.
* `learned`, see [learned_ghost_impl.cpp](agent/learned_ghost_impl.cpp). They have learned together how to catch Pac-man, by playing many games.

Ghosts that hunt or have learned make a random move 20% of the time, and run away while they are scared. You can change this with [settings](#settings). To add your own ghosts, call `RegisterGhosts()` from [ghost_factory.h](agent/ghost_factory.h), just like `RegisterPacman()` for your own Pac-man.

## Maps
The maps are in [layout_files](layout_files). Do not train on those in [layout_files/test](layout_files/test), so that they show how well your Pac-man plays on maps that it has never seen.

## Limited sight
Usually Pac-man sees all ghosts. To make the game harder, let it only see those that are near:

    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p simulation -g mixed -s 3

Here it sees ghosts that are at most 3 steps away. It cannot look through walls, so only the way there counts. Pac-man always knows the map, the food and the capsules, and the ghosts always see Pac-man. The display shows ghosts that Pac-man does not see in pale colors. You can also set `sight` in [configs.yaml](configs/configs.yaml), or use `-v 3` with `compare` and `sight=3` in Python.

This is how many games they won on average on all six maps against `mixed` ghosts, with 200 games on each map. The results can be wrong by 3%, or 4% if they are only about the test maps:

| Sight | `memory` | `simulation` | `planning_graph` | `neural_network` | `tfd` | `q_learning` | `nearest_food` |
|---|---|---|---|---|---|---|---|
| all ghosts | 59.0% | 74.7% | 60.6% | 50.4% | 41.3% | 33.7% | 27.2% |
| 5 steps | 56.9% | 67.6% | 52.5% | 49.6% | 41.5% | 31.6% | 27.4% |
| 3 steps | 55.7% | 62.0% | 45.9% | 42.2% | 38.8% | 32.2% | 26.5% |
| 1 step | 42.9% | 37.3% | 31.6% | 26.3% | 16.5% | 17.8% | 11.4% |
| 1 step, only the three test maps | 20.5% | 26.8% | 20.8% | 4.7% | 2.8% | 5.2% | 3.0% |

Only `simulation`, `memory` and `planning_graph` remember ghosts that they no longer see, so they win the most when Pac-man sees almost nothing. `memory` is the best one if it sees a single step, and needs about 0.1 ms for a move instead of several. But it owes this to the maps it was trained on: there it wins 65% of these games and `simulation` 48%. On the test maps, `simulation` is better with every sight.

## Which Pac-man is the best?
This is how many simulated games they won on average on all six maps, with 1,000 games for each map and kind of ghosts (200 for `simulation`, because it thinks longer):

| Ghosts | `simulation` | `memory` | `planning_graph` | `neural_network` | `tfd` | `q_learning` | `nearest_food` |
|---|---|---|---|---|---|---|---|
| `random` | 97.7% | 96.5% | 96.0% | 95.9% | 93.2% | 93.3% | 84.1% |
| `chase` | 78.8% | 62.2% | 62.4% | 51.2% | 41.1% | 36.4% | 28.5% |
| `ambush` | 69.9% | 57.0% | 54.7% | 44.3% | 38.5% | 38.4% | 29.1% |
| `mixed` | 73.0% | 60.1% | 61.7% | 52.6% | 40.7% | 34.4% | 27.9% |
| `learned` | 40.2% | 28.6% | 34.6% | 15.2% | 23.2% | 22.0% | 8.7% |
| all, on the three test maps | 65.9% | 42.2% | 55.3% | 40.5% | 43.5% | 39.2% | 30.9% |
| Time for a move | 3 ms | 0.05 ms | 0.2 ms | 0.05 ms | 0.12 ms | 0.01 ms | 0.003 ms |

`simulation` is the only one that finds out how the ghosts move, except for `learned` ones, but it also thinks the longest. `planning_graph` only counts how often each ghost comes towards it. This is enough to be the second best one, and it does not have to be trained either. Its settings were chosen on the maps that are not for tests. `neural_network` and `memory` were trained on random mazes and on the maps that are not for tests, against all ghosts but `learned`. `q_learning` was trained only on [medium_5_ghosts.lay](layout_files/medium_5_ghosts.lay) against random ghosts, and `tfd` expects that ghosts move randomly.

On average, the `learned` ghosts are by far the hardest. They were trained on the three maps that are not for tests, against all of these Pac-men except `simulation`, `memory` and `planning_graph`. On two of the test maps, [rooms_4_ghosts.lay](layout_files/test/rooms_4_ghosts.lay) and [tight_3_ghosts.lay](layout_files/test/tight_3_ghosts.lay), almost nobody wins against them: `memory` and `neural_network` in about 2% of the games at most, `planning_graph` in 0.3% on the first one, and the others never. But on the open one, [open_4_ghosts.lay](layout_files/test/open_4_ghosts.lay), `planning_graph` wins 94% of the games, and `tfd` and `q_learning` about 80%, which is more than against `chase`. Can your Pac-man do better?

To execute an example after building it, you can simply execute this in the build directory:

    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p random -g chase

random is your pac-man algorithm's name, and chase is the kind of ghosts. Execute `./main/pacman --help` to see all options.

## Settings
Pac-men and ghosts can have settings. Write them after the name, wherever you can choose one:

    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p simulation:horizon=20,futures=50 -g chase:skill=1

| Name | Settings |
|---|---|
| `simulation` | `simulations`, `horizon`, `futures`, `certainty`, `risk_per_food`, `samples`, `guesses`, `seed`, see [simulation_pacman_impl.h](agent/simulation_pacman_impl.h) |
| `tfd` | `horizon`, `risk_discount`, `max_tried_moves`, `danger_distance`, see [tfd_pacman_impl.h](agent/tfd_pacman_impl.h) |
| `planning_graph` | `horizon`, `risk_discount`, `patience`, `hunger`, see [planning_graph_pacman_impl.h](agent/planning_graph_pacman_impl.h) |
| `q_learning` | `weights`, which is the file with what it has learned |
| `neural_network`, `memory` | `network`, which is the file with the neural network |
| `chase`, `ambush`, `mixed` | `skill`, `ambush_distance`, see [hunting_ghost_impl.h](agent/hunting_ghost_impl.h) |
| `learned` | `skill`, and `weights`, which is the file with what they have learned |

## How the `tfd` Pac-man works
The planner breaks a task down into smaller ones until only moves are left. It tries the ways to do a task in this order:

| Task | Ways to do it |
|---|---|
| play | stop at the end of the plan; go to a capsule if a ghost is near, then play; go to the nearest food in one of the directions, then play; escape, then play |
| go to | stop at the target; move one step closer, then go to the target |

A move fails if it makes it too likely that a ghost catches Pac-man, and then the planner goes back and tries something else. To estimate this, Pac-man assumes that ghosts move randomly. Because nobody knows what they really do, Pac-man only does the first move and then makes a new plan. You can change how far it plans ahead with [settings](#settings), and how much risk it accepts with `TfdPacmanSettings` in [tfd_pacman_impl.h](agent/tfd_pacman_impl.h).

## How the `planning_graph` Pac-man works
A planning graph has a layer for each move, with everything that could be true after it. [Graphplan](https://www.cs.cmu.edu/~avrim/graphplan.html) builds it from the start until the goal appears, and then goes back through the layers to find a plan. This Pac-man does the same before each move:

1. It adds 16 layers. Each one has all points where Pac-man could be after this move, and all points where each ghost could be, with a probability. It leaves out points where a ghost would surely catch Pac-man.
2. It goes back from the last layer, and finds out how likely Pac-man survives from each point. This way, it does not walk into a dead end if a ghost could block it.
3. A plan is to get to food, and then to survive until the last layer. If there is no food in the graph, Pac-man tries to end near some. The best plan is the one that is most likely to work, but each move that it takes makes it a bit worse.

A capsule changes what is possible, so there are two versions of each point: with and without having eaten one on the way.

Unlike in Graphplan, nobody knows what the ghosts will do. Pac-man counts how often each ghost came towards it when it had the choice, and expects that it goes on like this. It uses the same [memory](#how-the-memory-pac-man-works) as the neural network for that, which also remembers ghosts that it no longer sees. After the first move, it makes a new plan.

It does not have to be trained. If it does not eat for a long time, it slowly takes more risk. Otherwise, it would sometimes wait until the time is over.

## How the `q_learning` Pac-man works
It uses approximate Q-learning. Pac-man describes each move with a few numbers, such as how near the next food is, how many ghosts are close and whether they can trap it. The value of a move is the sum of these numbers, each multiplied by a weight, and Pac-man makes the move with the highest value.

The weights are what it learns. They start at zero, and change after every move:

    error   = reward + discount * value of the best next move - value of the move
    weights = weights + learning rate * error * numbers that describe the move

The reward is the change of the score, plus something for winning and minus something for losing. Unlike `tfd`, it is not told how ghosts move and does not plan ahead. The weights it has learned are in [q_learning_weights.txt](configs/q_learning_weights.txt), where you can read what it likes and what it avoids.

### Train it yourself
Train it, for example on your own layout, and watch the result. This takes some seconds:

    ./training/train ./layout_files/medium_5_ghosts.lay my_weights.txt
    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p q_learning -w my_weights.txt

You can also train it on several maps against other ghosts. A directory stands for all maps in it, but not those in its subdirectories, so this leaves out the test maps:

    ./training/train -g chase ./layout_files my_weights.txt

You can change the rewards and how it learns with `TrainingSettings` in [training.h](training/training.h). To give it something new to learn from, add a `Feature` in [q_learning_pacman_impl.h](agent/q_learning_pacman_impl.h) and train it again.

## How the `simulation` Pac-man works
Before each move, it plays many short games against itself:

1. It has a simple rule to choose its usual move: go to the nearest food, keep away from ghosts, and get a capsule if a ghost is near.
2. It simulates the next 30 moves after its usual move and after each other possible move, up to about 400 times in total. In these simulations, it follows its simple rule after the first move.
3. A simulation in which it is caught counts 0, and the others count a bit more for each food that it has eaten.
4. It leaves its usual way only if another move is clearly better on average. Otherwise it would waver between moves that are equally good.

To simulate ghosts, it has to know how they move. It knows all kinds of ghosts in [ghost_factory.h](agent/ghost_factory.h), including your own, but not `learned`. Nobody tells it which of them it plays against. It finds out by watching them: after each move, it asks every kind what it would have done, and those that agree with what the ghost really did become more likely.

If its [sight is limited](#limited-sight), it guesses where the other ghosts are. It keeps 100 guesses, moves the ghosts in them like the real ones could move, and gives up those that it can see to be wrong. Each simulation starts from one of the guesses.

It does not have to be trained. You can change how many games it simulates, how far it looks ahead and how careful it is with [settings](#settings). It expects that ghosts have their default settings.

## How the `neural_network` Pac-man works
`simulation` plays well, but needs some milliseconds for each move. `neural_network` has watched it, and learned to see at a glance what the simulations would show.

It sees what is up to six steps away as seven pictures: walls, food, capsules, dangerous ghosts, scared ghosts, how near each point is, and how much earlier than the ghosts Pac-man gets there. Pac-man is always in the center of them. It also gets the numbers with which `q_learning` describes each move. See [pacman_view.h](agent/pacman_view.h) for the details. The network has two hidden layers with 512 and 256 neurons, and rates the five possible moves. Pac-man makes the one with the highest rating that is not blocked by a wall.

This is how it was trained, see [train_neural_network.py](python/training/train_neural_network.py):

1. Many games are played on random mazes and on the three maps in [layout_files](layout_files), but not on the test maps.
2. For each move, `simulation` tells how good each possible move seems to be. It only simulates a few games for this. Its ratings are not exact then, but the network learns their average.
3. The network plays most of these games itself. This way, it learns what to do after its own mistakes, which `simulation` rarely makes.

### Train it yourself
You need Python and [PyTorch](https://pytorch.org/) for training, but not for playing:

    pip install ".[training]"
    python python/training/train_neural_network.py my_network.bin
    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p neural_network:network=my_network.bin

It takes 40 minutes, or as long as you tell it with `--minutes`. To train on your own ideas, change what the network sees in [pacman_view.cpp](agent/pacman_view.cpp), or what it learns from in the training script.

## How the `memory` Pac-man works
With [limited sight](#limited-sight), `neural_network` forgets a ghost as soon as it is out of sight, and may walk right back into it. `memory` keeps track of where the ghost could be:

1. When it no longer sees a ghost, it knows where the ghost was. After each move, the ghost could be one step further in every direction, so this place becomes a cloud of possible places, each with a probability.
2. The ghost cannot be where Pac-man would see it, so these places are removed.
3. It also counts how often each ghost came towards Pac-man when it had the choice. The cloud of a ghost that hunts moves towards Pac-man, too.
4. It remembers which ghosts are scared, and that ghosts which were eaten start again from their first place.

The neural network sees all that `neural_network` sees, and four more pictures: how likely a hidden ghost is at each point, how likely Pac-man gets there first, where hunting ghosts are, and where hidden scared ghosts are. See [ghost_memory.h](agent/ghost_memory.h) for the details.

It was trained in two steps, on the same maps as `neural_network`, so also not on the test maps:

1. It learns from a teacher that sees more, see [train_memory_network.py](python/training/train_memory_network.py). The teacher is `neural_network`, which sees all ghosts during the training. The new network only sees the near ones, and has to find out from its memory what the teacher would do.
2. It learns from its own wins and losses, see [improve_memory_network.py](python/training/improve_memory_network.py). Its teacher always knew where the ghosts are, so it could not show how careful to be if you do not know it. Now nobody tells Pac-man what to do. It plays millions of moves, and makes those more likely after which the game went better than expected. This is called proximal policy optimization (PPO).

### Train it yourself
Both steps take 90 minutes together, and then you can watch the result:

    pip install ".[training]"
    python python/training/train_memory_network.py configs/neural_network.bin first.bin
    python python/training/improve_memory_network.py first.bin my_memory.bin
    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -g mixed -s 3 -p memory:network=my_memory.bin

The second step does not need a teacher. To let Pac-man also practice against other ghosts, such as `learned`, add them to `GHOSTS` in [train_neural_network.py](python/training/train_neural_network.py) before you start it.

## How the `learned` ghosts work
Like `q_learning`, a ghost describes each move with a few numbers, and makes the move for which the sum of these numbers, each multiplied by a weight, is the highest. Some of them are about the ghost itself, such as how near Pac-man is. Others are about the whole team: how much space all ghosts together leave to Pac-man, how much food is there, and how near the next ghost is. See [learned_ghost_impl.h](agent/learned_ghost_impl.h) for all of them.

The weights were found by evolution, see [ghost_training.h](training/ghost_training.h):

1. Many teams of ghosts with slightly different weights play the same games against `nearest_food`, `tfd`, `q_learning` and `neural_network`.
2. The best teams are those against which Pac-man wins the fewest games and eats the least food.
3. The next teams get weights that are similar to those of the best teams, and everything starts again.

The weights they have learned are in [ghost_weights.txt](configs/ghost_weights.txt). `simulation` cannot find out how these ghosts move, and expects that they are like the other ones. Your own ghosts can also be a secret: register them with `Predictable::NO`.

### Train them yourself
Execute this in the build directory, and then play against your ghosts:

    ./training/train_ghosts ./layout_files my_ghosts.txt
    ./main/pacman -l ./layout_files/medium_5_ghosts.lay -p tfd -g learned:weights=my_ghosts.txt

To train them against your own Pac-man, choose it with `-p`. Register it in [train_ghosts.cpp](training/train_ghosts.cpp) first.

## Compare Pac-men
This plays 1,000 games with each Pac-man on every map against all kinds of ghosts, without a display:

    ./training/compare ./layout_files q_learning tfd nearest_food

It shows how many games they win, how sure that is, and how long they think about a move. If the ranges in brackets of two Pac-men do not overlap, the difference is almost certainly not luck:

    Map                     Ghosts              q_learning                  tfd         nearest_food
    large_4_ghosts          chase       21.9 (19.4 - 24.6)   41.6 (38.6 - 44.7)   17.8 (15.6 - 20.3)

To play less, choose a single map instead of the directory, the ghosts with `-g`, or the number of games with `-n`. It plays as many games at the same time as your computer has cores, so use `-j 1` if you want to measure the time. The `simulation` Pac-man thinks much longer than the others, so play fewer games with it, for example with `-n 50`. Execute it without arguments to see all options.

Compare a Pac-man with itself to find the best settings:

    ./training/compare -n 200 ./layout_files/medium_5_ghosts.lay tfd tfd:horizon=4 tfd:horizon=12

With `-t`, Pac-man may only think for some milliseconds about each move. `compare` does not stop it if it thinks longer, but shows how many moves were late. Do not play too many games at the same time then, because they take time from each other.

## Write your own Pac-man Implementation
1. Implement `GetAction` of [AgentImpl](agent/agent_impl.h). It receives the state of the world and returns what Pac-man does next.
2. Add your source files to [agent/CMakeLists.txt](agent/CMakeLists.txt).
3. Give it a name in [main.cpp](main/main.cpp), so that you can choose it with `-p`:

       RegisterPacman("my_pacman", [] { return std::make_unique<MyPacman>(true); });

   Do the same in [compare.cpp](training/compare.cpp) to compare it with the others.

If it remembers something about the game, or needs time to think, also implement `StartGame`. It is called before the first move of every game, and tells Pac-man how long it may think about a move. In the display, this is a quarter of `tick_period`. `Deadline` tells you when to stop:

    void StartGame(const WorldState& start, const std::size_t id, const TimeLimit& timeLimit) override
    {
        m_visited.clear();
        m_timeLimit = timeLimit;
    }

    std::variant<Direction, Stop> GetAction(const WorldState& worldState, const std::size_t id) override
    {
        const Deadline deadline(m_timeLimit);
        while (!deadline.Passed())
            // look for a better move

If it has settings, read them when you make it. Everything that is not set keeps its value, and wrong names or values are reported:

    RegisterPacman("my_pacman", [](AgentSettings& settings) {
        int depth = 5;
        settings.Read("depth", depth);
        return std::make_unique<MyPacman>(true, depth);
    });

To look ahead, use `NextState` of [game_rules.h](game/game_rules.h). It tells you what the world looks like after some actions, without changing the running game:

    // Pac-man has id 0. Agents without an action stay where they are.
    WorldState next = NextState(worldState, { { 0, Direction::WEST }, { 1, Direction::EAST } });

    if (next.gameState.Lost())
        // better do something else

You can call it again on the result to look further ahead. If you do not need the old state, `Advance` changes it directly, which is faster.

## Use it with Python
You can also write and train your Pac-man in Python 3.10 or newer. The game is a [Gymnasium](https://gymnasium.farama.org/) environment, which many libraries for reinforcement learning can use. To install it, you only need a C++ compiler and git, but not the other dependencies:

    pip install git+https://github.com/debbynirwan/pacman-ai-cpp.git

Then play a game:

    from pacman_ai import PacmanEnv

    env = PacmanEnv("medium_5_ghosts", ghosts="chase", render_mode="ansi")
    observation, info = env.reset(seed=1)
    over = False
    while not over:
        action = env.action_space.sample(info["action_mask"].astype("int8"))
        observation, reward, terminated, truncated, info = env.step(action)
        over = terminated or truncated
    print(env.render(), info["score"])

Pac-man sees six pictures of the map: walls, food, capsules, itself, dangerous ghosts and scared ghosts. See [env.py](python/pacman_ai/env.py) for the actions, rewards and options.

`evaluate` tells you how many games a Pac-man wins. It plays the same games as `compare`, so you can compare your Pac-man with those that are written in C++:

    from pacman_ai import evaluate

    print(evaluate(lambda observation, action_mask: my_network(observation), ghosts="chase"))
    print(evaluate("simulation", ghosts="chase", games=50))

### Play many games at once
Most agents learn from many games at the same time. `PacmanVectorEnv` plays the same games as [SyncVectorEnv](https://gymnasium.farama.org/api/vector/sync_vector_env/) with many `PacmanEnv`, but is about 2 to 4 times as fast. If there are hundreds of games, use `jobs` to play them in several threads, which is even faster. For a few games, threads make it slower:

    from pacman_ai import PacmanVectorEnv

    envs = PacmanVectorEnv(256, "medium_5_ghosts", ghosts="mixed", jobs=4)
    observations, info = envs.reset(seed=1)
    for _ in range(1000):
        actions = my_network(observations, info["action_mask"])
        observations, rewards, terminated, truncated, info = envs.step(actions)

Games that are over start again by themselves, see [vector_env.py](python/pacman_ai/vector_env.py). You can also make it with `gymnasium.make_vec("pacman_ai/Pacman-v0", num_envs=256)`. Stable-Baselines3 has its own interface for many games, so use its `make_vec_env` with `PacmanEnv` instead.

### Look ahead
Agents that plan, such as Monte Carlo tree search, try moves before they choose one. `game.copy()` makes another game in the same state, so that you can play on without changing the real one:

    import numpy as np
    from pacman_ai import Pacman

    guide = Pacman("nearest_food")

    def look_ahead(game):
        results = np.full(5, -np.inf)
        for action in np.flatnonzero(game.action_mask()):
            results[action] = 0
            for seed in range(10):
                copy = game.copy(seed)
                copy.step(action)
                while not copy.over and copy.ticks < game.ticks + 20:
                    copy.step(guide.act(copy))
                results[action] += copy.score - 1000 * copy.lost
        return results.argmax()

The ghosts of a copy make the same random choices as those of the real game would, unless you use a seed. Always use one if your agent looks ahead: otherwise it knows what the ghosts will do, and its results mean nothing. If Pac-man has limited sight, a copy also knows where the hidden ghosts are, but your agent must not use that.

`PacmanEnv` has its game in `env.game`, and you can copy the environment itself with `copy.deepcopy(env)`.

### Train and play
[train_ppo.py](python/examples/train_ppo.py) trains a neural network with [Stable-Baselines3](https://stable-baselines3.readthedocs.io/). After less than two minutes on a laptop, it wins about 70% of the games on the smallest map against random ghosts. That is less than `nearest_food` wins there, so there is a lot to improve:

    pip install ".[examples]"
    python python/examples/train_ppo.py

To play your own games step by step, or to ask a built-in Pac-man what it would do, use `Game` and `Pacman`. `game.view()` returns what the `neural_network` Pac-man sees, `Memory` also remembers hidden ghosts like the `memory` Pac-man, and `pacman.advantages()` tells how good each move seemed to `simulation`:

    from pacman_ai import Game, Pacman

    game = Game("my_layout.lay", ghosts="mixed", seed=1)
    pacman = Pacman("tfd")
    while not game.over:
        game.step(pacman.act(game))

With limited sight, use one `Memory` for each game, and call `memory.view(game)` once after every move. To train with a teacher that knows more than your agent, `game.view(see_all=True)` also shows the hidden ghosts.

## Write your own layout
A layout is a text file in which all rows have the same length. It must be surrounded by walls and have exactly one Pac-man:

| Character | Meaning |
|---|---|
| `%` | wall |
| `.` | food |
| `o` | capsule, which makes ghosts scared |
| `P` | Pac-man |
| `G`, `1` to `9` | ghost |

## Rules
You can change the speed and the scores in [configs.yaml](configs/configs.yaml), or use another file with `-c`. A ghost that has been eaten goes back to where it started and is no longer scared.

# Documentation
If you're interested in understanding the details you can read the blog post [here](https://medium.com/better-programming/pac-man-ai-cpp-a-software-framework-c44b2e2d293).

# Issues
Please report issues if you found bugs or raise a Pull Request.
