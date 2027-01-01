#include "trainingcostapi.h"
#include "version.h"
#include <array>
#include <iterator>

namespace game::TrainingCostApi {

static std::array<Api, 4> functions = {{
    Api{
        (Api::TrainUnitAtTrainer)0x5d8f5d,
        (Api::TrainUiAction)0x5009c8,
        (Api::CanAffordTrainCheck)0x46d4a4,
        (Api::ApplyTrainAction)0x46d999,
        (Api::AddExperience)0x5e8942,
        (const void*)0x5d9009,
        (const void*)0x46d554,
        (const void*)0x5d9084,
        (const void*)0x5e16ce,
        (const void*)0x5e173f,
    },
    Api{
        (Api::TrainUnitAtTrainer)0x5d8f5d,
        (Api::TrainUiAction)0x5009c8,
        (Api::CanAffordTrainCheck)0x46d4a4,
        (Api::ApplyTrainAction)0x46d999,
        (Api::AddExperience)0x5e8942,
        (const void*)0x5d9009,
        (const void*)0x46d554,
        (const void*)0x5d9084,
        (const void*)0x5e16ce,
        (const void*)0x5e173f,
    },
    Api{
        (Api::TrainUnitAtTrainer)0x5d7c6b,
        (Api::TrainUiAction)0x4ffcca,
        (Api::CanAffordTrainCheck)0x46ce2d,
        (Api::ApplyTrainAction)0x46d322,
        (Api::AddExperience)0x5e7641,
        (const void*)0x5d7d17,
        (const void*)0x46cedd,
        (const void*)0x5d7d92,
        (const void*)0x5e0403,
        (const void*)0x5e0474,
    },
    Api{
        (Api::TrainUnitAtTrainer)0,
        (Api::TrainUiAction)0,
        (Api::CanAffordTrainCheck)0,
        (Api::ApplyTrainAction)0,
        (Api::AddExperience)0,
        (const void*)0,
        (const void*)0,
        (const void*)0,
        (const void*)0,
        (const void*)0,
    },
}};

Api& get()
{
    return functions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::TrainingCostApi

namespace game::TrainCampTextApi {

static std::array<Api, 4> textFunctions = {{
    Api{reinterpret_cast<Api::SetPartyTrainingText>(0x4a6e68)},
    Api{reinterpret_cast<Api::SetPartyTrainingText>(0x4a6e68)},
    Api{reinterpret_cast<Api::SetPartyTrainingText>(0x4a6679)},
    Api{reinterpret_cast<Api::SetPartyTrainingText>(0)},
}};

Api& get()
{
    return textFunctions[static_cast<int>(hooks::gameVersion())];
}

} // namespace game::TrainCampTextApi
