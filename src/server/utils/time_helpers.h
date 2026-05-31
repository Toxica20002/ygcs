#pragma once

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

namespace gcs_utils
{

    /// Format a time_point using GCS timestamp format: "2006-01-02T15:04:05.999999Z"
    inline std::string formatTimestamp(const std::chrono::system_clock::time_point &tp)
    {
        auto t = std::chrono::system_clock::to_time_t(tp);
        auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                      tp.time_since_epoch()) %
                  1000000;
        std::tm tm{};
        gmtime_r(&t, &tm);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tm);
        char result[48];
        std::snprintf(result, sizeof(result), "%s.%06ldZ", buf, static_cast<long>(us.count()));
        return result;
    }

    inline std::string currentTimestamp()
    {
        return formatTimestamp(std::chrono::system_clock::now());
    }

} // namespace gcs_utils
