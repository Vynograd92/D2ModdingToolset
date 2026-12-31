#include "batattackbase.h"
#include "version.h"
#include <array>

namespace game::CBatAttackBaseApi {

// clang-format off
static std::array<Api, 4> functions = {{
    // Akella
    Api{
        (Api::Constructor)0x667120,
    },
    // Russobit
    Api{
        (Api::Constructor)0x667120,
    },
    // Gog
    Api{
        (Api::Constructor)0x665BA0,
    },
    // Scenario Editor
    Api{
        (Api::Constructor)nullptr,
    },
}};

static std::array<const IBatAttackVftable*, 4> vftables = {{
    // Akella
    (const IBatAttackVftable*)0x6F4BEC,
    // Russobit
    (const IBatAttackVftable*)0x6F4BEC,
    // Gog
    (const IBatAttackVftable*)0x6F2B9C,
    // Scenario Editor
    (const IBatAttackVftable*)nullptr,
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

} // namespace game::CBatAttackBaseApi