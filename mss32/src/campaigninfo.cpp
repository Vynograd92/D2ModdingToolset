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

#include "campaigninfo.h"
#include "gameutils.h"
#include "globaldata.h"
#include "midcampaign.h"
#include "midgard.h"
#include "midserverlogiccore.h"
#include "racetype.h"
#include "sagafile.h"
#include "scenarioinfo.h"
#include "utils.h"
#include <filesystem>
#include <spdlog/spdlog.h>

namespace hooks {

/** Reads the file only when another saga is started or loaded. */
static const std::string& getSagaName(const char* filePath)
{
    static thread_local std::string lastFile;
    static thread_local std::string name;

    if (lastFile != filePath || name.empty()) {
        const auto header{readSagaHeader(filePath)};
        if (header && !header->name.empty()) {
            name = header->name;
        } else {
            name = std::filesystem::path{filePath}.stem().string();
            spdlog::error("[campaign] Failed to read saga name from '{:s}', file name is used",
                          filePath);
        }

        lastFile = filePath;
        spdlog::info("[campaign] Saga '{:s}', author '{:s}', file '{:s}'", name,
                     header ? header->author : "", filePath);
    }

    return name;
}

static std::string getRaceName(const game::LRaceCategory& race)
{
    const auto* races = *(*game::GlobalDataApi::get().getGlobalData())->races;
    for (const auto* it = races->data.bgn; it != races->data.end; ++it) {
        const auto* data = it->second->data;
        if (data->raceType.id == race.id) {
            const char* text = getGlobalText(data->name.id);
            return text ? text : "";
        }
    }

    return {};
}

static std::string getCampaignName(const game::CMidgardID& campaignId)
{
    const auto& campaignApi = game::CampaignListApi::get();

    game::CampaignListPtr campaigns{};
    campaignApi.get(&campaigns);
    if (!campaigns.data) {
        return {};
    }

    std::string result;
    if (const auto* campaign = campaignApi.findById(campaigns.data, &campaignId)) {
        const char* text = getGlobalText(campaign->data->name.id);
        result = text ? text : "";

        // Original campaigns of different races have the same name
        const auto race{getRaceName(campaign->data->playableRace)};
        if (!race.empty() && result.find(race) == std::string::npos) {
            result += fmt::format("{:s}({:s})", result.empty() ? "" : " ", race);
        }
    }

    // The game holds this list until it is closed, so it is never freed here
    --*campaigns.referenceCount;
    return result;
}

std::optional<CampaignInfo> getCampaignInfo(const game::CMidServerLogicCoreData* data)
{
    if (!data || data->multiplayerGame || !data->objectMap) {
        return {};
    }

    const auto* scenarioInfo = getScenarioInfo(data->objectMap);
    if (!scenarioInfo) {
        return {};
    }

    const std::string scenario{scenarioInfo->name ? scenarioInfo->name : ""};

    const auto& midgardApi = game::CMidgardApi::get();
    const char* sagaFile = midgardApi.getScenarioFilePath(midgardApi.instance());
    if (sagaFile && *sagaFile) {
        return CampaignInfo{true, getSagaName(sagaFile), scenario};
    }

    // All single scenarios belong to this campaign
    static const auto skirmishId{[]() {
        game::CMidgardID id{};
        game::CMidgardIDApi::get().fromString(&id, "C000CC0001");
        return id;
    }()};

    const auto& campaignId = scenarioInfo->campaignId;
    if (campaignId == skirmishId || campaignId == game::emptyId
        || campaignId == game::invalidId) {
        return {};
    }

    const auto name{getCampaignName(campaignId)};
    if (name.empty()) {
        return {};
    }

    return CampaignInfo{false, name, scenario};
}

} // namespace hooks
