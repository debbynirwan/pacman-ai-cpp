/*
 * Copyright 2023 Debby Nirwan
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include "benchmark.h"
#include "game.h"
#include "game_batch.h"
#include "ghost_factory.h"
#include "ghost_memory.h"
#include "pacman_factory.h"
#include "simulation_pacman_impl.h"
#include "visible_world.h"

namespace py = pybind11;

namespace {

using Position = std::pair<int, int>;

Position ToPosition(const Point& point) { return { point.x, point.y }; }

std::vector<Position> GhostPositions(const Game& game)
{
    std::vector<Position> positions;
    for (const auto& [id, ghost] : game.World().ghosts)
        positions.push_back(ToPosition(ghost.point));

    return positions;
}

py::array_t<float> Observation(const Game& game)
{
    const auto& layout = game.World().layout;
    py::array_t<float> observation(
        { static_cast<std::size_t>(PLANE_COUNT), layout.Height(), layout.Width() });
    game.WriteObservation(observation.mutable_data());

    return observation;
}

template <typename Values> auto ToArray(const Values& values)
{
    return py::array_t<typename Values::value_type>(static_cast<py::ssize_t>(values.size()),
                                                    values.data());
}

// Does not accept values that could change if they are converted, such as 1.5 for an integer.
template <typename Value> using Array = py::array_t<Value, py::array::c_style>;

// Negative numbers become very large ones.
template <typename To, typename Value> std::vector<To> ToVector(const Array<Value>& values)
{
    return std::vector<To>(values.data(), values.data() + values.size());
}

py::array_t<float> Observations(const GameBatch& batch)
{
    const auto& layout = batch.Games().front().World().layout;
    py::array_t<float> observations({ batch.Games().size(), static_cast<std::size_t>(PLANE_COUNT),
                                      layout.Height(), layout.Width() });
    batch.WriteObservations(observations.mutable_data());

    return observations;
}

py::array_t<bool> ActionMasks(const GameBatch& batch)
{
    py::array_t<bool> masks({ batch.Games().size(), ActionCount });
    auto* values = masks.mutable_data();
    for (const auto& game : batch.Games()) {
        const auto mask = game.ActionMask();
        values = std::copy(mask.begin(), mask.end(), values);
    }

    return masks;
}

// One number for each game
template <typename Value, typename Get> auto FromAll(const Get& get)
{
    return [get](const GameBatch& batch) {
        py::array_t<Value> values(static_cast<py::ssize_t>(batch.Games().size()));
        std::transform(batch.Games().begin(), batch.Games().end(), values.mutable_data(), get);

        return values;
    };
}

// One of the Pac-men that are written in C++
class BuiltInPacman {
public:
    BuiltInPacman(const std::string& name, const std::optional<double>& timeLimit)
        : m_pacman(MakePacman(name))
    {
        if (m_pacman == nullptr) {
            std::string names;
            for (const auto& known : PacmanNames())
                names += " " + known;
            throw std::invalid_argument("unknown pacman name \"" + name
                                        + "\", choose one of:" + names);
        }
        if (timeLimit)
            m_timeLimit = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double>(*timeLimit));
    }

    std::size_t Act(const Game& game)
    {
        if (m_game != game.Id()) {
            StartPacman(*m_pacman, game.World(), m_timeLimit);
            m_game = game.Id();
        }

        const Action action = PacmanAction(*m_pacman, game.World());

        return std::distance(AllActions().begin(),
                             std::find(AllActions().begin(), AllActions().end(), action));
    }

    // One number for each action. Actions that are impossible or were not compared are NaN.
    py::array_t<double> Advantages() const
    {
        const auto* simulation = dynamic_cast<const SimulationPacmanImpl*>(m_pacman.get());
        if (simulation == nullptr)
            throw py::value_error("only the simulation Pac-man compares moves");

        std::array<double, ActionCount> advantages {};
        advantages.fill(std::numeric_limits<double>::quiet_NaN());
        for (const auto& [action, advantage] : simulation->Advantages()) {
            const auto position = std::find(AllActions().begin(), AllActions().end(), action);
            advantages.at(std::distance(AllActions().begin(), position)) = advantage;
        }

        return ToArray(advantages);
    }

private:
    std::unique_ptr<AgentImpl> m_pacman;
    TimeLimit m_timeLimit;
    std::size_t m_game { 0 };   // The game it is playing
};

// What Pac-man remembers while a game goes on
class Memory {
public:
    // Call it once after each move.
    std::vector<float> View(const Game& game)
    {
        const auto visible = VisibleWorld(game.World());
        if (m_game != game.Id()) {
            m_memory.Start(visible);
            m_game = game.Id();
        }
        m_memory.Update(visible);

        return DescribeMemory(visible, m_memory, m_maze);
    }

private:
    GhostMemory m_memory;
    Maze m_maze;
    std::size_t m_game { 0 };
};

}

PYBIND11_MODULE(_core, m)
{
    m.doc() = "The game and the Pac-men that are written in C++";

    py::class_<Game>(m, "Game")
        .def(py::init([](const std::string& layout, const std::string& ghosts,
                         const std::mt19937::result_type seed, const std::size_t scaredTicks,
                         const int foodScore, const int ghostScore, const int movementCost,
                         const std::optional<std::size_t>& sight) {
                 const auto start = std::make_shared<const WorldState>(
                     layout,
                     GameConfig { scaredTicks, foodScore, ghostScore, movementCost, sight });
                 return Game(start, std::make_shared<SharedGhosts>(ghosts, *start), seed);
             }),
             py::arg("layout"), py::arg("ghosts") = "random", py::kw_only(), py::arg("seed") = 0,
             py::arg("scared_ticks") = GameConfig().scaredTick,
             py::arg("food_score") = GameConfig().foodEatingScore,
             py::arg("ghost_score") = GameConfig().ghostEatingScore,
             py::arg("movement_cost") = GameConfig().movementCost, py::arg("sight") = py::none())
        .def("reset", &Game::Reset, py::arg("seed"),
             "Start again. The same seed gives the same ghosts.")
        .def("step", &Game::Step, py::arg("action"), "Move Pac-man and all ghosts.")
        .def("copy", &Game::Copy, py::arg("seed") = py::none(),
             "Another game in the same state, to try moves without changing this one.\n\n"
             "Its ghosts make the same random choices as those of this game would. Use a seed so\n"
             "that they make others, because an agent that looks ahead must not know them.")
        .def("__copy__", [](const Game& g) { return g.Copy(std::nullopt); })
        .def("__deepcopy__", [](const Game& g, const py::dict&) { return g.Copy(std::nullopt); })
        .def("observation", &Observation)
        .def("action_mask", [](const Game& g) { return ToArray(g.ActionMask()); })
        .def_property_readonly("sight", [](const Game& g) { return g.World().config.sight; },
                               "How many steps far Pac-man sees ghosts, or None if it sees all")
        .def("view", [](const Game& g, const bool seeAll) { return ToArray(g.View(seeAll)); },
             py::kw_only(), py::arg("see_all") = false,
             "What the neural_network Pac-man sees, see agent/pacman_view.h. see_all also shows it\n"
             "the ghosts that are too far away.")
        .def("__str__", &Game::Text)
        .def_property_readonly("width", [](const Game& g) { return g.World().layout.Width(); })
        .def_property_readonly("height", [](const Game& g) { return g.World().layout.Height(); })
        .def_property_readonly("score", [](const Game& g) { return g.World().gameState.score; })
        .def_property_readonly("won", [](const Game& g) { return g.World().gameState.Won(); })
        .def_property_readonly("lost", [](const Game& g) { return g.World().gameState.Lost(); })
        .def_property_readonly("over", [](const Game& g) { return g.World().gameState.Over(); })
        .def_property_readonly("food_left",
                               [](const Game& g) { return g.World().food.CountOtherValues(); })
        .def_property_readonly("scared_timer", [](const Game& g) { return g.World().scaredTimer; })
        .def_property_readonly("ticks", &Game::Ticks)
        .def_property_readonly(
            "pacman", [](const Game& g) { return ToPosition(g.World().pacman.point); },
            "Position (x, y) of Pac-man")
        .def_property_readonly("ghosts", &GhostPositions,
                               "Positions (x, y) of all ghosts, also of those that Pac-man does "
                               "not see");

    // Only used by PacmanVectorEnv.
    py::class_<GameBatch>(m, "_GameBatch")
        .def(py::init([](const std::string& layout, const std::string& ghosts,
                         const std::size_t size, const std::size_t jobs,
                         const std::optional<std::size_t>& sight) {
                 GameConfig config;
                 config.sight = sight;
                 return GameBatch(layout, ghosts, config, size, jobs);
             }),
             py::arg("layout"), py::arg("ghosts"), py::kw_only(), py::arg("size"),
             py::arg("jobs"), py::arg("sight"))
        .def("reset",
             [](GameBatch& batch, const Array<std::int64_t>& which, const Array<Seed>& seeds) {
                 batch.Reset(ToVector<std::size_t>(which), ToVector<Seed>(seeds));
             })
        .def("step",
             [](GameBatch& batch, const Array<std::int64_t>& actions, const Array<bool>& play) {
                 batch.Step(ToVector<std::size_t>(actions), ToVector<bool>(play));
             })
        .def("observations", &Observations)
        .def("action_masks", &ActionMasks)
        .def("scores",
             FromAll<std::int64_t>([](const Game& g) { return g.World().gameState.score; }))
        .def("won", FromAll<bool>([](const Game& g) { return g.World().gameState.Won(); }))
        .def("lost", FromAll<bool>([](const Game& g) { return g.World().gameState.Lost(); }))
        .def("ticks", FromAll<std::int64_t>([](const Game& g) { return g.Ticks(); }));

    py::class_<BuiltInPacman>(m, "Pacman")
        .def(py::init<const std::string&, const std::optional<double>&>(), py::arg("name"),
             py::arg("time_limit") = py::none(),
             "Name and settings of a Pac-man, such as simulation:horizon=20, and how many seconds "
             "it may think about a move.")
        .def("act", &BuiltInPacman::Act, py::arg("game"), "Which action it takes next")
        .def("advantages", &BuiltInPacman::Advantages,
             "How much better each action seemed than the one it usually takes, the last time it\n"
             "acted. Only the simulation Pac-man knows this.");

    py::class_<Memory>(m, "Memory")
        .def(py::init<>())
        .def("view", [](Memory& memory, const Game& game) { return ToArray(memory.View(game)); },
             py::arg("game"),
             "What the memory Pac-man sees and remembers, see agent/ghost_memory.h. Call it once\n"
             "after each move, also before the first one.");

    m.def("pacman_names", &PacmanNames);
    m.def("ghost_names", &GhostNames);
    m.def(
        "win_rate_interval",
        [](const std::size_t won, const std::size_t games) {
            const auto interval = WinRateInterval(won, games);
            return std::make_pair(interval.low, interval.high);
        },
        py::arg("won"), py::arg("games"),
        "Where the real win rate is with a confidence of 95%");

    // Only used by __init__.py, which knows where the files are.
    m.def("_register_trained_pacmen", &RegisterTrainedPacmen);
    m.def("_register_learned_ghosts", &RegisterLearnedGhosts);
}
