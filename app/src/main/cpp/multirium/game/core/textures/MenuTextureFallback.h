#pragma once
#include <array>
#include <cstdint>
#include <string_view>
namespace MenuTextureFallback {
// Exact UI names from ARM64 MobileMenu/FlowScreen and related screens.
// menu_main%d expands to 1..4; menu_char%d expands to 0..7.
// Never match arbitrary prefixes or world textures.
struct Spec { std::string_view name; int width, height; std::array<uint8_t,4> color; };
inline constexpr std::array<Spec,46> Specs{{
    {"menu_bgmap",64,64,{20,25,32,255}},
    {"menu_sliderempty",32,8,{63,69,79,255}},
    {"menu_sliderfull",32,8,{168,185,203,255}},
    {"menu_slidernub",16,16,{225,232,240,255}},
    {"menu_adjback",32,32,{32,38,47,255}},
    {"menu_adjback2",32,32,{40,47,57,255}},
    {"menu_back",64,64,{70,81,96,255}},
    {"menu_down",64,64,{70,81,96,255}},
    {"menu_mainaudio",64,64,{70,81,96,255}},
    {"menu_mainbriefs",64,64,{70,81,96,255}},
    {"menu_maincontrols",64,64,{70,81,96,255}},
    {"menu_maindelete",64,64,{70,81,96,255}},
    {"menu_maindisplay",64,64,{70,81,96,255}},
    {"menu_mainlanguage",64,64,{70,81,96,255}},
    {"menu_mainplay",64,64,{70,81,96,255}},
    {"menu_mainpresents",256,64,{32,38,47,255}},
    {"menu_mainquit",64,64,{70,81,96,255}},
    {"menu_mainresume",64,64,{70,81,96,255}},
    {"menu_mainsettings",64,64,{70,81,96,255}},
    {"menu_mainstats",64,64,{70,81,96,255}},
    {"menu_selector",64,64,{125,158,195,255}},
    {"menu_up",64,64,{70,81,96,255}},
    {"radio_bounce",64,64,{70,81,96,255}},
    {"radio_csr",64,64,{70,81,96,255}},
    {"radio_kdst",64,64,{70,81,96,255}},
    {"radio_kjah",64,64,{70,81,96,255}},
    {"radio_krose",64,64,{70,81,96,255}},
    {"radio_mastersounds",64,64,{70,81,96,255}},
    {"radio_playback",64,64,{70,81,96,255}},
    {"radio_radiox",64,64,{70,81,96,255}},
    {"radio_rls",64,64,{70,81,96,255}},
    {"radio_sfur",64,64,{70,81,96,255}},
    {"radio_tplayer",64,64,{70,81,96,255}},
    {"radio_wctr",64,64,{70,81,96,255}},
    {"menu_main1",256,128,{20,25,32,255}},
    {"menu_main2",256,128,{20,25,32,255}},
    {"menu_main3",256,128,{20,25,32,255}},
    {"menu_main4",256,128,{20,25,32,255}},
    {"menu_char0",128,256,{32,38,47,255}},
    {"menu_char1",128,256,{32,38,47,255}},
    {"menu_char2",128,256,{32,38,47,255}},
    {"menu_char3",128,256,{32,38,47,255}},
    {"menu_char4",128,256,{32,38,47,255}},
    {"menu_char5",128,256,{32,38,47,255}},
    {"menu_char6",128,256,{32,38,47,255}},
    {"menu_char7",128,256,{32,38,47,255}},
}};
inline const Spec* Find(std::string_view name) {
    for (const auto& spec : Specs) if (spec.name == name) return &spec;
    return nullptr;
}
}
