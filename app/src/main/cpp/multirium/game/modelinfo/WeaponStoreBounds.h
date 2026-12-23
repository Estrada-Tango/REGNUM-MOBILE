#pragma once
// Reconstructed from V108.9 README and existing ModelInfo.cpp after the
// original header was omitted from the source archives. Virtual game models.
#include <cstddef>
#include <cerrno>
#include <cstdlib>
#include <cmath>
#include <string>
#include <sstream>
#include <algorithm>
namespace WeaponStoreBounds {
constexpr int NativeCapacity=51;
constexpr size_t NativeObjectSize=0x58;
inline bool CanAdd(int native,int extra){return native>=0&&native<=NativeCapacity&&extra>=0&&extra<=1&&(native<NativeCapacity||extra==0);}
inline bool ParseRow(const char* line,int& id){
    id=-1;if(!line)return false;
    std::string row(line);std::replace(row.begin(),row.end(),',',' ');
    std::istringstream in(row);long model=0,objects=0;std::string name,txd,anim;float distance=0;
    if(!(in>>model>>name>>txd>>anim>>objects>>distance))return false;
    if(model<0||model>=20000||name.empty()||name.size()>20||txd.empty()||txd.size()>20||anim.empty()||anim.size()>15||objects<(-2147483647L-1)||objects>2147483647L||!std::isfinite(distance))return false;
    id=static_cast<int>(model);return true;
}
}
