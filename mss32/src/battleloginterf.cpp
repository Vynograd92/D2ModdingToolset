#include "battleloginterf.h"
#include "button.h"
#include "d2string.h"
#include "dialoginterf.h"
#include "interfaceutils.h"
#include "interfmanager.h"
#include "listbox.h"
#include "menubase.h"
#include "popupdialoginterf.h"
#include "smartptr.h"
#include "textboxinterf.h"
#include <cstdio>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <formattedtext.h>
#include <midunit.h>
#include <attack.h>
#include <spdlog/spdlog.h>
#include <unitutils.h>
#include <attackparams.h>
#include <attackutils.h>
#include <ussoldier.h>
#include <usunitimpl.h>
#include <game.h>
#include <gameutils.h>
#include <mempool.h>
#include <midplayer.h>
#include <battleviewerinterf.h>
#include <midgard.h>
#include <itemutils.h>
#include <itembase.h>

namespace hooks {

static std::map<int, std::vector<std::string>> g_playerLogs;
static bool g_isLogWindowOpen = false;

static std::vector<std::string> wrapText(const std::string& text, int maxWidth)
{
    using namespace game;

    std::vector<std::string> lines;
    if (text.empty()) {
        lines.push_back("");
        return lines;
    }

    FormattedTextPtr ptr;
    IFormattedTextApi::get().getFormattedText(&ptr);

    std::string currentLine;
    size_t i = 0;
    while (i < text.length()) {
        if (text[i] == '\n') {
            lines.push_back(currentLine);
            currentLine.clear();
            i++;
            continue;
        }

        size_t nextSpace = text.find_first_of(" \n", i);
        if (nextSpace == std::string::npos) {
            nextSpace = text.length();
        }

        std::string word = text.substr(i, nextSpace - i);

        std::string testLine = currentLine;
        if (!testLine.empty())
            testLine += " ";
        testLine += word;

        int width = 0;
        if (ptr.data) {
            width = ptr.data->vftable->getTextWidth(ptr.data, testLine.c_str());
        }

        if (width > maxWidth && !currentLine.empty()) {
            lines.push_back(currentLine);
            currentLine = word;
        } else {
            currentLine = testLine;
        }

        i = nextSpace;
        if (i < text.length() && text[i] == ' ') {
            i++;
        }
    }

    if (!currentLine.empty() || lines.empty()) {
        lines.push_back(currentLine);
    }

    if (ptr.data) {
        SmartPointerApi::get().createOrFree((SmartPointer*)&ptr, nullptr);
    }

    return lines;
}

void addBattleLogLine(const game::CMidgardID& playerId, const std::string& text)
{
    if (playerId == game::emptyId || playerId.value == 0x3F0000) {
        OutputDebugStringA("[Log] WARNING: Invalid playerId for log line!\n");
        return;
    }

    const int maxWidth = 345;
    auto lines = wrapText(text, maxWidth);

    auto& logs = g_playerLogs[playerId.value];
    for (const auto& line : lines) {
        logs.push_back(line);
    }
}

void clearBattleLog(const game::CMidgardID& playerId)
{
    if (playerId == game::emptyId || playerId.value == 0x3F0000)
        return;
    g_playerLogs[playerId.value].clear();
}

static void dbgLog(const char* msg)
{
    OutputDebugStringA(msg);
    OutputDebugStringA("\n");
}

CBattleLogInterf::CBattleLogInterf(game::CInterfManagerImpl* mgr, const game::CMidgardID& playerId)
    : m_mgr{mgr}
    , m_playerId{playerId}
{
    using namespace game;

    CPopupDialogInterfApi::get().constructor(this, dialogName, nullptr);

    setButtonCallback(*dialog, "BTN_CLOSE", (void*)closeBtnHandler, this);

    const auto& dialogApi = CDialogInterfApi::get();
    const auto& textBoxApi = CTextBoxInterfApi::get();
    const auto& listBoxApi = CListBoxInterfApi::get();
    const auto& menuBaseApi = CMenuBaseApi::get();
    const auto& smartPtrApi = SmartPointerApi::get();

    auto txtTitle = dialogApi.findTextBox(*dialog, "TXT_TITLE");
    if (txtTitle) {
        textBoxApi.setString(txtTitle, "Battle Log");
    }

    auto listBox = dialogApi.findListBox(*dialog, "LBOX_BODY");
    if (!listBox)
        return;

    using TextCallback = CMenuBaseApi::Api::ListBoxDisplayTextCallback;
    TextCallback callback{(TextCallback::Callback)displayHandler};

    SmartPointer functor;
    menuBaseApi.createListBoxDisplayTextFunctor(&functor, 0, (CMenuBase*)this, &callback);
    listBoxApi.assignDisplayTextFunctor(*dialog, "LBOX_BODY", dialogName, &functor, true);
    smartPtrApi.createOrFreeNoDtor(&functor, nullptr);

    const auto& lines = g_playerLogs[m_playerId.value];
    listBoxApi.setElementsTotal(listBox, (int)lines.size());
    listBoxApi.setSelectedIndex(listBox, 0);
}

void __fastcall CBattleLogInterf::closeBtnHandler(CBattleLogInterf* thisptr, int /*%edx*/)
{
    using namespace game;
    g_isLogWindowOpen = false;

    if (thisptr->m_mgr) {
        thisptr->m_mgr->game::CInterfManagerImpl::CInterfManager::vftable
            ->hideInterface(thisptr->m_mgr, (CInterface*)thisptr);
    }
    thisptr->vftable->destructor(thisptr, 1);
}

void __fastcall CBattleLogInterf::displayHandler(CBattleLogInterf* thisptr,
                                                 int /*%edx*/,
                                                 game::String* string,
                                                 bool /*selected*/,
                                                 int index)
{
    const auto& lines = g_playerLogs[thisptr->m_playerId.value];
    if (index < 0 || index >= (int)lines.size())
        return;

    game::StringApi::get().initFromString(string, lines[index].c_str());
}

// LOG
const char* getUnitLogName(game::CMidUnit* unit)
{
    using namespace game;

    if (!unit)
        return nullptr;

    if (unit->name.string)
        return unit->name.string;

    if (unit->transformed) {
        CMidgardID* origId = &unit->origTypeId;
        TUsUnitImpl* origImpl = getUnitImpl(origId);
        if (origImpl) {
            IUsSoldier* origSoldier = gameFunctions().castUnitImplToSoldier(origImpl);
            if (origSoldier)
                return origSoldier->vftable->getName(origSoldier);
        }
    }

    return getUnitName(unit);
}

void showBattleLog(game::CInterfManagerImpl* mgr, const game::CMidgardID& playerId)
{
    using namespace game;

    if (!mgr || g_isLogWindowOpen)
        return;

    g_isLogWindowOpen = true;
    auto* mem = (CBattleLogInterf*)Memory::get().allocate(sizeof(CBattleLogInterf));
    new (mem) CBattleLogInterf(mgr, playerId);
    mgr->game::CInterfManagerImpl::CInterfManager::vftable->showInterface(mgr,
                                                                          (game::CInterface*)mem);
}
void logHitAttack(bindings::AttackHitParamsView* params, const game::BattleMsgData* battleMsgData)
{
    using namespace game;

    const auto& battleApi = BattleMsgDataApi::get();

    const IMidgardObjectMap* objectMap = hooks::getObjectMap();

    IAttack* attack = params->attack;

    CMidUnit* attacker = gameFunctions().findUnitById(objectMap, params->attacker);
    const CMidgardID* attackerPlayer = &battleMsgData->attackerPlayerId;

    CMidUnit* target = gameFunctions().findUnitById(objectMap, params->target);
    const CMidgardID* targetPlayer = &battleMsgData->defenderPlayerId;

    const char* transformToName = "REDACTED";
    if (params->transformTo)
        transformToName = params->transformTo->vftable->getName(params->transformTo);

    char* attackKind = params->attackNumber == 1 ? "первичной атакой" : "вторичной атакой";

    attackKind = params->attackClass == "UseTalisman" ? "талисманом" : attackKind;
    attackKind = params->attackClass == "UseOrb" ? "сферой" : attackKind;

    const char* durationLabel = params->isLong ? "Длительный" : "На 1 раунд";

    bool attackerUnknown = false;
    const char* attackerNameRaw = getUnitLogName(attacker);
    if (!attackerNameRaw) {
        attackerNameRaw = "(неизвестный источник)";
        attackerUnknown = true;
    }

    bool targetUnknown = false;
    const char* targetNameRaw = getUnitLogName(target);
    if (!targetNameRaw) {
        targetNameRaw = "(неизвестная цель)";
        targetUnknown = true;
    }

    const char* BLUE = "\\c000;000;255;";
    const char* RED = "\\c255;000;000;";
    const char* BLACK = "\\c000;000;000;";

    auto colorUnit = [&](const CMidgardID* id, CMidUnit* unit,
                         const char* fallback) -> std::string {
        const char* name = getUnitLogName(unit);
        if (!name)
            return fmt::format("{}{}{}", BLACK, fallback, BLACK);

        const char* color = battleApi.isUnitAttacker(battleMsgData, id) ? BLUE : RED;
        return fmt::format("{}{}{}", color, name, BLACK);
    };

    const std::string attackerName = colorUnit(params->attacker, attacker,
                                               "(неизвестный источник)");
    const std::string targetName = colorUnit(params->target, target, "(неизвестная цель)");

    const auto& attackClass = params->attackClass;

    // --- Damage / Drain ---
    if (attackClass == "Damage" || attackClass == "Drain") {
        const int normalDamage = params->damage;
        const int critDamage = params->critDamage;
        const int totalDamage = normalDamage + critDamage;
        const int drain = params->drain;

        std::string msg = fmt::format("{} {} атакует {}. Всего урона: {}, обычный урон: {}",
                                      attackerName, attackKind, targetName, totalDamage,
                                      normalDamage);

        if (critDamage != 0)
            msg += fmt::format(", крит: {}", critDamage);

        if (drain != 0)
            msg += fmt::format(", вампиризм: {}", drain);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Heal ---
    if (attackClass == "Heal") {
        std::string msg = fmt::format("{} {} исцеляет {} на {} хп", attackerName,
                                      attackKind, targetName, params->heal);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- BestowWard ---
    if (attackClass == "BestowWard") {
        std::string msg = fmt::format("{} {} накладывает дар на {}. Дар: {}", attackerName,
                                      attackKind, targetName, attack->vftable->getName(attack));

        if (params->heal < 0)
            msg += ", Исцеление заблокировано сопротивлением";
        else if (params->heal > 0)
            msg += fmt::format(", Исцеление: {}", params->heal);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Shatter ---
    if (attackClass == "Shatter") {
        std::string msg = fmt::format("{} {} снижает броню {} на {}", attackerName,
                                      attackKind, targetName, params->damage);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Fear ---
    if (attackClass == "Fear") {
        std::string msg = fmt::format("{} {} пугает {}", attackerName, attackKind,
                                      targetName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Petrify ---
    if (attackClass == "Petrify") {
        std::string
            msg = fmt::format("{} {} накладывает окаменение на {}. Длительность: {}",
                              attackerName, attackKind, targetName, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Paralyze ---
    if (attackClass == "Paralyze") {
        std::string msg = fmt::format("{} {} накладывает паралич на {}. Длительность: {}",
                                      attackerName, attackKind, targetName, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- LowerInitiative ---
    if (attackClass == "LowerInitiative") {
        std::string msg = fmt::format(
            "{} {} накладывает снижение инициативы на {}. Длительность: {}", attackerName,
            attackKind, targetName, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- LowerDamage ---
    if (attackClass == "LowerDamage") {
        const int lowerDamage = getLowerDamage(params->attackLevel);
        std::string msg = fmt::format(
            "{} {} накладывает снижение урона уровня {} ({}) на {}. Длительность: {}",
            attackerName, attackKind, params->attackLevel, lowerDamage, targetName, durationLabel);

        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- BoostDamage ---
    if (attackClass == "BoostDamage") {
        const int boostDamage = getBoostDamage(params->attackLevel);
        std::string msg = fmt::format(
            "{} {} накладывает усиление урона уровня {} ({}) на {}. Длительность: {}",
            attackerName, attackKind, params->attackLevel, boostDamage, targetName, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Revive ---
    if (attackClass == "Revive") {
        std::string msg = fmt::format("{} {} воскрешает {} с {} хп", attackerName,
                                      attackKind, targetName, params->heal);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Doppelganger ---
    if (attackClass == "Doppelganger") {
        std::string msg = fmt::format("{} {} имитирует {}", attackerName, attackKind,
                                      targetName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Cure ---
    if (attackClass == "Cure") {
        std::string msg = fmt::format("{} {} очищает {}", attackerName, attackKind,
                                      targetName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- GiveAttack ---
    if (attackClass == "GiveAttack") {
        std::string msg = fmt::format("{} {} дает дополнительный ход {}", attackerName,
                                      attackKind, targetName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- TransformOther ---
    if (attackClass == "TransformOther") {
        std::string msg = fmt::format("{} {} трансформирует {} в {}", attackerName,
                                      attackKind, targetName, transformToName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- TransformSelf ---
    if (attackClass == "TransformSelf") {
        std::string msg = fmt::format("{} {} трансформируется в {}", attackerName,
                                      attackKind, transformToName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        if (targetPlayer != attackerPlayer)
            hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- Summon ---
    if (attackClass == "Summon") {
        std::string msg = fmt::format("{} {} призывает {}", attackerName, attackKind,
                                      targetName);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- DOT-attack ---
    if (attackClass == "Blister") {
        std::string
            msg = fmt::format("{} {} накладывает ожог на {}. Урон: {}. Длительность: {}",
                              attackerName, attackKind, targetName, params->damage, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }
    if (attackClass == "Frostbite") {
        std::string msg = fmt::format(
            "{} {} накладывает обморожение на {}. Урон: {}. Длительность: {}", attackerName,
            attackKind, targetName, params->damage, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }
    if (attackClass == "Poison") {
        std::string
            msg = fmt::format("{} {} накладывает яд на {}. Урон: {}. Длительность: {}",
                              attackerName, attackKind, targetName, params->damage, durationLabel);

        hooks::addBattleLogLine(*attackerPlayer, msg);
        hooks::addBattleLogLine(*targetPlayer, msg);
        return;
    }

    // --- DOT-effect ---
    if (attackClass == "BlisterEffect") {
        std::string msg = fmt::format("{} получает {} урона от ожога. Юнит-источник: {}",
                                      targetName, params->damage, attackerName);

        hooks::addBattleLogLine(*targetPlayer, msg);
        hooks::addBattleLogLine(*attackerPlayer, msg);
        return;
    }
    if (attackClass == "FrostbiteEffect") {
        std::string
            msg = fmt::format("{} получает {} урона от обморожения. Юнит-источник: {}",
                              targetName, params->damage, attackerName);

        hooks::addBattleLogLine(*targetPlayer, msg);
        hooks::addBattleLogLine(*attackerPlayer, msg);
        return;
    }
    if (attackClass == "PoisonEffect") {
        std::string msg = fmt::format("{} получает {} урона от яда. Юнит-источник: {}",
                                      targetName, params->damage, attackerName);

        hooks::addBattleLogLine(*targetPlayer, msg);
        hooks::addBattleLogLine(*attackerPlayer, msg);
        return;
    }

    if (attackClass == "UseTalisman" || attackClass == "UseOrb")
    {
        auto globalItem = hooks::getGlobalItemById(objectMap, params->itemId);

        std::string itemName = hooks::getGlobalText(globalItem->data->name.id);
        std::string msg = fmt::format("{} использует {}", attackerName,
                                      itemName);

        hooks::addBattleLogLine(*targetPlayer, msg);
        hooks::addBattleLogLine(*attackerPlayer, msg);
        return;
    }

    if (attackClass == "UsePotion")
    {
        auto globalItem = hooks::getGlobalItemById(objectMap, params->itemId);
        std::string itemName = hooks::getGlobalText(globalItem->data->name.id);
        std::string msg = fmt::format("{} использует {}.", attackerName, itemName);

        hooks::addBattleLogLine(*targetPlayer, msg);
        hooks::addBattleLogLine(*attackerPlayer, msg);

        return;
    }
}

} // namespace hooks
