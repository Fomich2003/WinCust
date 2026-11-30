#pragma once
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "pcinfo.h"

namespace wincust {

struct Advice {
    enum class Status { Good, Improve, Unknown };
    std::string id;
    Status status = Status::Unknown;
    std::string source;
};

// Read-only advice. Rules without an https source or with an unknown check are dropped.
std::vector<Advice> advise(const PcInfo& info, const nlohmann::json& rules);
nlohmann::json toJson(const std::vector<Advice>& advice);

}  // namespace wincust
