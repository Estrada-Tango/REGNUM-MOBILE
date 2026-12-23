#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
namespace AstcDevicePolicy {
inline std::string Lower(std::string_view s){std::string t(s);std::transform(t.begin(),t.end(),t.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});return t;}
inline bool IsTrue(std::string_view s){auto t=Lower(s);return t=="1"||t=="true"||t=="yes"||t=="on";}
inline bool Contains(std::string_view s,std::string_view part){return s.find(part)!=std::string_view::npos;}
inline bool VirtualDevice(std::string_view value){
    const auto t=Lower(value);
    for(auto marker:{"mumu","nemu","bluestacks","ldplayer","leidian","nox","memu","microvirt","vbox","goldfish","ranchu","cuttlefish","sdk_gphone","android_x86","aosp_x86","ttvm","redroid","waydroid","qemu"})
        if(Contains(t,marker))return true;
    return false;
}
inline bool TranslatedAbi(std::string_view value){auto t=Lower(value);return Contains(t,"houdini")||Contains(t,"ndk_translation")||Contains(t,"nativebridge")||Contains(t,"x86");}
// Returns a static reason (never a device identifier) or nullptr for ordinary ARM devices.
template<class Read> const char* CompatibilityReason(Read read){
    if(IsTrue(read("ro.kernel.qemu"))||IsTrue(read("ro.boot.qemu")))return "QEMU property";
    if(TranslatedAbi(read("ro.dalvik.vm.native.bridge"))||TranslatedAbi(read("ro.product.cpu.abilist"))||TranslatedAbi(read("ro.product.cpu.abi")))return "translated/x86 ABI";
    for(auto key:{"ro.hardware","ro.boot.hardware","ro.hardware.egl","ro.product.model","ro.product.manufacturer","ro.product.brand","ro.product.device","ro.product.name","ro.product.board","ro.build.fingerprint"})
        if(VirtualDevice(read(key)))return "virtual device property";
    return nullptr;
}
}
