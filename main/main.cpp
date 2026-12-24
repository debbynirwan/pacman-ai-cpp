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

#include "options.h"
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
QString DefaultConfigFile()
{
    const QString fileName = "configs/configs.yaml";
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
        QCoreApplication::translate("main", "Choose pacman agent to run <pacman name>."),
        QCoreApplication::translate("main", "pacman name"));
    parser.addOption(pacmanNameOption);

    QCommandLineOption configFileOption(
        QStringList() << "c"
                      << "config",
        QCoreApplication::translate("main", "Load config file <path to config>."),
        QCoreApplication::translate("main", "path to config"), DefaultConfigFile());
    parser.addOption(configFileOption);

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
    options.layoutFileName = parser.value(layoutFileOption).toStdString();
    options.configFileName = parser.value(configFileOption).toStdString();
    options.autoExit = parser.isSet(autoExitOption);

    return options;
}

int main(int argc, char** argv)
try {
    QApplication app(argc, argv);

    // Call RegisterPacman() here to add your own Pac-man.

    ConfigureLogging();
    auto options = GetOptions(app);

    spdlog::info("Starting pacman-ai-cpp. Pacman Agent is {}", options.pacmanName);

    SimulationManager sim(options.layoutFileName, options.pacmanName, options.configFileName,
                          options.autoExit);
    sim.Start();
    auto ret = app.exec();

    spdlog::info("Exiting pacman-ai-cpp");

    return ret;
} catch (const std::exception& e) {
    std::cerr << "Error: " << e.what() << std::endl;
    return EXIT_FAILURE;
}
