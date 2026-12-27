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
#include "game.h"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <utility>

#include "visible_world.h"

namespace {

std::size_t NextId()
{
    static std::atomic<std::size_t> games { 0 };

    return ++games;
}

void Write(const WorldState& world, float* values)
{
    const auto width = world.layout.Width();
    const auto points = width * world.layout.Height();
    const auto at = [&](const Plane plane, const Point& point) -> float& {
        return values[plane * points + static_cast<std::size_t>(point.y) * width
                      + static_cast<std::size_t>(point.x)];
    };

    std::fill_n(values, PLANE_COUNT * points, 0.0F);
    const auto& walls = world.layout.Walls();
    for (std::size_t y = 0; y < world.layout.Height(); y++) {
        for (std::size_t x = 0; x < width; x++) {
            const auto point = y * width + x;
            values[WALLS * points + point] = walls.Get(x, y) ? 1.0F : 0.0F;
            values[FOOD * points + point] = world.food.Get(x, y) ? 1.0F : 0.0F;
        }
    }

    for (const auto& capsule : world.capsules)
        at(CAPSULES, capsule) = 1.0F;
    at(PACMAN, world.pacman.point) = 1.0F;

    const auto scared = static_cast<float>(world.scaredTimer)
        / static_cast<float>(std::max<std::size_t>(world.config.scaredTick, 1));
    for (const auto& [id, ghost] : world.ghosts) {
        if (ghost.status == AgentStatus::SCARED)
            at(SCARED_GHOSTS, ghost.point) = scared;
        else
            at(GHOSTS, ghost.point) = 1.0F;
    }
}

}

SharedGhosts::SharedGhosts(const std::string& name, const WorldState& start)
    : m_ghosts(MakeGhosts(name, start, m_generator))
{
}

void SharedGhosts::Start(const WorldState& start) const { StartGame(m_ghosts, start, {}); }

AgentActions SharedGhosts::Actions(const WorldState& worldState, std::mt19937& generator)
{
    std::swap(m_generator, generator);
    auto actions = GhostActions(m_ghosts, worldState);
    std::swap(m_generator, generator);

    return actions;
}

Game::Game(std::shared_ptr<const WorldState> start, std::shared_ptr<SharedGhosts> ghosts,
           const Seed seed)
    : m_start(std::move(start))
    , m_ghosts(std::move(ghosts))
    , m_maze(std::make_shared<Maze>())
    , m_world(*m_start)
{
    Reset(seed);
}

Game Game::Copy(const std::optional<Seed>& seed) const
{
    auto copy = *this;
    copy.m_id = NextId();
    if (seed)
        copy.m_generator.seed(*seed);

    return copy;
}

void Game::Reset(const Seed seed)
{
    m_id = NextId();
    m_ticks = 0;
    m_world = *m_start;
    m_generator.seed(seed);
    m_ghosts->Start(m_world);
}

void Game::Step(const std::size_t action)
{
    if (action >= ActionCount)
        throw std::invalid_argument("an action must be from 0 to 4");
    if (m_world.gameState.Over())
        throw std::logic_error("the game is over, call reset() to play again");

    auto actions = m_ghosts->Actions(m_world, m_generator);
    actions[0] = AllActions().at(action);
    Advance(m_world, actions);
    m_ticks++;
}

void Game::WriteObservation(float* values) const
{
    // Do not copy the world if Pac-man sees everything.
    if (m_world.config.sight)
        Write(VisibleWorld(m_world), values);
    else
        Write(m_world, values);
}

std::size_t Game::ObservationSize() const
{
    return PLANE_COUNT * m_world.layout.Width() * m_world.layout.Height();
}

std::vector<float> Game::View(const bool seeAll) const
{
    return DescribeView(seeAll ? m_world : VisibleWorld(m_world), *m_maze);
}

std::string Game::Text() const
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
