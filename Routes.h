#pragma once

#include <drogon/HttpTypes.h>
#include <regex>
#include <string>
#include <vector>

namespace mirage::gateway
{
enum class Service { Iam, Closet, Recommendation, TryOn3d, Social, Store, Count };

struct Route
{
    Service service;
    std::string label;
    std::regex path;
    std::vector<drogon::HttpMethod> methods;
    bool slow;
};

const Route *findRoute(const std::string &path);
}
