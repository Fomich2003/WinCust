#include "advisor.h"

#include <algorithm>
#include <optional>

namespace wincust {

namespace {

using Status = Advice::Status;

Status fromBool(std::optional<bool> good) {
    if (!good) return Status::Unknown;
    return *good ? Status::Good : Status::Improve;
}

std::optional<bool> memoryAtRatedSpeed(const PcInfo& info) {
    if (!info.memory) return std::nullopt;
    for (const MemoryModule& m : *info.memory) {
        if (!m.ratedMts || !m.configuredMts) return std::nullopt;
    }
    return std::all_of(info.memory->begin(), info.memory->end(),
                       [](const MemoryModule& m) { return *m.configuredMts >= *m.ratedMts; });
}

std::optional<bool> twoMemoryModules(const PcInfo& info) {
    if (!info.memory) return std::nullopt;
    return info.memory->size() >= 2;
}

// nullopt: there is no such check.
std::optional<Status> evaluate(const std::string& check, const PcInfo& info) {
    if (check == "secureBootOn") return fromBool(info.secureBoot);
    if (check == "memoryAtRatedSpeed") return fromBool(memoryAtRatedSpeed(info));
    if (check == "twoMemoryModules") return fromBool(twoMemoryModules(info));
    return std::nullopt;
}

std::string textOf(const nlohmann::json& rule, const char* key) {
    const auto it = rule.find(key);
    return it != rule.end() && it->is_string() ? it->get<std::string>() : std::string();
}

}  // namespace

std::vector<Advice> advise(const PcInfo& info, const nlohmann::json& rules) {
    std::vector<Advice> result;
    if (!rules.is_array()) return result;
    for (const auto& rule : rules) {
        if (!rule.is_object()) continue;
        const std::string id = textOf(rule, "id");
        const std::string source = textOf(rule, "source");
        const auto status = evaluate(textOf(rule, "check"), info);
        if (id.empty() || !source.starts_with("https://") || !status) continue;
        result.push_back({id, *status, source});
    }
    return result;
}

nlohmann::json toJson(const std::vector<Advice>& advice) {
    nlohmann::json list = nlohmann::json::array();
    for (const Advice& a : advice) {
        const char* status = a.status == Status::Good ? "good" : a.status == Status::Improve ? "improve" : "unknown";
        list.push_back({{"id", a.id}, {"status", status}, {"source", a.source}});
    }
    return list;
}

}  // namespace wincust
