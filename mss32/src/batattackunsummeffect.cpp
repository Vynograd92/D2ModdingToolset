#include "batattackunsummeffect.h"
#include "version.h"
#include <array>

namespace game::CBatAttackUnsummonEffectApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Constructor)0x647750,
    },
    // Russobit
    Api{
        (Api::Constructor)0x647750,
    },
    // Gog
    Api{
        (Api::Constructor)0x645F80,
    },
}};

static std::array<const IBatAttackVftable*, 4> vftables = {{
    // Akella
    (const IBatAttackVftable*)0x6F466C,
    // Russobit
    (const IBatAttackVftable*)0x6F466C,
    // Gog
    (const IBatAttackVftable*)0x6F261C,
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

const IBatAttackVftable* vftable()
{
    return vftables[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CBatAttackUnsummonEffectApi

namespace game::CBatAttackUnsummonEffectQueuedApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Constructor)0x6477F0,
    },
    // Russobit
    Api{
        (Api::Constructor)0x6477F0,
    },
    // Gog
    Api{
        (Api::Constructor)0x646020,
    },
}};

static std::array<const IBatAttackVftable*, 4> vftables = {{
    // Akella
    (const IBatAttackVftable*)0x6F46BC,
    // Russobit
    (const IBatAttackVftable*)0x6F46BC,
    // Gog
    (const IBatAttackVftable*)0x6F266C,
}};
// clang-format on

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

const IBatAttackVftable* vftable()
{
    return vftables[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::CBatAttackUnsummonEffectQueuedApi
