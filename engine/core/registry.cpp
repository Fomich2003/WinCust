#include "registry.h"

#include <utility>

namespace wincust {

namespace {

class Key {
public:
    ~Key() {
        if (handle_) RegCloseKey(handle_);
    }
    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;

    HKEY get() const { return handle_; }
    HKEY* out() { return &handle_; }

private:
    HKEY handle_ = nullptr;
};

}  // namespace

RegValue textValue(const std::wstring& text) {
    const BYTE* bytes = reinterpret_cast<const BYTE*>(text.c_str());
    return RegValue{true, REG_SZ, std::vector<BYTE>(bytes, bytes + (text.size() + 1) * sizeof(wchar_t))};
}

RegistryRoot::RegistryRoot(std::wstring prefix, std::shared_ptr<SystemSettings> system)
    : prefix_(std::move(prefix)), system_(std::move(system)) {}

std::wstring RegistryRoot::path(const SettingDef& def) const {
    return prefix_ + def.subkey;
}

std::optional<RegValue> RegistryRoot::read(const SettingDef& def) const {
    if (def.kind == SettingKind::Wallpaper) {
        const auto current = system_ ? system_->readText(def.kind) : std::nullopt;
        if (!current) return std::nullopt;
        return textValue(*current);
    }
    if (def.kind != SettingKind::Registry) {
        const auto current = system_ ? system_->read(def.kind) : std::nullopt;
        if (!current) return std::nullopt;
        const BYTE* bytes = reinterpret_cast<const BYTE*>(&*current);
        return RegValue{true, REG_DWORD, std::vector<BYTE>(bytes, bytes + sizeof(DWORD))};
    }
    Key key;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, path(def).c_str(), 0, KEY_QUERY_VALUE, key.out());
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) return RegValue{};
    if (status != ERROR_SUCCESS) return std::nullopt;

    RegValue value;
    DWORD size = 0;
    status = RegQueryValueExW(key.get(), def.name.c_str(), nullptr, &value.type, nullptr, &size);
    if (status == ERROR_FILE_NOT_FOUND) return RegValue{};
    if (status != ERROR_SUCCESS) return std::nullopt;

    // The value can grow between the two calls, so retry a few times.
    for (int attempt = 0; attempt < 4; ++attempt) {
        value.data.resize(size);
        status = RegQueryValueExW(key.get(), def.name.c_str(), nullptr, &value.type, value.data.data(), &size);
        if (status == ERROR_MORE_DATA) continue;
        if (status == ERROR_FILE_NOT_FOUND) return RegValue{};
        if (status != ERROR_SUCCESS) return std::nullopt;
        value.data.resize(size);
        value.present = true;
        return value;
    }
    return std::nullopt;
}

bool RegistryRoot::writeDword(const SettingDef& def, DWORD value) const {
    if (def.kind != SettingKind::Registry) return system_ && system_->write(def.kind, value);
    return RegSetKeyValueW(HKEY_CURRENT_USER, path(def).c_str(), def.name.c_str(), REG_DWORD, &value,  // safety: allowlisted HKCU setting, journaled before
                           sizeof(value)) == ERROR_SUCCESS;
}

bool RegistryRoot::restore(const SettingDef& def, const RegValue& value) const {
    if (def.kind == SettingKind::Wallpaper) {
        if (!system_ || !value.present || value.type != REG_SZ || value.data.size() < sizeof(wchar_t)) return false;
        const auto* text = reinterpret_cast<const wchar_t*>(value.data.data());
        return system_->writeText(def.kind, std::wstring(text, wcsnlen(text, value.data.size() / sizeof(wchar_t))));
    }
    if (def.kind != SettingKind::Registry) {
        if (!value.present || value.type != REG_DWORD || value.data.size() != sizeof(DWORD)) return false;
        return writeDword(def, *reinterpret_cast<const DWORD*>(value.data.data()));
    }
    if (!value.present) {
        const LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, path(def).c_str(), def.name.c_str());  // safety: allowlisted HKCU value that did not exist before
        return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND;
    }
    return RegSetKeyValueW(HKEY_CURRENT_USER, path(def).c_str(), def.name.c_str(), value.type, value.data.data(),  // safety: allowlisted HKCU setting, journaled before
                           static_cast<DWORD>(value.data.size())) == ERROR_SUCCESS;
}

}  // namespace wincust
