#pragma once

#include <string_view>

inline constexpr std::string_view kPortDisplayVersion =
    std::string_view(SSF2T_PORT_VERSION) == "0.65.0" ? "0.65" :
    std::string_view(SSF2T_PORT_VERSION) == "0.64.0" ? "0.64" :
    std::string_view(SSF2T_PORT_VERSION) == "0.63.0" ? "0.63" :
    std::string_view(SSF2T_PORT_VERSION) == "0.62.0" ? "0.62" :
    std::string_view(SSF2T_PORT_VERSION) == "0.61.0" ? "0.61" :
    std::string_view(SSF2T_PORT_VERSION) == "0.60.0" ? "0.60" :
    std::string_view(SSF2T_PORT_VERSION) == "0.55.0" ? "0.55" :
    std::string_view(SSF2T_PORT_VERSION) == "0.54.0" ? "0.54" :
    std::string_view(SSF2T_PORT_VERSION) == "0.53.0" ? "0.53" :
    std::string_view(SSF2T_PORT_VERSION) == "0.52.0" ? "0.52" :
    std::string_view(SSF2T_PORT_VERSION) == "0.51.0" ? "0.51" :
    std::string_view(SSF2T_PORT_VERSION) == "0.50.0" ? "0.50" : SSF2T_PORT_VERSION;
