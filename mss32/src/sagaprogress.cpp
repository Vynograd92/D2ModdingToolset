/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/bartonsun/D2ModdingToolset)
 * Copyright (C) 2026 Max Vynogradov.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "sagaprogress.h"
#include "gamesettings.h"
#include "gameutils.h"
#include "midgard.h"
#include "midgardid.h"
#include "midserverlogiccore.h"
#include "sagafile.h"
#include "scenarioinfo.h"
#include "utils.h"
#include <algorithm>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace hooks {

namespace {

thread_local bool scenarioStarted{};
/** Files of the scenarios that must be played after the current one. */
thread_local std::vector<std::string> nextFiles;

/** State before the transition to the next scenario. */
thread_local std::string previousName;
thread_local std::string expectedFile;
thread_local std::string expectedName;
thread_local std::vector<std::string> expectedNextFiles;

game::CMidgardData* getData()
{
    const auto* midgard = game::CMidgardApi::get().instance();
    return midgard ? midgard->data : nullptr;
}

bool isSagaPlayed(const game::CMidgardData* data)
{
    return data && data->sagaFilePath.string && *data->sagaFilePath.string;
}

std::string getScenarioName(const game::CMidServerLogicCoreData* data)
{
    const auto* info = data && data->objectMap ? getScenarioInfo(data->objectMap) : nullptr;
    return info && info->name ? info->name : "";
}

std::string toString(const SagaScenarios& scenarios)
{
    std::string result;
    for (const auto& scenario : scenarios) {
        result += fmt::format("{:s}'{:s}' ({:s})", result.empty() ? "" : ", ", scenario.name,
                              scenario.file);
    }

    return result.empty() ? "none" : result;
}

std::string toString(const std::vector<std::string>& files)
{
    std::string result;
    for (const auto& file : files) {
        result += fmt::format("{:s}{:s}", result.empty() ? "" : ", ", file);
    }

    return result.empty() ? "none" : result;
}

std::vector<std::string> getNextFiles(const SagaScenarios& scenarios, int index)
{
    std::vector<std::string> result;
    for (std::size_t i = static_cast<std::size_t>(index) + 1; i < scenarios.size(); ++i) {
        result.push_back(scenarios[i].file);
    }

    return result;
}

/** Saves made before the index was corrected could already lose scenarios. */
void checkOriginalSaga(const std::filesystem::path& sagaFile, const std::string& currentName)
{
    const auto* midgard = game::CMidgardApi::get().instance();
    const auto* settings = midgard->data->settings ? *midgard->data->settings : nullptr;
    const auto header{readSagaHeader(sagaFile)};
    if (!settings || !settings->campaignFolder.string || !header) {
        return;
    }

    std::error_code error;
    const std::filesystem::path folder{settings->campaignFolder.string};
    for (std::filesystem::directory_iterator it{folder, error}, end; !error && it != end;
         it.increment(error)) {
        if (_wcsicmp(it->path().extension().c_str(), L".csg") != 0) {
            continue;
        }

        const auto originalHeader{readSagaHeader(it->path())};
        if (!originalHeader || originalHeader->name != header->name
            || originalHeader->author != header->author) {
            continue;
        }

        const auto missing{
            findMissingScenarios(readSagaScenarios(it->path()), currentName, nextFiles)};
        if (!missing) {
            spdlog::info("[campaign] Scenario '{:s}' is not found in the original saga",
                         currentName);
        } else if (missing->empty()) {
            spdlog::info("[campaign] All of the next scenarios are in place");
        } else {
            spdlog::error("[campaign] MISSING SCENARIOS after '{:s}', this save is damaged: {:s}",
                          currentName, toString(*missing));
        }
        return;
    }

    spdlog::info("[campaign] Original saga '{:s}' is not found, its scenarios are not checked",
                 header->name);
}

void rememberNextScenarios(const game::CMidgardData* data, const std::string& currentName)
{
    const std::filesystem::path file{data->sagaFilePath.string};
    const auto scenarios{readSagaScenarios(file)};
    const int index = data->sagaScenarioIndex;

    scenarioStarted = index >= 0 && static_cast<std::size_t>(index) < scenarios.size();
    if (!scenarioStarted) {
        spdlog::error("[campaign] Failed to find scenario {:d} in '{:s}', it contains: {:s}",
                      index + 1, data->sagaFilePath.string, toString(scenarios));
        return;
    }

    nextFiles = getNextFiles(scenarios, index);
    spdlog::info("[campaign] Current scenario '{:s}' is {:d} of {:d} in '{:s}', next: {:s}",
                 currentName, index + 1, data->sagaScenariosCount, data->sagaFilePath.string,
                 toString(SagaScenarios(scenarios.begin() + index + 1, scenarios.end())));
    checkOriginalSaga(file, currentName);
}

} // namespace

void onSagaScenarioStarted(const game::CMidServerLogicCoreData* data)
{
    scenarioStarted = false;
    nextFiles.clear();

    const auto* midgardData = getData();
    if (!isSagaPlayed(midgardData)) {
        return;
    }

    try {
        rememberNextScenarios(midgardData, getScenarioName(data));
    } catch (const std::exception& e) {
        spdlog::error("[campaign] Failed to read scenarios of the saga: {:s}", e.what());
    }
}

bool updateSagaScenarioIndex(const char* event)
{
    auto* data = getData();
    if (!isSagaPlayed(data) || !scenarioStarted) {
        return true;
    }

    try {
        const auto scenarios{readSagaScenarios(data->sagaFilePath.string)};
        if (scenarios.empty()) {
            // The game checks this too
            spdlog::error("[campaign] {:s}: failed to read '{:s}'", event,
                          data->sagaFilePath.string);
            return true;
        }

        const int count = static_cast<int>(scenarios.size());
        const auto index{findSagaScenario(scenarios, nextFiles)};
        if (!index) {
            spdlog::error("[campaign] {:s}: '{:s}' was changed. Index {:d}, expected next: {:s}. "
                          "File contains: {:s}",
                          event, data->sagaFilePath.string, data->sagaScenarioIndex,
                          toString(nextFiles), toString(scenarios));
            return data->sagaScenarioIndex >= 0 && data->sagaScenarioIndex < count;
        }

        if (*index != data->sagaScenarioIndex || count != data->sagaScenariosCount) {
            spdlog::info("[campaign] {:s}: loaded saga file was overwritten, current scenario "
                         "is {:d} of {:d} instead of {:d} of {:d}",
                         event, *index + 1, count, data->sagaScenarioIndex + 1,
                         data->sagaScenariosCount);
            data->sagaScenariosCount = count;
            data->sagaScenarioIndex = *index;
        }
    } catch (const std::exception& e) {
        spdlog::error("[campaign] {:s}: failed to check the saga: {:s}", event, e.what());
    }

    return true;
}

void onSagaNextScenario(const game::CMidServerLogicCoreData* data)
{
    previousName = getScenarioName(data);
    expectedFile.clear();
    expectedName.clear();
    expectedNextFiles.clear();

    const auto* midgardData = getData();
    if (!isSagaPlayed(midgardData)) {
        return;
    }

    updateSagaScenarioIndex("Next scenario");
    if (!scenarioStarted || nextFiles.empty()) {
        spdlog::error("[campaign] There is nothing to play after '{:s}'", previousName);
        return;
    }

    expectedFile = nextFiles.front();
    expectedNextFiles.assign(nextFiles.begin() + 1, nextFiles.end());

    try {
        const auto scenarios{readSagaScenarios(midgardData->sagaFilePath.string)};
        const auto next = static_cast<std::size_t>(midgardData->sagaScenarioIndex) + 1;
        if (next < scenarios.size()) {
            expectedName = scenarios[next].name;
        }
    } catch (const std::exception& e) {
        spdlog::error("[campaign] Failed to read the next scenario: {:s}", e.what());
    }

    spdlog::info("[campaign] '{:s}' is completed, next is '{:s}' ({:s}), left after it: {:s}",
                 previousName, expectedName, expectedFile, toString(expectedNextFiles));
}

void onSagaNextScenarioStarted(const game::CMidServerLogicCoreData* data, bool started)
{
    const auto name{getScenarioName(data)};
    if (!started) {
        spdlog::error("[campaign] Failed to start the next scenario after '{:s}'", previousName);
        return;
    }

    if (!isSagaPlayed(getData())) {
        const auto* info = data && data->objectMap ? getScenarioInfo(data->objectMap) : nullptr;
        spdlog::info("[campaign] Transition '{:s}' -> '{:s}', campaign {:s}", previousName, name,
                     info ? idToString(&info->campaignId) : "");
        return;
    }

    const bool wrongName = !expectedName.empty() && name != expectedName;
    if (expectedFile.empty() || wrongName || nextFiles != expectedNextFiles) {
        spdlog::error("[campaign] SCENARIO SKIPPED: '{:s}' -> '{:s}', expected '{:s}' ({:s}). "
                      "Left: {:s}, expected: {:s}",
                      previousName, name, expectedName, expectedFile, toString(nextFiles),
                      toString(expectedNextFiles));
        return;
    }

    spdlog::info("[campaign] Transition '{:s}' -> '{:s}' is correct, scenarios left: {:d}",
                 previousName, name, nextFiles.size());
}

} // namespace hooks
