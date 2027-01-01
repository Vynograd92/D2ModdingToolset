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

#include "turnreplay.h"
#include "2dengine.h"
#include "cmdbattlestartmsg.h"
#include "cmdstackvisitmsg.h"
#include "commandmsg.h"
#include "fortification.h"
#include "game.h"
#include "gameimages.h"
#include "gamereferencedata.h"
#include "gameutils.h"
#include "globaldata.h"
#include "groundcat.h"
#include "image2decorator.h"
#include "image2text.h"
#include "interfmanager.h"
#include "mapgraphics.h"
#include "maptexts.h"
#include "mempool.h"
#include "midanim2.h"
#include "middatacache.h"
#include "midgard.h"
#include "midgardmap.h"
#include "midgardmapfog.h"
#include "midplayer.h"
#include "midruin.h"
#include "midsite.h"
#include "midstack.h"
#include "originalfunctions.h"
#include "phase.h"
#include "scenarioinfo.h"
#include "sitecategories.h"
#include "sitecategoryhooks.h"
#include "strategicspell.h"
#include "tileinfo.h"
#include "uievent.h"
#include "usersettings.h"
#include "utils.h"
#include <algorithm>
#include <cstring>
#include <deque>
#include <fmt/format.h>
#include <map>
#include <string>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

namespace hooks {

namespace {

using game::CMidgardID;
using game::CMqPoint;
using ImageNames = std::vector<std::string>;

/** Position in the path of a stack. */
struct Step
{
    CMqPoint position;
    bool visible;
    ImageNames stackImages;
    ImageNames shadowImages;
};

struct Event
{
    /** Empty for everything except movement. */
    std::vector<Step> path;
    CMidgardID stackId{game::emptyId};

    /** Camera does not move if there is no position. */
    bool hasPosition{};
    CMqPoint position{};
    std::string caption;
    /** Image from IsoCmon.ff or IsoSpell.ff. */
    std::string image;
    bool spellImage{};
};

struct Turn
{
    CMidgardID playerId;
    std::string playerName;
    int number;
    std::vector<Event> events;
};

/** Key is id of the player who saw the turns, hotseat players do not share them. */
std::map<int, std::deque<Turn>> recordedTurns;

/** All players of the current hotseat game. */
std::vector<CMidgardID> hotseatPlayers;

void clearRecords()
{
    recordedTurns.clear();
    hotseatPlayers.clear();
}

/** Own turns with everything between them are enough for both replays. */
constexpr int ownTurnsMax{3};

constexpr std::uint32_t timerInterval{15};
/** The same speed as animation of the map. */
constexpr int frameTime{66};
constexpr int pathEndTime{300};
constexpr CMqPoint textSize{420, 48};
constexpr char textFormat[]{"\\fMedBold;\\hC;\\vT;\\c255;240;160;\\o000;000;000;"};

struct Replay
{
    bool active{};
    game::UiEvent timer{};
    const game::CPhase* phase{};

    std::vector<Turn> turns;
    std::size_t turn{};
    std::size_t event{};
    std::uint32_t eventStart{};
    bool eventStarted{};

    /** Position of the current stack on the map in pixels. */
    CMqPoint position{};
    std::size_t step{};
    CMqPoint initialCamera{};

    std::map<std::string, ImagePtr> stackImages;
    ImagePtr eventImage;
    ImagePtr caption;
    ImagePtr title;
};

/** Never destroyed: images can not be freed after the renderer. */
Replay& replay{*new Replay};

/** Calls the function with graphics of the map if there is a map. */
template <typename Function>
void withMapGraphics(Function function)
{
    const auto& api{game::MapGraphicsApi::get()};
    game::MapGraphicsPtr graphics{};
    api.getMapGraphics(&graphics);
    if (graphics.data && *graphics.data && (*graphics.data)->engine2d) {
        function(graphics.data);
    }

    api.setMapGraphics(&graphics, nullptr);
}

CMqPoint tileToPixels(const CMqPoint& tile)
{
    return {(tile.x - tile.y) * 32, (tile.x + tile.y) * 16};
}

/** Pixel of the map in the top left corner of the screen. */
CMqPoint getCamera()
{
    CMqPoint camera{};
    withMapGraphics([&camera](game::MapGraphics** graphics) {
        camera = (*graphics)->engine2d->data->textureCoordScreenStart;
    });

    return camera;
}

/** Shows tile with the top left corner in the specified pixel in the center of the screen. */
void centerCamera(const CMqPoint& pixels)
{
    withMapGraphics([&pixels](game::MapGraphics** graphics) {
        const CMqPoint origin{};
        game::MapGraphicsApi::get().centerCamera(graphics, &origin, pixels.x, pixels.y);
    });
}

void restoreCamera(const CMqPoint& camera)
{
    CMqPoint pixels{camera};
    withMapGraphics([&pixels](game::MapGraphics** graphics) {
        const auto& area{(*graphics)->isoViewArea};
        pixels.x += (area.right - area.left) / 2 - 32;
        pixels.y += (area.bottom - area.top) / 2 - 16;
    });

    centerCamera(pixels);
}

/** Calls a function of the game that fills the list of names. */
template <typename Function>
ImageNames getNames(Function function)
{
    using namespace game;

    const auto& memory{Memory::get()};
    using Node = ListNode<String>;

    const auto head{static_cast<Node*>(memory.allocate(sizeof(Node)))};
    std::memset(head, 0, sizeof(Node));
    head->next = head;
    head->prev = head;

    List<String> list{};
    list.head = head;

    const auto& imagesApi{GameImagesApi::get()};
    GameImagesPtr images{};
    imagesApi.getGameImages(&images);
    function(&list, *images.data);
    imagesApi.createOrFreeGameImages(&images, nullptr);

    ImageNames names;
    for (auto node = head->next; node != head;) {
        const auto next{node->next};
        if (node->data.string) {
            names.emplace_back(node->data.string);
        }

        StringApi::get().free(&node->data);
        memory.freeNonZero(node);
        node = next;
    }

    memory.freeNonZero(head);
    return names;
}

/** See 0x5eebed in Akella version. */
int getFacing(const CMqPoint& from, const CMqPoint& to)
{
    if (from.x > to.x) {
        return from.y < to.y ? 1 : from.y > to.y ? 3 : 2;
    }

    if (from.x < to.x) {
        return from.y < to.y ? 7 : from.y > to.y ? 5 : 6;
    }

    return from.y >= to.y ? 4 : 0;
}

bool isVisible(const game::IMidgardObjectMap* objectMap,
               const game::CMidgardMapFog* fog,
               const CMqPoint& position)
{
    bool fogged{true};
    return fog && game::CMidgardMapFogApi::get().getFog(fog, &fogged, &position) && !fogged;
}

bool isWater(const game::IMidgardObjectMap* objectMap, const CMqPoint& position)
{
    const auto map{getMidgardMap(objectMap)};
    game::LGroundCategory ground{};
    return map && game::CMidgardMapApi::get().getGround(map, &ground, &position, objectMap)
           && ground.id == game::GroundCategories::get().water->id;
}

template <typename T>
const T& getField(const game::CCommandMsg* command, std::size_t offset)
{
    return *reinterpret_cast<const T*>(reinterpret_cast<const char*>(command) + offset);
}

bool createMovement(const game::CCommandMsg* command,
                    const game::IMidgardObjectMap* objectMap,
                    const CMidgardID& viewerId,
                    const game::CMidgardMapFog* fog,
                    Event& event)
{
    using namespace game;

    const auto& stackId{getField<CMidgardID>(command, 20)};
    const auto& positions{getField<List<CMqPoint>>(command, 28)};
    const auto stack{getStack(objectMap, &stackId)};
    if (!stack || positions.length < 2 || (stack->invisible && stack->ownerId != viewerId)) {
        return false;
    }

    std::vector<CMqPoint> tiles;
    for (const auto& position : positions) {
        tiles.push_back(position);
    }

    std::map<std::pair<int, bool>, std::pair<ImageNames, ImageNames>> images;
    const auto& imagesApi{GameImagesApi::get()};
    bool anyVisible{false};
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        const bool last{i + 1 == tiles.size()};
        const auto& tile{tiles[i]};
        const auto& next{last ? tile : tiles[i + 1]};
        const int facing{last ? getFacing(tiles[i - 1], tile) : getFacing(tile, next)};

        // Fog is not removed by the command yet, but the player sees own stack
        const bool visible{stack->ownerId == viewerId || isVisible(objectMap, fog, tile)};
        anyVisible |= visible;

        const auto key{std::make_pair(facing, isWater(objectMap, next))};
        auto it{images.find(key)};
        if (it == images.end()) {
            const auto getStackNames{[&](GameImagesApi::Api::GetStackImageNames function) {
                return getNames([&](List<String>* names, const GameImages* gameImages) {
                    function(names, gameImages->isoUnit, objectMap, &stackId, facing, &next, 0);
                });
            }};

            it = images
                     .emplace(key, std::make_pair(getStackNames(imagesApi.getStackImageNames),
                                                  getStackNames(imagesApi.getStackShadowNames)))
                     .first;
        }

        event.path.push_back({tile, visible, it->second.first, it->second.second});
    }

    event.stackId = stackId;
    return anyVisible;
}

bool setPosition(Event& event,
                 const game::IMidgardObjectMap* objectMap,
                 const game::CMidgardMapFog* fog,
                 const CMqPoint& position)
{
    event.hasPosition = true;
    event.position = position;
    return isVisible(objectMap, fog, position);
}

bool createSpell(const game::CCommandMsg* command,
                 const game::IMidgardObjectMap* objectMap,
                 const CMidgardID& viewerId,
                 const game::CMidgardMapFog* fog,
                 Event& event)
{
    using namespace game;

    const auto& casterId{getField<CMidgardID>(command, 16)};
    const auto& spellId{getField<CMidgardID>(command, 20)};
    if (!setPosition(event, objectMap, fog, getField<CMqPoint>(command, 24))) {
        // The game shows spells of other players without position by shaking the screen
        if (casterId != viewerId) {
            return false;
        }

        event.hasPosition = false;
    }

    const auto& globalApi{GlobalDataApi::get()};
    const auto spell{static_cast<const TStrategicSpell*>(
        globalApi.findById((*globalApi.getGlobalData())->spells, &spellId))};
    if (!spell) {
        return false;
    }

    event.caption = getGlobalText(spell->data->name.id);
    const auto idString{idToString(&spellId)};
    const auto names{getNames([&idString](List<String>* names, const GameImages* images) {
        GameImagesApi::get().getImageNames(names, images->isoSpell, idString.c_str(),
                                           idString.length(), idString.length());
    })};
    if (!names.empty()) {
        event.image = names.front();
        event.spellImage = true;
    }

    return true;
}

CMqPoint getEntrance(const game::IMapElement& element)
{
    return getObjectEntrance(element.position, element.sizeX, element.sizeY);
}

std::string getSiteText(const game::CMidSite& site)
{
    const auto& categories{game::SiteCategories::get()};
    const auto id{site.siteCategory.id};

    auto text{ReferenceText::ReplayMerchant};
    if (id == categories.mageTower->id) {
        text = ReferenceText::ReplayMageTower;
    } else if (id == categories.mercenaries->id) {
        text = ReferenceText::ReplayMercenaries;
    } else if (id == categories.trainer->id) {
        text = ReferenceText::ReplayTrainer;
    } else if (customSiteCategories().exists && id == customSiteCategories().resourceMarket.id) {
        text = ReferenceText::ReplayResourceMarket;
    }

    const std::string type{getReferenceText(text)};
    const std::string title{site.title.string ? site.title.string : ""};
    return title.empty() || title == type ? type : fmt::format("{:s}: {:s}", type, title);
}

/** The server sends visits only to the owner of the stack. */
bool createVisit(const CMidgardID& stackId,
                 const CMidgardID& siteId,
                 const game::IMidgardObjectMap* objectMap,
                 const CMidgardID& viewerId,
                 const game::CMidgardMapFog* fog,
                 Event& event)
{
    using namespace game;

    const auto stack{getStack(objectMap, &stackId)};
    const auto site{CMidgardIDApi::get().getType(&siteId) == IdType::Site
                        ? static_cast<const CMidSite*>(
                              objectMap->vftable->findScenarioObjectById(objectMap, &siteId))
                        : nullptr};
    if (!stack || !site || stack->ownerId != viewerId) {
        return false;
    }

    event.caption = getSiteText(*site);
    setPosition(event, objectMap, fog, getEntrance(site->mapElement));
    return true;
}

bool createEvent(const game::CCommandMsg* command,
                 const game::IMidgardObjectMap* objectMap,
                 const CMidgardID& viewerId,
                 const game::CMidgardMapFog* fog,
                 Event& event)
{
    using namespace game;

    switch (command->vftable->getId(command)) {
    case CommandMsgId::MoveStack:
        return createMovement(command, objectMap, viewerId, fog, event);

    case CommandMsgId::StackVisit: {
        const auto visit{static_cast<const CCmdStackVisitMsg*>(command)};
        return createVisit(visit->visitorStackId, visit->siteId, objectMap, viewerId, fog, event);
    }

    case CommandMsgId::CastSpell:
        return createSpell(command, objectMap, viewerId, fog, event);

    case CommandMsgId::BattleStart: {
        const auto& battle{static_cast<const CCmdBattleStartMsg*>(command)->battleMsgData};
        const auto stack{getStack(objectMap, &battle.attackerGroupId)};
        event.caption = getReferenceText(ReferenceText::ReplayBattle);
        event.image = "ABATTLE";
        return stack && setPosition(event, objectMap, fog, stack->position);
    }

    case CommandMsgId::CreateStack:
        event.caption = getReferenceText(ReferenceText::ReplayNewStack);
        return setPosition(event, objectMap, fog, getField<CMqPoint>(command, 28));

    case CommandMsgId::PickupBag:
        event.caption = getReferenceText(ReferenceText::ReplayItems);
        return setPosition(event, objectMap, fog, getField<CMqPoint>(command, 16));

    case CommandMsgId::LootRuin: {
        const auto ruin{getRuin(objectMap, &getField<CMidgardID>(command, 16))};
        event.caption = getReferenceText(ReferenceText::ReplayRuin);
        return ruin && setPosition(event, objectMap, fog, getEntrance(ruin->mapElement));
    }

    case CommandMsgId::ChangeOwner: {
        const auto& objectId{getField<CMidgardID>(command, 16)};
        const auto fort{CMidgardIDApi::get().getType(&objectId) == IdType::Fortification
                            ? getFort(objectMap, &objectId)
                            : nullptr};
        event.caption = getReferenceText(ReferenceText::ReplayCapture);
        return fort && setPosition(event, objectMap, fog, getEntrance(fort->mapElement));
    }
    }

    return false;
}

bool isRecorded(game::CommandMsgId id)
{
    using game::CommandMsgId;

    switch (id) {
    case CommandMsgId::BeginTurn: // Separates turns
    case CommandMsgId::MoveStack:
    case CommandMsgId::StackVisit:
    case CommandMsgId::CastSpell:
    case CommandMsgId::BattleStart:
    case CommandMsgId::CreateStack:
    case CommandMsgId::PickupBag:
    case CommandMsgId::LootRuin:
    case CommandMsgId::ChangeOwner:
        return true;
    }

    return false;
}

/** Turns of the previous game or of the state before loading must not be shown. */
void resetRecords(const game::IMidgardObjectMap* objectMap, int turnNumber)
{
    static const game::CPhase* lastPhase{};
    static const game::IMidgardObjectMap* lastMap{};
    static int lastTurn{};

    const auto phase{getClientPhase()};
    if (phase != lastPhase || objectMap != lastMap || turnNumber < lastTurn) {
        clearRecords();
    }

    lastPhase = phase;
    lastMap = objectMap;
    lastTurn = turnNumber;
}

void addTurn(std::deque<Turn>& turns,
             const game::IMidgardObjectMap* objectMap,
             const CMidgardID& viewerId,
             const CMidgardID& turnPlayerId,
             int number)
{
    const auto player{getPlayer(objectMap, &turnPlayerId)};
    const auto name{player ? player->name.string : nullptr};
    turns.push_back({turnPlayerId, name ? name : "", number, {}});

    const auto isOwn{[&viewerId](const Turn& turn) {
        return turn.playerId == viewerId;
    }};
    while (std::count_if(turns.begin(), turns.end(), isOwn) > ownTurnsMax) {
        turns.pop_front();
    }
}

void recordCommand(const CMidgardID& viewerId,
                   const CMidgardID& turnPlayerId,
                   const game::CCommandMsg* command,
                   const game::IMidgardObjectMap* objectMap,
                   int turnNumber)
{
    using namespace game;

    const auto viewer{getPlayer(objectMap, &viewerId)};
    if (!viewer) {
        return;
    }

    auto& turns{recordedTurns[viewerId.value]};
    if (turns.empty() || turns.back().playerId != turnPlayerId
        || turns.back().number != turnNumber) {
        addTurn(turns, objectMap, viewerId, turnPlayerId, turnNumber);
    }

    Event event{};
    if (!createEvent(command, objectMap, viewerId, getFog(objectMap, viewer), event)) {
        return;
    }

    auto& events{turns.back().events};
    if (!event.path.empty() && !events.empty() && events.back().stackId == event.stackId
        && !events.back().path.empty()) {
        // The stack was moved further
        auto& path{events.back().path};
        const auto& end{path.back().position};
        const auto& start{event.path.front().position};
        if (end.x == start.x && end.y == start.y) {
            path.pop_back();
            path.insert(path.end(), event.path.begin(), event.path.end());
            return;
        }
    }

    events.push_back(std::move(event));
}

void recordCommand(const CMidgardID& playerId,
                   const CMidgardID& turnPlayerId,
                   const game::CCommandMsg* command,
                   const game::IMidgardObjectMap* objectMap)
{
    const auto commandId{command->vftable->getId(command)};
    if (!isRecorded(commandId)) {
        return;
    }

    const auto info{getScenarioInfo(objectMap)};
    const int turnNumber{info ? info->currentTurn : 0};
    resetRecords(objectMap, turnNumber);

    recordCommand(playerId, turnPlayerId, command, objectMap, turnNumber);

    const auto data{game::CMidgardApi::get().instance()->data};
    if (!data->multiplayerGame || !data->hotseatGame) {
        return;
    }

    // Search checks all objects of the scenario, it is too slow for each command
    if (hotseatPlayers.empty()) {
        forEachScenarioObject(objectMap, game::IdType::Player,
                              [](const game::IMidScenarioObject* object) {
                                  hotseatPlayers.push_back(object->id);
                              });
    }

    // Other hotseat players do not look at the screen now, but they will want to see this
    for (const auto& id : hotseatPlayers) {
        // Players can become human after the first command of the loaded game
        const auto player{id != playerId ? getPlayer(objectMap, &id) : nullptr};
        if (player && player->isHuman) {
            recordCommand(id, turnPlayerId, command, objectMap, turnNumber);
        }
    }
}

ImagePtr createText(const std::string& text,
                    const CMqPoint& size = textSize,
                    const std::string& format = textFormat)
{
    using namespace game;

    const auto image{static_cast<CImage2Text*>(Memory::get().allocate(sizeof(CImage2Text)))};
    CImage2TextApi::get().constructor(image, size.x, size.y);
    CImage2TextApi::get().setText(image, (format + text).c_str());
    return ImagePtr{image};
}

ImagePtr loadImage(game::GameImageDataWrapper* game::GameImages::* storage, const std::string& name)
{
    using namespace game;

    const auto& imagesApi{GameImagesApi::get()};
    GameImagesPtr images{};
    imagesApi.getGameImages(&images);
    ImagePtr image{
        imagesApi.getImage((*images.data)->*storage, name.c_str(), 0, false, (*images.data)->log)};
    imagesApi.createOrFreeGameImages(&images, nullptr);
    return image;
}

const Event* getEvent()
{
    if (replay.turn >= replay.turns.size()) {
        return nullptr;
    }

    const auto& events{replay.turns[replay.turn].events};
    return replay.event < events.size() ? &events[replay.event] : nullptr;
}

bool isMapOnTop()
{
    game::InterfManagerImplPtr manager{};
    game::CInterfManagerImplApi::get().get(&manager);
    const bool onTop{manager.data && isMapVisible(manager.data)};
    game::SmartPointerApi::get().createOrFree((game::SmartPointer*)&manager, nullptr);
    return onTop;
}

void startEvent(const Event& event)
{
    replay.eventStarted = true;
    replay.eventStart = GetTickCount();
    replay.step = 0;
    replay.eventImage.reset();
    replay.caption = event.caption.empty() ? nullptr : createText(event.caption);

    if (replay.event == 0) {
        const auto& turn{replay.turns[replay.turn]};
        const std::string title{turn.playerName.empty()
                                    ? getReferenceText(ReferenceText::Replay)
                                    : fmt::format("{:s}: {:s} ({:d})",
                                                  getReferenceText(ReferenceText::Replay),
                                                  turn.playerName, turn.number)};
        const auto& place{mapTexts().replay};
        replay.title = createText(title, place.exists() ? place.getSize() : textSize,
                                  place.format.empty() ? textFormat : place.format);
    }

    if (!event.image.empty()) {
        replay.eventImage = loadImage(event.spellImage ? &game::GameImages::isoSpell
                                                       : &game::GameImages::isoCmon,
                                      event.image);
    }

    for (const auto& step : event.path) {
        for (const auto& names : {step.shadowImages, step.stackImages}) {
            for (const auto& name : names) {
                if (!replay.stackImages.count(name)) {
                    replay.stackImages[name] = loadImage(&game::GameImages::isoUnit, name);
                }
            }
        }
    }

    if (event.hasPosition) {
        replay.position = tileToPixels(event.position);
        centerCamera(replay.position);
    }
}

bool isStepVisible(const Event& event, std::size_t step)
{
    const auto& path{event.path};
    return path[step].visible && (step + 1 >= path.size() || path[step + 1].visible);
}

/** Returns false if the event is over. */
bool updateEvent(const Event& event, int time)
{
    if (event.path.empty()) {
        return time < userSettings().turnReplay.eventTime;
    }

    // Hidden parts of the path are skipped
    const int tileTime{userSettings().turnReplay.tileTime};
    int visibleTime{time};
    bool moved{false};
    std::size_t step{0};
    for (; step + 1 < event.path.size(); ++step) {
        if (!isStepVisible(event, step)) {
            continue;
        }

        moved = true;
        if (visibleTime < tileTime) {
            break;
        }

        visibleTime -= tileTime;
    }

    replay.step = step;
    replay.position = tileToPixels(event.path[step].position);
    if (step + 1 < event.path.size()) {
        const auto next{tileToPixels(event.path[step + 1].position)};
        replay.position.x += (next.x - replay.position.x) * visibleTime / tileTime;
        replay.position.y += (next.y - replay.position.y) * visibleTime / tileTime;
    } else if (!isStepVisible(event, step)
               || visibleTime >= (moved ? pathEndTime : userSettings().turnReplay.eventTime)) {
        // The stack that came from the fog is shown longer
        return false;
    }

    centerCamera(replay.position);
    return true;
}

void __fastcall replayTimerCallback(void* /*thisptr*/, int /*%edx*/)
{
    if (!replay.active) {
        return;
    }

    if (getClientPhase() != replay.phase || !isMapOnTop()) {
        stopTurnReplay();
        return;
    }

    const auto event{getEvent()};
    if (!event) {
        replay.event = 0;
        if (++replay.turn >= replay.turns.size()) {
            stopTurnReplay();
        }

        return;
    }

    if (!replay.eventStarted) {
        startEvent(*event);
    }

    if (!updateEvent(*event, static_cast<int>(GetTickCount() - replay.eventStart))) {
        replay.eventStarted = false;
        ++replay.event;
    }
}

std::vector<Turn> getTurns(TurnReplay type, const CMidgardID& viewerId)
{
    std::vector<Turn> result;
    const auto it{recordedTurns.find(viewerId.value)};
    if (it == recordedTurns.end()) {
        return result;
    }

    const auto& turns{it->second};
    if (type == TurnReplay::Own) {
        for (auto turn = turns.rbegin(); turn != turns.rend(); ++turn) {
            if (turn->playerId == viewerId && !turn->events.empty()) {
                result.push_back(*turn);
                break;
            }
        }

        return result;
    }

    auto turn{turns.rbegin()};
    while (turn != turns.rend() && turn->playerId == viewerId) {
        ++turn;
    }

    for (; turn != turns.rend() && turn->playerId != viewerId; ++turn) {
        if (!turn->events.empty()) {
            result.insert(result.begin(), *turn);
        }
    }

    return result;
}

/** Draws image the same way as the game places it on a tile, see 0x546421 in Akella version. */
void drawOnTile(const game::IMqImage2* image,
                game::IMqRenderer2* renderer,
                const CMqPoint& tile,
                const game::CMqRect& area)
{
    if (!image) {
        return;
    }

    CMqPoint size{};
    image->vftable->getSize(image, &size);
    renderImage(image, renderer, {tile.x + 32 - size.x / 2, tile.y + 16 - size.y / 2}, &area);
}

void setFrame(game::IMqImage2* image, int time)
{
    const auto count{image ? image->vftable->getImagesCount(image) : 0};
    if (count > 1) {
        image->vftable->setImageIndex(image, (time / frameTime) % count);
    }
}

} // namespace

bool __stdcall createCommandMsgAnimationHooked(const game::CMidgardID* playerId,
                                               const game::CMidgardID* turnPlayerId,
                                               const game::CCommandMsg* command,
                                               const game::IMidgardObjectMap* objectMap,
                                               game::CMidAnim2System* animSystem,
                                               game::List<game::IMidAnim2*>* animations)
{
    // Objects are not changed by the command yet
    recordCommand(*playerId, *turnPlayerId, command, objectMap);

    const auto result{getOriginalFunctions().createCommandMsgAnimation(playerId, turnPlayerId,
                                                                       command, objectMap,
                                                                       animSystem, animations)};
    if (animations->length) {
        stopTurnReplay();
    }

    return result;
}

void startTurnReplay(TurnReplay type)
{
    using namespace game;

    stopTurnReplay();

    const auto phase{getClientPhase()};
    const auto playerId{phase ? CPhaseApi::get().getCurrentPlayerId(phase) : nullptr};
    if (!userSettings().turnReplay.enabled || !playerId || !isMapOnTop()) {
        return;
    }

    replay.turns = getTurns(type, *playerId);
    if (replay.turns.empty()) {
        Event event{};
        event.caption = getReferenceText(ReferenceText::ReplayEmpty);
        replay.turns.push_back({emptyId, "", 0, {event}});
    }

    replay.phase = phase;
    replay.turn = 0;
    replay.event = 0;
    replay.eventStarted = false;
    replay.initialCamera = getCamera();
    replay.active = true;
    createTimerEvent(&replay.timer, nullptr, replayTimerCallback, timerInterval);
}

void stopTurnReplay()
{
    if (!replay.active) {
        return;
    }

    replay.active = false;
    game::UiEventApi::get().destructor(&replay.timer);
    replay.timer = {};

    replay.turns.clear();
    replay.stackImages.clear();
    replay.eventImage.reset();
    replay.caption.reset();
    replay.title.reset();

    if (getClientPhase() == replay.phase) {
        restoreCamera(replay.initialCamera);
    }
}

bool isTurnReplayActive()
{
    return replay.active;
}

void drawTurnReplay(const game::CInterfManagerImpl* manager, game::IMqRenderer2* renderer)
{
    // The function is called for each frame, including menus and loading screens between games
    if (!recordedTurns.empty() && !getClientPhase()) {
        clearRecords();
    }

    const auto event{replay.active && replay.eventStarted ? getEvent() : nullptr};
    if (!event || !isMapVisible(manager)) {
        return;
    }

    game::CMqRect area{};
    withMapGraphics([&area](game::MapGraphics** graphics) { area = (*graphics)->isoViewArea; });

    const auto camera{getCamera()};
    const CMqPoint tile{replay.position.x - camera.x + area.left,
                        replay.position.y - camera.y + area.top};
    const int time{static_cast<int>(GetTickCount() - replay.eventStart)};
    const int textX{(area.left + area.right - textSize.x) / 2};

    if (!event->path.empty() && isStepVisible(*event, replay.step)) {
        const auto& step{event->path[replay.step]};
        for (const auto& names : {step.shadowImages, step.stackImages}) {
            for (const auto& name : names) {
                const auto image{replay.stackImages[name].get()};
                setFrame(image, time);
                drawOnTile(image, renderer, tile, area);
            }
        }
    }

    if (event->hasPosition) {
        setFrame(replay.eventImage.get(), time);
        drawOnTile(replay.eventImage.get(), renderer, tile, area);
    }

    if (replay.caption) {
        const CMqPoint position{event->hasPosition
                                    ? CMqPoint{tile.x + 32 - textSize.x / 2, tile.y + 40}
                                    : CMqPoint{textX, area.top + 60}};
        renderImage(replay.caption.get(), renderer, position, &area);
    }

    if (replay.title) {
        const auto& place{mapTexts().replay};
        renderImage(replay.title.get(), renderer,
                    place.exists() ? place.getPosition(area) : CMqPoint{textX, area.top + 20},
                    &area);
    }
}

} // namespace hooks
