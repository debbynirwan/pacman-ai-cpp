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
#include "spdlog/spdlog.h"
#include "yaml-cpp/yaml.h"
#include <QApplication>
#include <chrono>
#include <iostream>
#include <stdexcept>

#include "game_config.h"
#include "pacman_factory.h"
#include "sim_manager.h"
#include "visible_world.h"

namespace {

GameConfig LoadRules(const std::string& configFile, const std::optional<std::size_t>& sight)
{
    auto config = LoadGameConfig(configFile);
    if (sight)
        config.sight = sight;

    return config;
}

}

SimulationManager::SimulationManager(const std::string& layoutFile, const std::string& pacmanName,
                                     const std::string& ghostsName, const std::string& configFile,
                                     const std::optional<std::size_t>& sight, const bool autoExit)
    : m_generator(std::random_device {}())
    , m_pacman(MakePacman(pacmanName))
    , m_gameRules(layoutFile, LoadRules(configFile, sight))
    , m_tickTimer(nullptr)
    , m_display(display::MakeDisplay(display::DisplayType::GUI, m_gameRules.GetLayout()))
    , m_newWorldState(m_gameRules.GetCurrentWorldState())
    , m_agentActions()
    , m_autoExit(autoExit)
    , m_tickPeriod(0)
    , m_onlyDisplay(false)
{
    spdlog::debug("Game created with:\n"
                  "pacman: {}\n"
                  "ghosts: {}\n"
                  "layout: {}\n"
                  "auto-exit: {}\n",
                  pacmanName, ghostsName, layoutFile, autoExit);

    const auto& initialWorldState = m_gameRules.GetCurrentWorldState();

    YAML::Node configs = YAML::LoadFile(configFile);
    m_tickPeriod = configs["configs"]["tick_period"].as<int>();
    if (m_tickPeriod < DISPLAY_TICK_MULTIPLIER)
        throw std::invalid_argument("tick_period is too short in " + configFile);

    if (m_pacman == nullptr) {
        std::string names;
        for (const auto& name : PacmanNames())
            names += " " + name;
        throw std::invalid_argument("unknown pacman name \"" + pacmanName
                                    + "\", choose one of:" + names);
    }

    m_ghosts = MakeGhosts(ghostsName, initialWorldState, m_generator);

    m_tickTimer = new QTimer(this);   // NOLINT
    connect(m_tickTimer, SIGNAL(timeout()), this, SLOT(Tick()));

    // Every other display tick is for thinking. Half of it is left for drawing.
    const TimeLimit timeLimit
        = std::chrono::milliseconds(m_tickPeriod) / (2 * DISPLAY_TICK_MULTIPLIER);
    StartPacman(*m_pacman, initialWorldState, timeLimit);
    StartGame(m_ghosts, initialWorldState, timeLimit);

    m_display->Initialize(initialWorldState);
    m_display->ShowVisibleGhosts(VisibleWorld(initialWorldState).ghosts);
}

void SimulationManager::Start()
{
    spdlog::debug("Game started with tick: {} ms", m_tickPeriod);
    m_tickTimer->start(m_tickPeriod / DISPLAY_TICK_MULTIPLIER);
}

void SimulationManager::Stop()
{
    spdlog::debug("Game stopped");
    m_tickTimer->stop();

    if (m_autoExit) {
        spdlog::debug("Automatically exiting...");
        QApplication::quit();
    }
}

void SimulationManager::Tick()
{
    if (!m_onlyDisplay) {
        UpdateActions();
        m_newWorldState = m_gameRules.Tick(m_agentActions);
    }

    m_display->Tick(m_newWorldState, m_agentActions);
    m_display->ShowVisibleGhosts(VisibleWorld(m_newWorldState).ghosts);

    if (Won() || Lost()) {
        Stop();
        return;
    }

    if (m_onlyDisplay)
        m_agentActions.clear();

    m_onlyDisplay = !m_onlyDisplay;
}

bool SimulationManager::Won() const
{
    if (m_newWorldState.gameState.Won()) {
        spdlog::info("Pac-man won");
        return true;
    }

    return false;
}

bool SimulationManager::Lost() const
{
    if (m_newWorldState.gameState.Lost()) {
        spdlog::info("Pac-man lost");
        return true;
    }

    return false;
}

void SimulationManager::UpdateActions()
{
    const auto& worldState = m_gameRules.GetCurrentWorldState();
    m_agentActions = GhostActions(m_ghosts, worldState);
    m_agentActions.insert({ 0, PacmanAction(*m_pacman, worldState) });
}
