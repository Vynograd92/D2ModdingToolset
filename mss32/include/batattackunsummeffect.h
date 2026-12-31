#ifndef BATATTACKUNSUMMEFFECT_H
#define BATATTACKUNSUMMEFFECT_H

#include "batattack.h"
#include "midgardid.h"

namespace game {

struct IAttack;

struct CBatAttackUnsummonEffect : public CBatAttackBase
{
    CMidgardID unitId;
    CMidgardID id2;
    int attackNumber;
    IAttack* attack;
};
assert_size(CBatAttackUnsummonEffect, 20);

struct CBatAttackUnsummonEffectQueued : public CBatAttackBase
{
    CMidgardID unitId;
    CMidgardID id2;
    int attackNumber;
    IAttack* attack;
};
assert_size(CBatAttackUnsummonEffectQueued, 20);

namespace CBatAttackUnsummonEffectApi {

struct Api
{
    using Constructor = CBatAttackUnsummonEffect*(__thiscall*)(CBatAttackUnsummonEffect* thisptr,
                                                               const CMidgardID* id);
    Constructor constructor;
};

Api& get();

const IBatAttackVftable* vftable();

} // namespace CBatAttackUnsummonEffectApi

namespace CBatAttackUnsummonEffectQueuedApi {

struct Api
{
    using Constructor = CBatAttackUnsummonEffectQueued*(
        __thiscall*)(CBatAttackUnsummonEffectQueued* thisptr, const CMidgardID* id);
    Constructor constructor;
};

Api& get();

const IBatAttackVftable* vftable();

} // namespace CBatAttackUnsummonEffectQueuedApi

} // namespace game

#endif