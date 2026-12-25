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
#include <iostream>
#include <stdexcept>

#include "agent_utils.h"
#include "pacman_factory.h"
#include "random_ghost_impl.h"
#include "sim_manager.h"

SimulationManager::SimulationManager(const std::string& layoutFile, const std::string& pacmanName,
                                     const std::string& configFile, const bool autoExit)
    : m_agentImpls()
    , m_gameRules(layoutFile, configFile)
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
                  "layout: {}\n"
                  "auto-exit: {}\n",
                  pacmanName, layoutFile, autoExit);

    const auto& initialWorldState = m_gameRules.GetCurrentWorldState();

    YAML::Node configs = YAML::LoadFile(configFile);
    m_tickPeriod = configs["configs"]["tick_period"].as<int>();
    if (m_tickPeriod < DISPLAY_TICK_MULTIPLIER)
        throw std::invalid_argument("tick_period is too short in " + configFile);

    m_agentImpls.insert({ 0, MakePacman(pacmanName) });
    if (m_agentImpls[0] == nullptr) {
        std::string names;
        for (const auto& name : PacmanNames())
            names += " " + name;
        throw std::invalid_argument("unknown pacman name \"" + pacmanName
                                    + "\", choose one of:" + names);
    }

    for (const auto& ghost : initialWorldState.ghosts) {
        m_agentImpls.insert({ ghost.first, std::make_shared<RandomGhostImpl>(false) });
    }

    m_tickTimer = new QTimer(this);   // NOLINT
    connect(m_tickTimer, SIGNAL(timeout()), this, SLOT(Tick()));

    m_display->Initialize(initialWorldState);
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
    for (auto& [id, agent_impl] : m_agentImpls) {
        auto action = agent_impl->GetAction(m_gameRules.GetCurrentWorldState(), id);
        m_agentActions.insert({ id, action });
    }
}
