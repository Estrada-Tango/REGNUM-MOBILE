#pragma once
namespace RegistrationScene {
constexpr int Interior=2;
struct FittingRoom {float x,y,z,angle,cx,cy,cz,lx,ly,lz;};
constexpr FittingRoom Rooms[2] = {
 {-82.8325f,958.8977f,1597.9788f,89.6432f,-86.793464f,958.899414f,1598.814575f,-81.805633f,959.039733f,1598.495483f},
 {-52.9678f,958.8631f,1597.9788f,268.5029f,-49.390293f,958.780395f,1598.758300f,-54.384803f,958.727905f,1598.530029f}
};
constexpr int Key(int sex,int skin){return sex>=0&&sex<2&&skin>=0&&skin<=20000&&skin!=74?sex*20001+skin+1:0;}
constexpr int Sex(int key){return (key-1)/20001;}
constexpr int Skin(int key){return (key-1)%20001;}
}
