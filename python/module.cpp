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
#include <atomic>
#include <chrono>
#include <cstddef>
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
#include "game_rules.h"
#include "ghost_factory.h"
#include "pacman_factory.h"
#include "pacman_view.h"
#include "simulation_pacman_impl.h"
#include "visible_world.h"

namespace py = pybind11;

namespace {

// What an observation consists of. Each of them is a picture of the whole map.
enum Plane : std::size_t { WALLS, FOOD, CAPSULES, PACMAN, GHOSTS, SCARED_GHOSTS, PLANE_COUNT };

using Position = std::pair<int, int>;

class Game {
public:
    Game(const std::string& layoutFile, std::string ghosts, const GameConfig& config,
         const std::mt19937::result_type seed)
        : m_start(layoutFile, config)
        , m_world(m_start)
        , m_ghostsName(std::move(ghosts))
    {
        Reset(seed);
    }

    // Ghosts refer to the generator of this object.
    Game(const Game&) = delete;
    Game(Game&&) = delete;
    Game& operator=(const Game&) = delete;
    Game& operator=(Game&&) = delete;
    ~Game() = default;

    // The same seed gives the same game as in the benchmark.
    void Reset(const std::mt19937::result_type seed)
    {
        static std::atomic<std::size_t> games { 0 };

        m_id = ++games;
        m_ticks = 0;
        m_world = m_start;
        m_generator.seed(seed);
        m_ghosts = MakeGhosts(m_ghostsName, m_world, m_generator);
        StartGame(m_ghosts, m_world, {});
    }

    void Step(const std::size_t action)
    {
        if (action >= ActionCount)
            throw std::invalid_argument("an action must be from 0 to 4");
        if (m_world.gameState.Over())
            throw std::logic_error("the game is over, call reset() to play again");

        auto actions = GhostActions(m_ghosts, m_world);
        actions[0] = AllActions().at(action);
        Advance(m_world, actions);
        m_ticks++;
    }

    // Without ghosts that Pac-man does not see
    py::array_t<float> Observation() const
    {
        const auto world = VisibleWorld(m_world);
        const auto width = world.layout.Width();
        const auto height = world.layout.Height();
        py::array_t<float> observation({ static_cast<std::size_t>(PLANE_COUNT), height, width });
        auto values = observation.mutable_unchecked<3>();

        for (std::size_t y = 0; y < height; y++) {
            for (std::size_t x = 0; x < width; x++) {
                values(WALLS, y, x) = world.layout.Walls().Get(x, y) ? 1.0F : 0.0F;
                values(FOOD, y, x) = world.food.Get(x, y) ? 1.0F : 0.0F;
                for (const auto plane : { CAPSULES, PACMAN, GHOSTS, SCARED_GHOSTS })
                    values(plane, y, x) = 0.0F;
            }
        }

        for (const auto& capsule : world.capsules)
            values(CAPSULES, capsule.y, capsule.x) = 1.0F;
        values(PACMAN, world.pacman.point.y, world.pacman.point.x) = 1.0F;

        const auto scared = static_cast<float>(world.scaredTimer)
            / static_cast<float>(std::max<std::size_t>(world.config.scaredTick, 1));
        for (const auto& [id, ghost] : world.ghosts) {
            if (ghost.status == AgentStatus::SCARED)
                values(SCARED_GHOSTS, ghost.point.y, ghost.point.x) = scared;
            else
                values(GHOSTS, ghost.point.y, ghost.point.x) = 1.0F;
        }

        return observation;
    }

    // Which actions are not blocked by a wall. Pac-man can always stop.
    py::array_t<bool> ActionMask() const
    {
        const auto possible = PossibleActions(m_world);

        return py::array_t<bool>(static_cast<py::ssize_t>(possible.size()), possible.data());
    }

    // What the neural network sees
    py::array_t<float> View()
    {
        const auto view = DescribeView(VisibleWorld(m_world), m_maze);

        return py::array_t<float>(static_cast<py::ssize_t>(view.size()), view.data());
    }

    // In the format of a layout file. Ghosts that are scared are shown as S.
    std::string Text() const
    {
        const auto width = m_world.layout.Width();
        std::string text;
        for (std::size_t y = 0; y < m_world.layout.Height(); y++) {
            for (std::size_t x = 0; x < width; x++) {
                const bool wall = m_world.layout.Walls().Get(x, y);
                text += wall ? '%' : m_world.food.Get(x, y) ? '.' : ' ';
            }
            text += '\n';
        }

        const auto draw = [&](const Point& point, const char character) {
            text.at(point.y * (width + 1) + point.x) = character;
        };
        for (const auto& capsule : m_world.capsules)
            draw(capsule, 'o');
        draw(m_world.pacman.point, 'P');
        for (const auto& [id, ghost] : m_world.ghosts)
            draw(ghost.point, ghost.status == AgentStatus::SCARED ? 'S' : 'G');

        return text;
    }

    std::vector<Position> GhostPositions() const
    {
        std::vector<Position> positions;
        for (const auto& [id, ghost] : m_world.ghosts)
            positions.emplace_back(ghost.point.x, ghost.point.y);

        return positions;
    }

    std::size_t Id() const { return m_id; }
    std::size_t Ticks() const { return m_ticks; }
    const WorldState& World() const { return m_world; }

private:
    WorldState m_start;
    WorldState m_world;
    std::string m_ghostsName;
    std::mt19937 m_generator;   // Used by the ghosts
    Ghosts m_ghosts;
    Maze m_maze;
    std::size_t m_id { 0 };   // Every game has a different one.
    std::size_t m_ticks { 0 };
};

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

        return py::array_t<double>(static_cast<py::ssize_t>(advantages.size()), advantages.data());
    }

private:
    std::unique_ptr<AgentImpl> m_pacman;
    TimeLimit m_timeLimit;
    std::size_t m_game { 0 };   // The game it is playing
};

Position ToPosition(const Point& point) { return { point.x, point.y }; }

}

PYBIND11_MODULE(_core, m)
{
    m.doc() = "The game and the Pac-men that are written in C++";

    py::class_<Game>(m, "Game")
        .def(py::init([](const std::string& layout, const std::string& ghosts,
                         const std::mt19937::result_type seed, const std::size_t scaredTicks,
                         const int foodScore, const int ghostScore, const int movementCost,
                         const std::optional<std::size_t>& sight) {
                 return std::make_unique<Game>(
                     layout, ghosts,
                     GameConfig { scaredTicks, foodScore, ghostScore, movementCost, sight }, seed);
             }),
             py::arg("layout"), py::arg("ghosts") = "random", py::kw_only(), py::arg("seed") = 0,
             py::arg("scared_ticks") = GameConfig().scaredTick,
             py::arg("food_score") = GameConfig().foodEatingScore,
             py::arg("ghost_score") = GameConfig().ghostEatingScore,
             py::arg("movement_cost") = GameConfig().movementCost, py::arg("sight") = py::none())
        .def("reset", &Game::Reset, py::arg("seed"),
             "Start again. The same seed gives the same ghosts.")
        .def("step", &Game::Step, py::arg("action"), "Move Pac-man and all ghosts.")
        .def("observation", &Game::Observation)
        .def("action_mask", &Game::ActionMask)
        .def("view", &Game::View,
             "What the neural_network Pac-man sees, see agent/pacman_view.h")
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
        .def_property_readonly("ghosts", &Game::GhostPositions,
                               "Positions (x, y) of all ghosts, also of those that Pac-man does "
                               "not see");

    py::class_<BuiltInPacman>(m, "Pacman")
        .def(py::init<const std::string&, const std::optional<double>&>(), py::arg("name"),
             py::arg("time_limit") = py::none(),
             "Name and settings of a Pac-man, such as simulation:horizon=20, and how many seconds "
             "it may think about a move.")
        .def("act", &BuiltInPacman::Act, py::arg("game"), "Which action it takes next")
        .def("advantages", &BuiltInPacman::Advantages,
             "How much better each action seemed than the one it usually takes, the last time it\n"
             "acted. Only the simulation Pac-man knows this.");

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
