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

#ifndef GAMECATALOG_H
#define GAMECATALOG_H

#include "categorylist.h"
#include "midgardid.h"
#include "scenariodataarray.h"

namespace game {

struct IGameCatalogVftable;
struct ICatalogValidate;
struct String;

/** List of scenarios or saved games shown in menus. */
struct IGameCatalog
{
    IGameCatalogVftable* vftable;
};

struct IGameCatalogVftable
{
    using Destructor = void(__thiscall*)(IGameCatalog* thisptr, char flags);
    Destructor destructor;

    using GetCount = int(__thiscall*)(const IGameCatalog* thisptr);
    GetCount getCount;

    using GetString = const char*(__thiscall*)(const IGameCatalog* thisptr, int index);
    GetString getFilePath;
    GetString getName;
    GetString getDescription;

    using GetInt = int(__thiscall*)(const IGameCatalog* thisptr, int index);
    GetInt getTurn;

    using GetDifficulty = Category<int>*(__thiscall*)(const IGameCatalog* thisptr,
                                                      Category<int>* difficulty,
                                                      int index);
    GetDifficulty getDifficulty;

    using GetRace = const Category<int>*(__thiscall*)(const IGameCatalog* thisptr, int index);
    GetRace getRace;

    using GetCampaignId = CMidgardID*(__thiscall*)(const IGameCatalog* thisptr,
                                                   CMidgardID* campaignId,
                                                   int index);
    GetCampaignId getCampaignId;

    /** Meaning unknown, CScensCatalog always returns 1. */
    GetInt method9;

    using GetRaces = void(__thiscall*)(const IGameCatalog* thisptr,
                                       int index,
                                       CategoryList* races);
    GetRaces getRaces;
};

assert_vftable_size(IGameCatalogVftable, 11);

struct CScensCatalog : public IGameCatalog
{
    ScenarioDataArrayWrapped* scenarios;
};

assert_size(CScensCatalog, 8);

struct SagaDataArray
{
    void* data;
};

assert_size(SagaDataArray, 4);

/** Custom sagas or their saves (.csg). */
struct CCustomCampaignCatalog : public IGameCatalog
{
    SagaDataArray* sagas;
};

assert_size(CCustomCampaignCatalog, 8);

struct CMergedCatalog : public IGameCatalog
{
    void* data;
};

assert_size(CMergedCatalog, 8);

namespace GameCatalogApi {

struct Api
{
    /** Reads headers of all .sg files in exportsFolder, subfolders are ignored. */
    using ScenarioDataArrayCtor =
        ScenarioDataArrayWrapped*(__thiscall*)(ScenarioDataArrayWrapped* thisptr,
                                               const char* scenariosFolder,
                                               const char* exportsFolder,
                                               ICatalogValidate* catalogValidate,
                                               void* comparator);
    ScenarioDataArrayCtor scenarioDataArrayCtor;

    /** Takes ownership of scenarios. */
    using ScensCatalogCtor = CScensCatalog*(__thiscall*)(CScensCatalog* thisptr,
                                                         ScenarioDataArrayWrapped* scenarios);
    ScensCatalogCtor scensCatalogCtor;

    /** Reads headers of all .csg files in the folder, subfolders are ignored. */
    using SagaDataArrayCtor = SagaDataArray*(__thiscall*)(SagaDataArray* thisptr,
                                                          const char* folder,
                                                          int filter);
    SagaDataArrayCtor sagaDataArrayCtor;

    /** Takes ownership of sagas. */
    using SagaCatalogCtor = CCustomCampaignCatalog*(__thiscall*)(CCustomCampaignCatalog* thisptr,
                                                                 SagaDataArray* sagas);
    SagaCatalogCtor sagaCatalogCtor;

    /** Copies contents of both catalogs and destroys them. */
    using MergedCatalogCtor = CMergedCatalog*(__thiscall*)(CMergedCatalog* thisptr,
                                                           IGameCatalog* first,
                                                           IGameCatalog* second);
    MergedCatalogCtor mergedCatalogCtor;

    /** Creates texts describing catalog element, used by menus and interfaces. */
    using GetDescriptionTexts = void(__stdcall*)(const IGameCatalog* catalog,
                                                 int index,
                                                 String* description,
                                                 String* info);
    GetDescriptionTexts getDescriptionTexts;
};

Api& get();

} // namespace GameCatalogApi

} // namespace game

#endif // GAMECATALOG_H
