#pragma once

#include <json/json.h>
#include <string>
#include <sstream>

namespace cli
{

    /// Parse a JSON string into a Json::Value.
    inline Json::Value parseJson(const std::string &s)
    {
        Json::Value v;
        Json::CharReaderBuilder rb;
        std::string err;
        std::istringstream ss(s);
        Json::parseFromStream(rb, ss, &v, &err);
        return v;
    }

} // namespace cli
