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
#include <map>
#include <stdexcept>

#include "names.h"
#include "nearest_food_pacman_impl.h"
#include "neural_network_pacman_impl.h"
#include "pacman_factory.h"
#include "planning_graph_pacman_impl.h"
#include "q_learning_pacman_impl.h"
#include "random_pacman_impl.h"
#include "simulation_pacman_impl.h"
#include "tfd_pacman_impl.h"

namespace {

std::unique_ptr<AgentImpl> MakeSimulation(AgentSettings& settings)
{
    SimulationPacmanSettings values;
    settings.Read("simulations", values.simulations);
    settings.Read("horizon", values.horizon);
    settings.Read("futures", values.futures);
    settings.Read("certainty", values.certainty);
    settings.Read("risk_per_food", values.riskPerFood);
    settings.Read("samples", values.samples);
    settings.Read("guesses", values.guesses);
    settings.Read("seed", values.seed);

    return std::make_unique<SimulationPacmanImpl>(true, values);
}

std::unique_ptr<AgentImpl> MakePlanningGraph(AgentSettings& settings)
{
    PlanningGraphPacmanSettings values;
    settings.Read("horizon", values.horizon);
    settings.Read("risk_discount", values.riskDiscount);
    settings.Read("patience", values.patience);
    settings.Read("hunger", values.hunger);

    return std::make_unique<PlanningGraphPacmanImpl>(true, values);
}

std::unique_ptr<AgentImpl> MakeTfd(AgentSettings& settings)
{
    TfdPacmanSettings values;
    settings.Read("horizon", values.horizon);
    settings.Read("risk_discount", values.riskDiscount);
    settings.Read("max_tried_moves", values.maxTriedMoves);
    settings.Read("danger_distance", values.dangerDistance);

    return std::make_unique<TfdPacmanImpl>(true, values);
}

template <typename Pacman> std::unique_ptr<AgentImpl> MakeSimple(AgentSettings& /*settings*/)
{
    return std::make_unique<Pacman>(true);
}

std::map<std::string, PacmanMakerWithSettings>& Makers()
{
    static std::map<std::string, PacmanMakerWithSettings> makers {
        {"nearest_food",   MakeSimple<NearestFoodPacmanImpl>},
        {"planning_graph", MakePlanningGraph                },
        {"random",         MakeSimple<RandomPacmanImpl>     },
        {"simulation",     MakeSimulation                   },
        {"tfd",            MakeTfd                          },
    };

    return makers;
}

}

void RegisterPacman(const std::string& name, const PacmanMaker& maker)
{
    RegisterPacman(name, [maker](AgentSettings& /*settings*/) { return maker(); });
}

void RegisterPacman(const std::string& name, const PacmanMakerWithSettings& maker)
{
    if (!IsValidName(name) || !Makers().insert({ ToLower(name), maker }).second)
        throw std::invalid_argument("Pac-man name is not valid or already used: " + name);
}

void RegisterTrainedPacmen(const std::string& weightsFile, const std::string& networkFile,
                           const std::string& memoryNetworkFile)
{
    RegisterPacman("q_learning", [weightsFile](AgentSettings& settings) {
        auto fileName = weightsFile;
        settings.Read("weights", fileName);
        return std::make_unique<QLearningPacmanImpl>(true, LoadWeights(fileName));
    });
    RegisterPacman("neural_network", [networkFile](AgentSettings& settings) {
        auto fileName = networkFile;
        settings.Read("network", fileName);
        return std::make_unique<NeuralNetworkPacmanImpl>(
            true, LoadNeuralNetwork(fileName, ViewSize));
    });
    RegisterPacman("memory", [memoryNetworkFile](AgentSettings& settings) {
        auto fileName = memoryNetworkFile;
        settings.Read("network", fileName);
        return std::make_unique<MemoryPacmanImpl>(true,
                                                  LoadNeuralNetwork(fileName, MemoryViewSize));
    });
}

std::vector<std::string> PacmanNames()
{
    std::vector<std::string> names;
    for (const auto& [name, maker] : Makers())
        names.push_back(name);

    return names;
}

std::unique_ptr<AgentImpl> MakePacman(const std::string& description)
{
    AgentSettings settings(description);
    const auto maker = Makers().find(settings.AgentName());
    if (maker == Makers().end())
        return nullptr;

    auto pacman = maker->second(settings);
    settings.CheckAllKnown();

    return pacman;
}
