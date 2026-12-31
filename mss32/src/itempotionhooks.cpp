#include "itempotionhooks.h"
#include "dbtable.h"
#include "mempool.h"
#include "originalfunctions.h"
#include <limits>
#include <idview.h>

namespace hooks {

static void readPotionExtraFields(int* itemCat,
                                  int* hpPotion,
                                  int* xpPotion,
                                  bool* canRevive,
                                  game::CMidgardID* modPotion,
                                  game::CDBTable* dbTable)
{
    using namespace game;

    const auto& db = CDBTableApi::get();
    const auto& idApi = CMidgardIDApi::get();
    const auto& stringApi = StringApi::get();

    int item_Cat = 0;
    int hp_Potion = 0;
    int xp_Potion = 0;
    bool can_Revive = false;
    CMidgardID mod_Potion = invalidId;


    db.readIntWithBoundsCheck(&item_Cat, dbTable, "ITEM_CAT", 0, 14);

    try{
        db.readIntWithBoundsCheck(&hp_Potion, dbTable, "HP_POTION", std::numeric_limits<int>::min(), std::numeric_limits<int>::max());
    }
    catch (...)
    { 
        hp_Potion = 0;
    }

    try {

        db.readIntWithBoundsCheck(&xp_Potion, dbTable, "XP_POTION", std::numeric_limits<int>::min(),
                                  std::numeric_limits<int>::max());
    }
    catch (...)
    { 
        xp_Potion = 0;
    }
    
    try {
        String idString{};

        db.readString(&idString, dbTable, "MOD_POTION");
        if (idString.string) {
            CMidgardID modID;
            idApi.fromString(&modID, idString.string);
            mod_Potion = modID;
            stringApi.free(&idString);
        }

        //db.readId(&mod_Potion, dbTable, "MOD_POTION");
    } catch (...) {
        mod_Potion = invalidId;
    }

    try {
        db.readBool(&can_Revive, dbTable, "CAN_REVIVE");
    } catch (...) {
        can_Revive = false;
    }

    *itemCat = item_Cat;
    *hpPotion = hp_Potion;
    *xpPotion = xp_Potion;
    *canRevive = can_Revive;
    *modPotion = mod_Potion;
}

game::CItemPotionHeal* __fastcall itemPotionHealCtorHooked(game::CItemPotionHeal* thisptr,
                                                           int /*%edx*/,
                                                           game::CDBTable* dbTable,
                                                           const game::GlobalData** globalData)
{
    using namespace game;

    const auto& db = CDBTableApi::get();

    auto* patched = (CItemPotionHealPatched*)game::Memory::get().allocate(
        sizeof(CItemPotionHealPatched));
    getOriginalFunctions().itemPotionHealCtor(patched, dbTable, globalData);
    readPotionExtraFields(&patched->itemCat, &patched->hpPotion, &patched->xpPotion, &patched->canRevive,
                          &patched->modPotion, dbTable);

    return patched;
}

game::CItemPotionBoostTemp* __fastcall itemPotionBoostTempCtorHooked(
    game::CItemPotionBoostTemp* thisptr,
    int /*%edx*/,
    game::CDBTable* dbTable,
    const game::GlobalData** globalData)
{
    auto* patched = (CItemPotionBoostTempPatched*)game::Memory::get().allocate(
        sizeof(CItemPotionBoostTempPatched));
    getOriginalFunctions().itemPotionBoostTempCtor(patched, dbTable, globalData);
    readPotionExtraFields(&patched->itemCat, &patched->hpPotion, &patched->xpPotion,
                          &patched->canRevive, &patched->modPotion, dbTable);

    return patched;
}

game::CItemPotionBoostPerm* __fastcall itemPotionBoostPermCtorHooked(
    game::CItemPotionBoostPerm* thisptr,
    int /*%edx*/,
    game::CDBTable* dbTable,
    const game::GlobalData** globalData)
{
    auto* patched = (CItemPotionBoostPermPatched*)game::Memory::get().allocate(
        sizeof(CItemPotionBoostPermPatched));
    getOriginalFunctions().itemPotionBoostPermCtor(patched, dbTable, globalData);
    readPotionExtraFields(&patched->itemCat, &patched->hpPotion, &patched->xpPotion,
                          &patched->canRevive,
                          &patched->modPotion, dbTable);

    return patched;
}

game::CItemPotionRevive* __fastcall itemPotionReviveCtorHooked(game::CItemPotionRevive* thisptr,
                                                               int /*%edx*/,
                                                               game::CDBTable* dbTable,
                                                               const game::GlobalData** globalData)
{
    auto* patched = (CItemPotionRevivePatched*)game::Memory::get().allocate(
        sizeof(CItemPotionRevivePatched));
    getOriginalFunctions().itemPotionReviveCtor(patched, dbTable, globalData);
    readPotionExtraFields(&patched->itemCat, &patched->hpPotion, &patched->xpPotion,
                          &patched->canRevive,
                          &patched->modPotion, dbTable);

    return patched;
}

} // namespace hooks
