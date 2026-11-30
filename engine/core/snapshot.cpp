#include "snapshot.h"

namespace wincust {

namespace {

std::string toHex(const std::vector<BYTE>& bytes) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const BYTE b : bytes) {
        hex.push_back(digits[b >> 4]);
        hex.push_back(digits[b & 0x0f]);
    }
    return hex;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

std::optional<std::vector<BYTE>> fromHex(const std::string& hex) {
    if (hex.size() % 2 != 0) return std::nullopt;
    std::vector<BYTE> bytes;
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int hi = hexDigit(hex[i]);
        const int lo = hexDigit(hex[i + 1]);
        if (hi < 0 || lo < 0) return std::nullopt;
        bytes.push_back(static_cast<BYTE>((hi << 4) | lo));
    }
    return bytes;
}

}  // namespace

nlohmann::json toJson(const Snapshot& snapshot) {
    nlohmann::json json = nlohmann::json::object();
    for (const auto& [id, value] : snapshot) {
        if (value.present) {
            json[id] = {{"present", true}, {"type", value.type}, {"data", toHex(value.data)}};
        } else {
            json[id] = {{"present", false}};
        }
    }
    return json;
}

std::optional<Snapshot> snapshotFromJson(const nlohmann::json& json) {
    if (!json.is_object()) return std::nullopt;
    Snapshot snapshot;
    for (const auto& [id, entry] : json.items()) {
        if (findSetting(id) == nullptr || !entry.is_object()) return std::nullopt;
        const auto present = entry.find("present");
        if (present == entry.end() || !present->is_boolean()) return std::nullopt;

        RegValue value;
        value.present = present->get<bool>();
        if (value.present) {
            const auto type = entry.find("type");
            const auto data = entry.find("data");
            if (type == entry.end() || !type->is_number_unsigned()) return std::nullopt;
            if (type->get<uint64_t>() > MAXDWORD) return std::nullopt;
            if (data == entry.end() || !data->is_string()) return std::nullopt;
            auto bytes = fromHex(data->get<std::string>());
            if (!bytes) return std::nullopt;
            value.type = type->get<DWORD>();
            value.data = std::move(*bytes);
        }
        snapshot.emplace(id, std::move(value));
    }
    return snapshot;
}

}  // namespace wincust
