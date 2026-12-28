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

#ifndef CAMPAIGNINFO_H
#define CAMPAIGNINFO_H

#include <optional>
#include <string>

namespace game {
struct CMidServerLogicCoreData;
} // namespace game

namespace hooks {

struct CampaignInfo
{
    bool saga;            /**< Custom saga (.csg), otherwise campaign from CCamp.dbf. */
    std::string name;     /**< Name of the saga or campaign. */
    std::string scenario; /**< Name of the current scenario. */
};

/** Returns empty optional if single scenario is played. Must be used by the server thread only. */
std::optional<CampaignInfo> getCampaignInfo(const game::CMidServerLogicCoreData* data);

} // namespace hooks

#endif // CAMPAIGNINFO_H
