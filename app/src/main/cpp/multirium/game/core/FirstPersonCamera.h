#pragma once
#include "font.h"
class CPlayerPed;
class CFirstPersonCamera {
public:
    static void RequestCycle();
    static void Reset();
    static void Process(uintptr_t cam, CPlayerPed* ped);
    static bool HideLocalPed();
};
