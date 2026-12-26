/*
 * This file is part of the modding toolset for Disciples 2.
 * (https://github.com/VladimirMakeev/D2ModdingToolset)
 * Copyright (C) 2024 Stanislav Egorov.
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

#include "menumainhooks.h"
#include "gamesettings.h"
#include "mempool.h"
#include "menucustommain.h"
#include "midgard.h"
#include "savecleanup.h"
#include "usersettings.h"
#include <spdlog/spdlog.h>
#include <utility>

namespace hooks {

/** Deletes old autosaves and extra quick saves once per game launch. */
static void cleanSaveFolder()
{
    static bool cleaned{false};
    if (std::exchange(cleaned, true)) {
        return;
    }

    const int months = userSettings().saveMaxAgeMonths;
    const int quickSaves = userSettings().quickSavesMax;
    if (months <= 0 && quickSaves <= 0) {
        return;
    }

    const auto* midgard = game::CMidgardApi::get().instance();
    if (!midgard || !midgard->data || !midgard->data->settings || !*midgard->data->settings) {
        return;
    }

    const char* folder = (*midgard->data->settings)->saveGameFolder.string;
    if (!folder || !*folder) {
        return;
    }

    try {
        if (months > 0) {
            const auto result{removeOldSaves(folder, months)};
            spdlog::info("Autosaves older than {:d} months: {:d} deleted, {:d} failed to delete",
                         months, result.removed, result.failed);
        }

        if (quickSaves > 0) {
            const auto result{removeExtraQuickSaves(folder, quickSaves)};
            spdlog::info("Quick saves except the latest {:d}: {:d} deleted, {:d} failed to delete, "
                         "{:d} renumbered",
                         quickSaves, result.removed, result.failed, result.renamed);
        }
    } catch (const std::exception& e) {
        spdlog::error("Failed to clean the save folder: {:s}", e.what());
    } catch (...) {
        spdlog::error("Failed to clean the save folder: unknown error");
    }
}

game::CMenuMain* __stdcall menuMainCreateMenuHooked(game::CMenuPhase* menuPhase)
{
    using namespace game;

    cleanSaveFolder();

    auto menu = (CMenuCustomMain*)Memory::get().allocate(sizeof(CMenuCustomMain));
    new (menu) CMenuCustomMain(menuPhase);

    return menu;
}

} // namespace hooks
