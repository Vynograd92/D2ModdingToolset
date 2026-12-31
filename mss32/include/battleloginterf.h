//#ifndef BATTLELOGINTERF_H
//#define BATTLELOGINTERF_H
//
//#include "popupdialoginterf.h"
//#include <string>
//#include <vector>
//#include <attackparams.h>
//
//namespace game {
//struct CInterfManagerImpl;
//struct String;
//struct CMidUnit;
//} // namespace game
//
//namespace hooks {
//
///** Добавляет одну строку в лог боя. */
//void addBattleLogLine(const std::string& text);
//
///** Очищает весь лог боя. */
//void clearBattleLog();
//void showBattleLog(game::CInterfManagerImpl* mgr);
//void installGlobalHotkey(game::CInterfManagerImpl* mgr);
//void logHitAttack(bindings::AttackHitParamsView* params);
//
//struct CBattleLogInterf : public game::CPopupDialogInterf
//{
//    static constexpr char dialogName[] = "DLG_BATTLE_LOG";
//
//    explicit CBattleLogInterf(game::CInterfManagerImpl* mgr);
//
//protected:
//    static void __fastcall closeBtnHandler(CBattleLogInterf* thisptr, int /*%edx*/);
//    static void __fastcall displayHandler(CBattleLogInterf* thisptr,
//                                          int /*%edx*/,
//                                          game::String* string,
//                                          bool selected,
//                                          int index);
//
//private:
//    game::CInterfManagerImpl* m_mgr;
//};
//
//} // namespace hooks
//
//#endif // BATTLELOGINTERF_H
#ifndef BATTLELOGINTERF_H
#define BATTLELOGINTERF_H

#include "midgardid.h" // Для CMidgardID
#include "battleviewerinterf.h" // Для CMidgardID
#include "attackparams.h"
#include "popupdialoginterf.h"
#include <string>
#include <vector>

namespace game {
struct CInterfManagerImpl;
struct String;
struct CMidUnit;
struct CMidgardID;
struct BattleMsgData;
} // namespace game

namespace hooks {

void showBattleLog(game::CInterfManagerImpl* mgr, const game::CMidgardID& playerId);
void logHitAttack(bindings::AttackHitParamsView* params, const game::BattleMsgData* battleMsgData);
void addBattleLogLine(const game::CMidgardID& playerId, const std::string& text);
void clearBattleLog(const game::CMidgardID& playerId);

struct CBattleLogInterf : public game::CPopupDialogInterf
{
    static constexpr char dialogName[] = "DLG_BATTLE_LOG";

    explicit CBattleLogInterf(game::CInterfManagerImpl* mgr, const game::CMidgardID& playerId);

protected:
    static void __fastcall closeBtnHandler(CBattleLogInterf* thisptr, int /*%edx*/);
    static void __fastcall displayHandler(CBattleLogInterf* thisptr,
                                          int /*%edx*/,
                                          game::String* string,
                                          bool selected,
                                          int index);

private:
    game::CInterfManagerImpl* m_mgr;
    game::CMidgardID m_playerId;
};

} // namespace hooks
#endif
