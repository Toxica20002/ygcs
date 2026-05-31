#pragma once

#include <string>
#include <cctype>

namespace cli
{

    inline constexpr char HEX[] = "0123456789ABCDEF";

    /// Encode all non-unreserved chars (including '/').
    inline std::string urlEnc(const std::string &s)
    {
        std::string out;
        out.reserve(s.size() * 3);
        for (unsigned char c : s)
        {
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            {
                out += static_cast<char>(c);
            }
            else
            {
                out += '%';
                out += HEX[c >> 4];
                out += HEX[c & 0xF];
            }
        }
        return out;
    }

    /// Encode all non-unreserved chars EXCEPT '/' (for object path segments).
    inline std::string urlEncPath(const std::string &s)
    {
        std::string out;
        out.reserve(s.size() * 3);
        for (unsigned char c : s)
        {
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
            {
                out += static_cast<char>(c);
            }
            else
            {
                out += '%';
                out += HEX[c >> 4];
                out += HEX[c & 0xF];
            }
        }
        return out;
    }

} // namespace cli
