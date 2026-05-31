#pragma once

#include <string>

namespace gcs_utils
{

    /// Percent-encode a string for use in a URL path component.
    /// Mirrors Go's url.PathEscape (encodes everything except unreserved chars and '/').
    inline std::string urlPathEscape(const std::string &s)
    {
        static constexpr char hex[] = "0123456789ABCDEF";
        std::string out;
        out.reserve(s.size() * 3);
        for (unsigned char c : s)
        {
            if ((c >= 'A' && c <= 'Z') ||
                (c >= 'a' && c <= 'z') ||
                (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
            {
                out += static_cast<char>(c);
            }
            else
            {
                out += '%';
                out += hex[c >> 4];
                out += hex[c & 0xF];
            }
        }
        return out;
    }

    /// Decode a percent-encoded URL path component.
    inline std::string urlPathUnescape(const std::string &s)
    {
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
        {
            if (s[i] == '%' && i + 2 < s.size())
            {
                auto hexDigit = [](char c) -> int
                {
                    if (c >= '0' && c <= '9')
                        return c - '0';
                    if (c >= 'A' && c <= 'F')
                        return c - 'A' + 10;
                    if (c >= 'a' && c <= 'f')
                        return c - 'a' + 10;
                    return -1;
                };
                int hi = hexDigit(s[i + 1]);
                int lo = hexDigit(s[i + 2]);
                if (hi >= 0 && lo >= 0)
                {
                    out += static_cast<char>((hi << 4) | lo);
                    i += 2;
                    continue;
                }
            }
            out += s[i];
        }
        return out;
    }

} // namespace gcs_utils
