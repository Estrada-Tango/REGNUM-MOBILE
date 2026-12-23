//
// Created by viski on 12.05.2025.
//

#pragma once

#include "PedModelInfo.h"
#include "AtomicModelInfo.h"
#include "VehicleModelInfo.h"
#include "game/core/core/Store.h"
#include "game/core/constants.h"


class CModelInfo {
public:
    static constexpr int32 NUM_MODEL_INFOS = TOTAL_DFF_MODEL_IDS;
    static inline CBaseModelInfo* ms_modelInfoPtrs[NUM_MODEL_INFOS];

    static void injectHooks();

    // Client-owned redirected store: at most one unique ped per DFF slot.
    // Native DFF/TXD boundaries and addresses remain unchanged.
    static constexpr int32_t NUM_PED_MODEL_INFOS = NUM_MODEL_INFOS;
    static constexpr int32_t MAX_NETWORK_SKIN_ID = 20000;
    static inline bool HasExtendedPedModels = false;
    static int ResolvePedModelId(int logicalId);
    static bool IsRegisteredPedModel(int physicalId);
    static void LogPedModel(int logicalId, const char* stage);
    static inline CStore<CPedModelInfo, NUM_PED_MODEL_INFOS> ms_pedModelInfoStore;

    static inline CStore<CAtomicModelInfo, 20000> ms_atomicModelInfoStore;

    static constexpr int32 NUM_VEHICLE_MODEL_INFOS = 270;
    static inline CStore<CVehicleModelInfo, NUM_VEHICLE_MODEL_INFOS> ms_vehicleModelInfoStore;

    static CPedModelInfo *AddPedModel(int index);

    static CAtomicModelInfo *AddAtomicModel(int index);
    static CDamageAtomicModelInfo* AddDamageAtomicModel(int32 index);
    static CVehicleModelInfo *AddVehicleModel(int index);

    static CBaseModelInfo* GetModelInfo(int index) { return index >= 0 && index < NUM_MODEL_INFOS ? ms_modelInfoPtrs[index] : nullptr; }
    static auto GetPedModelInfo(int32_t index) { return GetModelInfo(index)->AsPedModelInfoPtr(); }
    static auto GetVehicleModelInfo(int32_t index) { return GetModelInfo(index)->AsVehicleModelInfoPtr(); }
    static void SetModelInfo(int index, CBaseModelInfo* pInfo) { ms_modelInfoPtrs[index] = pInfo; }

    static void Initialise();
};