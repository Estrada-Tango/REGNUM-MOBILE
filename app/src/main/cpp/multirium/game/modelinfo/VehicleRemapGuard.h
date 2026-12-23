#pragma once
enum class VehicleRemapDecision { Allow, MissingModel, MissingName, WrongType, NoCapacity };
// Native ARM64 GetNumRemaps counts up to four contiguous remap pointers.
template<class Model, class IsVehicle, class Count>
VehicleRemapDecision EvaluateVehicleRemap(Model* model, const char* name, IsVehicle isVehicle, Count count) {
    if (!model) return VehicleRemapDecision::MissingModel;
    if (!name || !*name) return VehicleRemapDecision::MissingName;
    if (!isVehicle(model)) return VehicleRemapDecision::WrongType;
    const auto used = count(model);
    if (used < 0 || used >= 4) return VehicleRemapDecision::NoCapacity;
    return VehicleRemapDecision::Allow;
}
inline const char* VehicleRemapReason(VehicleRemapDecision d) {
    switch (d) {
        case VehicleRemapDecision::MissingModel: return "unregistered vehicle";
        case VehicleRemapDecision::MissingName: return "empty remap";
        case VehicleRemapDecision::WrongType: return "non-vehicle model";
        case VehicleRemapDecision::NoCapacity: return "four slots occupied or invalid count";
        default: return "ok";
    }
}

// Native ARM32 AddRemap stores the supplied pointer in the first empty slot.
// Do not call a relocated Thumb loop (its back-edge may enter the patched entry).
template<class Pointer> bool StoreVehicleRemap(Pointer* slots, Pointer value) {
    if (!slots || !value) return false;
    for (unsigned i = 0; i < 4; ++i) {
        if (!slots[i]) { slots[i] = value; return true; }
    }
    return false;
}
