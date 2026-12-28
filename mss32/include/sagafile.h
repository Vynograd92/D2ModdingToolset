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

#ifndef SAGAFILE_H
#define SAGAFILE_H

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace hooks {

/** Contents of the Header.cpn record. The game copies it from the saga to all of its saves. */
struct SagaHeader
{
    std::string name;
    std::string author;
};

/** Reads header of the custom saga or its save (.csg). */
std::optional<SagaHeader> readSagaHeader(const std::filesystem::path& file);

struct SagaScenario
{
    std::string file; /**< Unique inside of the saga. Current scenario of a save is D2CC_Current.sg */
    std::string name; /**< Can be empty if it is unknown. */
};

using SagaScenarios = std::vector<SagaScenario>;

/**
 * Reads list of scenarios of the custom saga or its save (.csg) in the order they are played.
 * Saves contain only the current scenario and the following ones.
 */
SagaScenarios readSagaScenarios(const std::filesystem::path& file);

/** Returns index of the scenario that is followed only by the specified ones. */
std::optional<int> findSagaScenario(const SagaScenarios& scenarios,
                                    const std::vector<std::string>& nextFiles);

/**
 * Returns scenarios of the original saga that must be played after the current one,
 * but are missing in the list of the following files.
 * Returns nothing if the current scenario can not be identified.
 */
std::optional<SagaScenarios> findMissingScenarios(const SagaScenarios& original,
                                                  const std::string& currentName,
                                                  const std::vector<std::string>& nextFiles);

/** Replaces characters that can not be used in folder names. */
std::string getSafeFolderName(const std::string& name);

} // namespace hooks

#endif // SAGAFILE_H
