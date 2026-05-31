#pragma once

#include "../http/http_client.h"
#include <vector>
#include <string>

namespace cli
{

    /// Dispatch execution to the correct CLI command handler depending on command and resource arguments.
    int dispatch(const Config &config, const std::vector<std::string> &args);

    /// Run the interactive Terminal User Interface (TUI).
    int runTui(const Config &config);

} // namespace cli
