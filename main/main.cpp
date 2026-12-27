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

#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

#include "ghost_factory.h"
#include "options.h"
#include "pacman_factory.h"
#include "sim_manager.h"

#include "spdlog/spdlog.h"
#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>

void ConfigureLogging()
{
    // Use the default logger (stdout, multi-threaded, colored)
    spdlog::set_level(spdlog::level::debug);
}

// Looks in the current directory first, and then next to the directory of the application.
QString DefaultFile(const QString& fileName)
{
    if (QFileInfo::exists(fileName))
        return fileName;

    return QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../" + fileName);
}

Options GetOptions(QApplication& app)
{
    QApplication::setApplicationName("pacman-ai-cpp");
    QApplication::setApplicationVersion("1.0");

    QCommandLineParser parser;
    parser.setApplicationDescription("Pacman AI Framework");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption layoutFileOption(
        QStringList() << "l"
                      << "layout-name",
        QCoreApplication::translate("main", "Load layout file <path to layout>."),
        QCoreApplication::translate("main", "path to layout"));
    parser.addOption(layoutFileOption);

    QCommandLineOption pacmanNameOption(
        QStringList() << "p"
                      << "pacman-name",
        QCoreApplication::translate("main", "Choose pacman agent to run <pacman name>. It can "
                                            "have settings, like simulation:horizon=20."),
        QCoreApplication::translate("main", "pacman name"));
    parser.addOption(pacmanNameOption);

    QStringList ghostNames;
    for (const auto& name : GhostNames())
        ghostNames << QString::fromStdString(name);
    QCommandLineOption ghostsNameOption(
        QStringList() << "g"
                      << "ghosts",
        QCoreApplication::translate("main", "Choose ghosts to play against: %1. They can have "
                                            "settings, like chase:skill=1.")
            .arg(ghostNames.join(", ")),
        QCoreApplication::translate("main", "ghosts name"), "random");
    parser.addOption(ghostsNameOption);

    QCommandLineOption configFileOption(
        QStringList() << "c"
                      << "config",
        QCoreApplication::translate("main", "Load config file <path to config>."),
        QCoreApplication::translate("main", "path to config"), DefaultFile("configs/configs.yaml"));
    parser.addOption(configFileOption);

    QCommandLineOption weightsFileOption(
        QStringList() << "w"
                      << "weights",
        QCoreApplication::translate("main",
                                    "Load what the q_learning pacman has learned <path to weights>."),
        QCoreApplication::translate("main", "path to weights"),
        DefaultFile("configs/q_learning_weights.txt"));
    parser.addOption(weightsFileOption);

    QCommandLineOption sightOption(
        QStringList() << "s"
                      << "sight",
        QCoreApplication::translate("main", "Pac-man only sees ghosts that are at most this many "
                                            "steps away <steps>."),
        QCoreApplication::translate("main", "steps"));
    parser.addOption(sightOption);

    QCommandLineOption autoExitOption(
        QStringList() << "a"
                      << "auto-exit",
        QCoreApplication::translate("main", "Automatically exit after the game has ended."));
    parser.addOption(autoExitOption);

    parser.process(app);

    if (!parser.isSet(layoutFileOption) || !parser.isSet(pacmanNameOption))
        throw std::invalid_argument("a layout file (-l) and a pacman name (-p) are required, "
                                    "see --help");

    Options options;
    options.pacmanName = parser.value(pacmanNameOption).toStdString();
    options.ghostsName = parser.value(ghostsNameOption).toStdString();
    options.layoutFileName = parser.value(layoutFileOption).toStdString();
    options.configFileName = parser.value(configFileOption).toStdString();
    options.weightsFileName = parser.value(weightsFileOption).toStdString();
    if (parser.isSet(sightOption)) {
        bool isNumber = false;
        options.sight = parser.value(sightOption).toUShort(&isNumber);
        if (!isNumber)
            throw std::invalid_argument("--sight needs a number of steps");
    }
    options.autoExit = parser.isSet(autoExitOption);

    return options;
}

int main(int argc, char** argv)
try {
    QApplication app(argc, argv);

    ConfigureLogging();
    auto options = GetOptions(app);

    // Call RegisterPacman() and RegisterGhosts() here to add your own Pac-man and ghosts.
    RegisterTrainedPacmen(options.weightsFileName,
                          DefaultFile("configs/neural_network.bin").toStdString(),
                          DefaultFile("configs/memory_network.bin").toStdString());
    RegisterLearnedGhosts(DefaultFile("configs/ghost_weights.txt").toStdString());

    spdlog::info("Starting pacman-ai-cpp. Pacman Agent is {}, ghosts are {}", options.pacmanName,
                 options.ghostsName);

    SimulationManager sim(options.layoutFileName, options.pacmanName, options.ghostsName,
                          options.configFileName, options.sight, options.autoExit);
    sim.Start();
    auto ret = app.exec();

    spdlog::info("Exiting pacman-ai-cpp");

    return ret;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
