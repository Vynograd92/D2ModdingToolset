#ifndef BATATTACKBASE_H
#define BATATTACKBASE_H

#include "batattack.h"

namespace game {

//struct CBatAttackBase : public IBatAttack
//{ };

namespace CBatAttackBaseApi {

struct Api
{
    using Constructor = CBatAttackBase*(__thiscall*)(CBatAttackBase* thisptr);
    Constructor constructor;
};

Api& get();

const IBatAttackVftable* vftable();

} // namespace CBatAttackBaseApi

} // namespace game

#endif // BATATTACKBASE_H
