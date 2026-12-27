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
#include "neural_network_pacman_impl.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <istream>
#include <sstream>
#include <stdexcept>
#include <utility>

#include "pacman_view.h"

namespace {

constexpr const char* FirstLine = "pacman-ai-cpp neural network 1";

// Files with larger layers are damaged.
constexpr std::size_t LargestLayer = 100000;

std::vector<float> ReadFloats(std::istream& is, const std::size_t count)
{
    static_assert(sizeof(float) == sizeof(std::uint32_t));
    constexpr unsigned bitsPerByte = 8;

    std::vector<float> values;
    values.reserve(count);
    std::vector<char> bytes(count * sizeof(float));
    if (!is.read(bytes.data(), static_cast<std::streamsize>(bytes.size())))
        throw std::invalid_argument("the neural network is not complete");

    for (std::size_t first = 0; first < bytes.size(); first += sizeof(float)) {
        std::uint32_t bits = 0;
        for (std::size_t i = sizeof(float); i > 0; i--)
            bits = (bits << bitsPerByte) | static_cast<unsigned char>(bytes[first + i - 1]);
        float value = 0.0F;
        std::memcpy(&value, &bits, sizeof(value));
        values.push_back(value);
        if (!std::isfinite(value))
            throw std::invalid_argument("the neural network has a weight that is not a number");
    }

    return values;
}

}

NeuralNetwork::NeuralNetwork(std::istream& is)
{
    std::string line;
    if (!std::getline(is, line) || line != FirstLine)
        throw std::invalid_argument("this is not a neural network");

    std::getline(is, line);
    std::istringstream sizes(line);
    std::size_t inputs = 0;
    std::size_t outputs = 0;
    for (sizes >> inputs; sizes >> outputs; inputs = outputs) {
        if (inputs == 0 || inputs > LargestLayer || outputs == 0 || outputs > LargestLayer)
            throw std::invalid_argument("the neural network has a layer with a wrong size");
        if (m_layers.empty())
            m_inputSize = inputs;
        auto weights = ReadFloats(is, inputs * outputs);
        m_layers.push_back({ std::move(weights), ReadFloats(is, outputs) });
    }

    if (m_layers.empty() || !sizes.eof())
        throw std::invalid_argument("the neural network has no layers");
}

std::size_t NeuralNetwork::OutputSize() const { return m_layers.back().biases.size(); }

std::vector<float> NeuralNetwork::Evaluate(const std::vector<float>& input) const
{
    if (input.size() != m_inputSize)
        throw std::invalid_argument("the neural network expects an input of another size");

    auto values = input;
    for (const auto& layer : m_layers) {
        auto next = layer.biases;
        auto weights = layer.weights.begin();
        for (const float value : values) {
            const auto end = weights + static_cast<std::ptrdiff_t>(next.size());
            // Many values are zero, above all what Pac-man sees.
            if (value != 0.0F)
                std::transform(weights, end, next.begin(), next.begin(),
                               [value](const float weight, const float sum) {
                                   return sum + weight * value;
                               });
            weights = end;
        }

        if (&layer != &m_layers.back())
            std::transform(next.begin(), next.end(), next.begin(),
                           [](const float value) { return std::max(value, 0.0F); });
        values = std::move(next);
    }

    return values;
}

NeuralNetwork LoadNeuralNetwork(const std::string& fileName, const std::size_t inputs)
{
    std::ifstream file(fileName, std::ios::binary);
    if (!file)
        throw std::invalid_argument("cannot read a neural network from " + fileName);

    try {
        NeuralNetwork network(file);
        if (network.InputSize() != inputs || network.OutputSize() != ActionCount)
            throw std::invalid_argument("the neural network was made for something else");

        return network;
    } catch (const std::invalid_argument& e) {
        throw std::invalid_argument(fileName + ": " + e.what());
    }
}

Action BestAction(const NeuralNetwork& network, const std::vector<float>& view,
                  const WorldState& worldState)
{
    const auto ratings = network.Evaluate(view);
    const auto possible = PossibleActions(worldState);

    std::size_t best = 0;   // Pac-man can always stop.
    for (std::size_t i = 1; i < ActionCount; i++) {
        if (possible.at(i) && ratings.at(i) > ratings.at(best))
            best = i;
    }

    return AllActions().at(best);
}

NeuralNetworkPacmanImpl::NeuralNetworkPacmanImpl(const bool controlled, NeuralNetwork network)
    : AgentImpl(controlled)
    , m_network(std::move(network))
{
}

std::variant<Direction, Stop> NeuralNetworkPacmanImpl::GetAction(const WorldState& worldState,
                                                                 const std::size_t /*id*/)
{
    return BestAction(m_network, DescribeView(worldState, m_maze), worldState);
}

MemoryPacmanImpl::MemoryPacmanImpl(const bool controlled, NeuralNetwork network)
    : AgentImpl(controlled)
    , m_network(std::move(network))
{
}

void MemoryPacmanImpl::StartGame(const WorldState& start, const std::size_t /*id*/,
                                 const TimeLimit& /*timeLimit*/)
{
    m_memory.Start(start);
}

std::variant<Direction, Stop> MemoryPacmanImpl::GetAction(const WorldState& worldState,
                                                          const std::size_t /*id*/)
{
    m_memory.Update(worldState);

    return BestAction(m_network, DescribeMemory(worldState, m_memory, m_maze), worldState);
}
