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
#include "ghost_memory.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <numeric>
#include <utility>

#include "agent_utils.h"
#include "visible_world.h"

namespace {

// How often a scared ghost runs away
constexpr float RunsAway = 0.9F;

// Numbers about the game are not larger than about 1, like all others.
constexpr float ManyGhosts = 5.0F;

std::size_t IndexOf(const Layout& layout, const Point& point)
{
    return static_cast<std::size_t>(point.y) * layout.Width() + static_cast<std::size_t>(point.x);
}

std::vector<float> OnlyAt(const Layout& layout, const Point& point)
{
    std::vector<float> places(layout.Width() * layout.Height(), 0.0F);
    places.at(IndexOf(layout, point)) = 1.0F;

    return places;
}

}

void GhostMemory::Start(const WorldState& start)
{
    m_previous.reset();
    m_ghosts.clear();
    m_starts.clear();
    for (const auto& agent : start.layout.Agents()) {
        if (agent.type != AgentType::GHOST)
            continue;

        m_starts.insert({ agent.id, agent.point });
        m_ghosts[agent.id].places = OnlyAt(start.layout, agent.point);
    }
}

void GhostMemory::Update(const WorldState& visible)
{
    m_maze.Use(visible.layout);
    auto eaten = m_previous ? CountEaten(visible) : 0;
    const bool capsule = m_previous && visible.capsules.size() < m_previous->capsules.size();

    struct Hidden {
        std::size_t id;
        RememberedGhost* ghost;
        float met;   // How likely it is that Pac-man has met it in this move
    };
    const auto here = IndexOf(visible.layout, visible.pacman.point);
    std::vector<Hidden> hidden;
    for (auto& [id, ghost] : m_ghosts) {
        const auto now = visible.ghosts.find(id);
        const bool scared = capsule || ghost.status == AgentStatus::SCARED;
        if (now == visible.ghosts.end()) {
            float met = scared ? ghost.places.at(here) : 0.0F;
            if (m_previous)
                Spread(ghost);
            met += scared ? ghost.places.at(here) : 0.0F;
            hidden.push_back({ id, &ghost, met });
            ghost.seen = false;
            ghost.status = scared && visible.scaredTimer > 0 ? AgentStatus::SCARED
                                                             : AgentStatus::NORMAL;
            continue;
        }

        // It is dangerous again although the others are still scared.
        if (eaten > 0 && scared && now->second.status == AgentStatus::NORMAL)
            eaten--;
        See(ghost, now->second);
        ghost.places = OnlyAt(visible.layout, now->second.point);
    }

    // Pac-man does not know which ones it has eaten, so these are the most likely.
    std::stable_sort(hidden.begin(), hidden.end(),
                     [](const Hidden& one, const Hidden& other) { return one.met > other.met; });
    for (std::size_t i = 0; i < std::min(eaten, hidden.size()); i++) {
        hidden[i].ghost->status = AgentStatus::NORMAL;
        hidden[i].ghost->places = NextToStart(hidden[i].id);
    }

    for (const auto& known : hidden)
        Guess(*known.ghost, visible);
    m_previous = visible;
}

// Pac-man notices it by its score.
std::size_t GhostMemory::CountEaten(const WorldState& visible) const
{
    const auto& config = visible.config;
    if (config.ghostEatingScore <= 0)
        return 0;

    const auto food
        = m_previous->food.CountOtherValues() - visible.food.CountOtherValues();
    const int points = visible.gameState.score - m_previous->gameState.score + config.movementCost
        - static_cast<int>(food) * config.foodEatingScore;

    return static_cast<std::size_t>(std::max(points / config.ghostEatingScore, 0));
}

// Finds out if it hunts Pac-man.
void GhostMemory::See(RememberedGhost& ghost, const Agent& now)
{
    const bool wasDangerous = ghost.status == AgentStatus::NORMAL;
    ghost.status = now.status;
    if (!m_previous || !ghost.seen || !wasDangerous) {
        ghost.seen = true;
        return;
    }

    const auto& layout = m_previous->layout;
    const auto before = static_cast<std::size_t>(std::distance(
        ghost.places.begin(), std::max_element(ghost.places.begin(), ghost.places.end())));
    const Point point(static_cast<int>(before % layout.Width()),
                      static_cast<int>(before / layout.Width()));
    const auto& exits = m_maze.Exits(point);
    const auto closer = GoesCloser(point);
    const auto count = std::count(closer.begin(), closer.end(), true);
    if (count == 0 || count == static_cast<std::ptrdiff_t>(exits.size()))
        return;

    for (std::size_t i = 0; i < exits.size(); i++) {
        if (exits[i].point == now.point) {
            ghost.approached += closer[i] ? 1.0F : 0.0F;
            ghost.choices += 1.0F;
        }
    }
}

// Which of its exits lead towards Pac-man. Ghosts choose their move before Pac-man has moved.
std::vector<bool> GhostMemory::GoesCloser(const Point& ghost)
{
    const auto& exits = m_maze.Exits(ghost);
    const auto& toPacman = m_maze.From(m_previous->pacman.point);
    std::vector<bool> closer(exits.size());
    std::transform(exits.begin(), exits.end(), closer.begin(), [&](const Exit& exit) {
        return toPacman.To(exit.point) < toPacman.To(ghost);
    });

    return closer;
}

// Where it could be after one more move
void GhostMemory::Spread(RememberedGhost& ghost)
{
    const auto& layout = m_previous->layout;
    const float approaches
        = ghost.status == AgentStatus::SCARED ? 1.0F - RunsAway : ghost.Hunts();

    std::vector<float> next(ghost.places.size(), 0.0F);
    for (std::size_t i = 0; i < ghost.places.size(); i++) {
        const float probability = ghost.places[i];
        if (probability <= 0.0F)
            continue;

        const Point point(static_cast<int>(i % layout.Width()),
                          static_cast<int>(i / layout.Width()));
        const auto& exits = m_maze.Exits(point);
        if (exits.empty()) {
            next[i] += probability;
            continue;
        }

        const auto closer = GoesCloser(point);
        const auto towards = std::count(closer.begin(), closer.end(), true);
        const auto away = static_cast<std::ptrdiff_t>(exits.size()) - towards;
        for (std::size_t k = 0; k < exits.size(); k++) {
            float share = 1.0F / static_cast<float>(exits.size());
            if (towards > 0 && away > 0)
                share = closer[k] ? approaches / static_cast<float>(towards)
                                  : (1.0F - approaches) / static_cast<float>(away);
            next[IndexOf(layout, exits[k].point)] += probability * share;
        }
    }
    ghost.places = std::move(next);
}

// Where a ghost could be that was just eaten. It comes back at its start, and may have moved on.
std::vector<float> GhostMemory::NextToStart(const std::size_t id)
{
    const auto& layout = m_previous->layout;
    const auto& start = m_starts.at(id);
    auto places = OnlyAt(layout, start);
    for (const auto& exit : m_maze.Exits(start))
        places.at(IndexOf(layout, exit.point)) = 1.0F;

    return places;
}

// It cannot be where Pac-man would see it.
void GhostMemory::Guess(RememberedGhost& ghost, const WorldState& visible)
{
    const auto& distances = m_maze.From(visible.pacman.point);
    for (const auto& point : distances.Reached()) {
        if (!CanSee(visible.config, distances, point))
            break;
        ghost.places.at(IndexOf(visible.layout, point)) = 0.0F;
    }

    float sum = std::accumulate(ghost.places.begin(), ghost.places.end(), 0.0F);
    if (sum <= 0.0F) {
        // It has done something unexpected, so it can be everywhere else.
        for (const auto& point : distances.Reached()) {
            if (!CanSee(visible.config, distances, point)) {
                ghost.places.at(IndexOf(visible.layout, point)) = 1.0F;
                sum += 1.0F;
            }
        }
    }
    if (sum > 0.0F) {
        for (auto& probability : ghost.places)
            probability /= sum;
    }
}

std::vector<float> DescribeMemory(const WorldState& visible, const GhostMemory& memory, Maze& maze)
{
    auto view = DescribeView(visible, maze);
    view.resize(MemoryViewSize, 0.0F);

    const auto& layout = visible.layout;
    const auto& pacman = visible.pacman.point;
    const auto& distances = maze.From(pacman);
    const float scaredTime = static_cast<float>(visible.scaredTimer)
        / static_cast<float>(std::max<std::size_t>(visible.config.scaredTick, 1));

    struct Place {
        Point point;
        float probability;
    };
    std::vector<std::vector<Place>> dangerous;   // All places where a hidden ghost could be
    float scaredGhosts = 0.0F;
    for (const auto& [id, ghost] : memory.Ghosts()) {
        if (ghost.seen)
            continue;
        if (ghost.status == AgentStatus::SCARED) {
            scaredGhosts += 1.0F;
            continue;
        }

        auto& places = dangerous.emplace_back();
        for (std::size_t i = 0; i < ghost.places.size(); i++) {
            if (ghost.places[i] > 0.0F)
                places.push_back({ Point(static_cast<int>(i % layout.Width()),
                                         static_cast<int>(i / layout.Width())),
                                   ghost.places[i] });
        }
    }

    constexpr std::size_t picture = ViewWidth * ViewWidth;
    for (std::size_t i = 0; i < picture; i++) {
        const Point point(pacman.x - ViewRadius + static_cast<int>(i % ViewWidth),
                          pacman.y - ViewRadius + static_cast<int>(i / ViewWidth));
        if (point.x < 0 || point.y < 0 || point.x >= static_cast<int>(layout.Width())
            || point.y >= static_cast<int>(layout.Height())
            || layout.Walls().Get(point.x, point.y)
            || distances.To(point) == Distances::Unreachable)
            continue;

        float danger = 0.0F;
        float hunters = 0.0F;
        float scared = 0.0F;
        const auto index = IndexOf(layout, point);
        for (const auto& [id, ghost] : memory.Ghosts()) {
            const float probability = ghost.places[index];
            if (ghost.status == AgentStatus::SCARED) {
                scared += ghost.seen ? 0.0F : probability * scaredTime;
            } else {
                danger += ghost.seen ? 0.0F : probability;
                hunters += probability * ghost.Hunts();
            }
        }

        const auto& toPoint = maze.From(point);
        float first = 1.0F;
        for (const auto& places : dangerous) {
            float later = 0.0F;
            for (const auto& [place, probability] : places)
                later += toPoint.To(place) > distances.To(point) ? probability : 0.0F;
            first *= later;
        }

        const std::array<float, MemoryPictures> values { danger, first, hunters, scared };
        for (std::size_t k = 0; k < values.size(); k++)
            view.at(ViewSize + k * picture + i) = std::min(values.at(k), 1.0F);
    }

    const auto numbers = view.end() - static_cast<std::ptrdiff_t>(MemoryNumbers);
    numbers[0] = static_cast<float>(dangerous.size()) / ManyGhosts;
    numbers[1] = scaredGhosts / ManyGhosts;
    numbers[2] = visible.config.sight ? 1.0F / static_cast<float>(1 + *visible.config.sight) : 0.0F;

    return view;
}
