#pragma once
#include <string>
#include <string_view>
class VehicleColourFilter {
    bool cars=false;
public:
    std::string ModelName(std::string_view row) {
        const auto start=row.find_first_not_of(" \t\r\n");
        if(start==row.npos)return {};
        row.remove_prefix(start);
        if(row.front()=='#' || row.front()==';' || row.substr(0,2)=="//")return {};
        const auto end=row.find_first_of(" ,\t\r\n");
        const auto token=row.substr(0,end);
        if(token=="car" || token=="car4"){cars=true;return {};}
        if(token=="col" || token=="end"){cars=false;return {};}
        return cars?std::string(token):std::string{};
    }
};
