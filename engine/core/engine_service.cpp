#include "engine_service.h"

#include <utility>

#include "text.h"

namespace wincust {

namespace {

using nlohmann::json;

constexpr uint64_t kRetryMs = 5000;

json fail(const char* error) {
    return {{"ok", false}, {"error", error}};
}

json toReply(const ApplyService::RestoreReport& report) {
    json reply = {{"ok", report.done}, {"changedOutside", report.changedOutside}, {"failed", report.failed}};
    if (!report.done) reply["error"] = report.changedOutside.empty() ? "restoreFailed" : "changedOutside";
    return reply;
}

}  // namespace

EngineService::EngineService(RegistryRoot root, std::filesystem::path dir, Hooks hooks)
    : root_(root),
      hooks_(std::move(hooks)),
      configPath_(dir / L"config.json"),
      apply_(std::move(root), dir, [this] { hooks_.settingsChanged(); }),
      profilePath_(dir / L"profile.json"),
      widgetsBeforePath_(dir / L"widgets-before.json") {}

void EngineService::start() {
    rollbackProblem_ = !apply_.recover();
    if (rollbackProblem_ && apply_.hasPending()) deadline_ = hooks_.nowMs() + kRetryMs;
    config_ = Config::load(configPath_);
    profile_ = ProfileState::load(profilePath_);
    if (!apply_.hasPending()) restoreWidgets();
}

void EngineService::tick() {
    if (deadline_ == 0 || hooks_.nowMs() < deadline_) return;
    if (rollBack()) return;
    deadline_ = apply_.hasPending() ? hooks_.nowMs() + kRetryMs : 0;  // try again soon, e.g. the file was locked
}

bool EngineService::rollBack() {
    nextProfile_.reset();
    rollbackProblem_ = !apply_.recover();
    if (rollbackProblem_) return false;
    deadline_ = 0;
    restoreWidgets();
    return true;
}

// Widgets go back together with the settings, but stay where the user dragged them meanwhile.
void EngineService::restoreWidgets() {
    std::error_code ec;
    if (!std::filesystem::exists(widgetsBeforePath_, ec)) return;
    Config before = Config::load(widgetsBeforePath_);
    for (const WidgetId id : kAllWidgets) {
        const WidgetPlace now = config_.place(id);
        before.move(id, now.x, now.y);
    }
    if (setConfig(before)) std::filesystem::remove(widgetsBeforePath_, ec);  // safety: WinCust's own widgets-before.json
}

bool EngineService::setProfile(ProfileState state) {
    if (!state.save(profilePath_)) return false;
    profile_ = std::move(state);
    hooks_.profileChanged(profile_.active);
    return true;
}

void EngineService::shutdown() {
    if (apply_.hasPending()) rollBack();
    nextProfile_.reset();
    deadline_ = 0;
}

ApplyService::RestoreReport EngineService::restoreAll(bool overwriteOutside) {
    auto report = apply_.restoreOriginal(overwriteOutside);
    if (!apply_.hasPending()) {
        deadline_ = 0;
        nextProfile_.reset();
        restoreWidgets();
    }
    if (report.done && profile_.active != kStandardProfile) setProfile({});
    return report;
}

bool EngineService::setConfig(const Config& config) {
    if (!config.save(configPath_)) return false;
    config_ = config;
    hooks_.configChanged(config_);
    return true;
}

std::string EngineService::handleMessage(std::string_view line) {
    tick();  // a message arriving after the time is up must not win over the rollback

    const auto finish = [](json reply) { return reply.dump(-1, ' ', false, json::error_handler_t::replace); };
    if (line.size() > kMaxMessageBytes) return finish(fail("tooLong"));

    const json message = json::parse(line, nullptr, false);
    if (message.is_discarded() || !message.is_object()) return finish(fail("badMessage"));
    const auto id = message.find("id");
    const auto cmd = message.find("cmd");
    if (id == message.end() || !id->is_number_integer()) return finish(fail("badMessage"));

    json reply;
    if (cmd == message.end() || !cmd->is_string()) {
        reply = fail("badMessage");
    } else {
        const auto& name = cmd->get_ref<const std::string&>();
        if (name == "getState") {
            reply = getState();
        } else if (name == "apply") {
            reply = apply(message);
        } else if (name == "keep") {
            reply = keep();
        } else if (name == "undo") {
            if (!apply_.hasPending()) {
                reply = fail("nothingPending");
            } else {
                reply = rollBack() ? json{{"ok", true}} : fail("rollbackFailed");
            }
        } else if (name == "restoreAll") {
            const auto overwrite = message.find("overwriteOutside");
            if (overwrite != message.end() && !overwrite->is_boolean()) {
                reply = fail("badMessage");
            } else {
                reply = toReply(restoreAll(overwrite != message.end() && overwrite->get<bool>()));
            }
        } else if (name == "setWallpaper") {
            reply = setWallpaper(message);
        } else if (name == "restorePoint") {
            if (hooks_.restorePointState() == "waiting") {
                reply = fail("busy");
            } else {
                const auto window = message.find("window");
                const uint64_t owner = window != message.end() && window->is_number_unsigned() ? window->get<uint64_t>() : 0;
                reply = hooks_.startRestorePoint(owner) ? json{{"ok", true}} : fail("failed");
            }
        } else if (name == "desktopPreview") {
            reply = hooks_.desktopPreview();
        } else if (name == "profiles") {
            reply = listProfiles();
        } else if (name == "applyProfile") {
            reply = applyProfile(message);
        } else if (name == "getConfig") {
            reply = {{"ok", true}, {"config", config_.toJson()}, {"autostart", hooks_.autostartGet()}};
        } else if (name == "setConfig") {
            reply = changeConfig(message);
        } else if (name == "editWidgets") {
            const auto on = message.find("on");
            if (on == message.end() || !on->is_boolean()) {
                reply = fail("badMessage");
            } else {
                hooks_.editWidgets(on->get<bool>());
                reply = {{"ok", true}};
            }
        } else if (name == "wallpaperApps") {
            reply = {{"ok", true}, {"apps", hooks_.wallpaperApps()}};
        } else if (name == "openWallpaperApp" || name == "openLink") {
            const auto target = message.find(name == "openLink" ? "link" : "app");
            if (target == message.end() || !target->is_string()) {
                reply = fail("badMessage");
            } else {
                const auto& value = target->get_ref<const std::string&>();
                const bool done = name == "openLink" ? hooks_.openLink(value) : hooks_.openWallpaperApp(value);
                reply = done ? json{{"ok", true}} : fail("notAvailable");
            }
        } else if (name == "pcInfo") {
            reply = {{"ok", true}, {"pc", hooks_.pcInfo()}};
        } else if (name == "advice") {
            reply = {{"ok", true}, {"advice", hooks_.advice()}};
        } else if (name == "installedApps") {
            reply = {{"ok", true}, {"apps", hooks_.installedApps()}};
        } else if (name == "accounts") {
            reply = {{"ok", true}, {"accounts", hooks_.accounts()}};
        } else if (name == "uninstallApp" || name == "restartToFirmware") {
            reply = confirmed(name, message);
        } else {
            reply = fail("unknownCommand");
        }
    }
    reply["id"] = *id;
    return finish(std::move(reply));
}

EngineService::Reply EngineService::getState() const {
    json settings = json::object();
    for (const SettingDef& def : settingDefs()) {
        if (def.kind == SettingKind::Wallpaper) continue;  // not a number; the window shows the picture instead
        const auto value = root_.read(def);
        json entry = {{"min", def.min}, {"max", def.max}, {"value", nullptr}, {"available", value.has_value()}};
        if (value && value->present && value->type == REG_DWORD && value->data.size() == sizeof(DWORD)) {
            entry["value"] = *reinterpret_cast<const DWORD*>(value->data.data());
        }
        settings[def.id] = std::move(entry);
    }
    return {{"ok", true},
            {"settings", std::move(settings)},
            {"pending", apply_.hasPending()},
            {"secondsLeft", secondsLeft()},
            {"rollbackProblem", rollbackProblem_},
            {"restorePoint", hooks_.restorePointState()}};
}

EngineService::Reply EngineService::apply(const json& message) {
    const auto values = message.find("values");
    if (values == message.end() || !values->is_object() || values->empty()) return fail("badMessage");

    std::map<std::string, DWORD> wanted;
    for (const auto& [id, value] : values->items()) {
        if (!value.is_number_integer()) return fail("badValue");
        const bool negative = !value.is_number_unsigned() && value.get<int64_t>() < 0;
        if (negative || value.get<uint64_t>() > MAXDWORD) return fail("badValue");
        wanted[id] = static_cast<DWORD>(value.get<uint64_t>());
    }

    const auto config = message.find("config");
    if (config != message.end() && !config->is_object()) return fail("badMessage");
    if (apply_.hasPending()) return fail("pending");

    nextProfile_.reset();
    std::error_code ec;
    if (config != message.end() && !config_.save(widgetsBeforePath_)) return fail("storage");
    const auto result = apply_.apply(wanted);
    if (!result.ok) {
        std::filesystem::remove(widgetsBeforePath_, ec);  // safety: WinCust's own widgets-before.json
        json reply = fail(result.error.c_str());
        reply["failedId"] = result.failedId;
        if (apply_.hasPending() && deadline_ == 0) deadline_ = hooks_.nowMs() + kRetryMs;
        return reply;
    }
    if (config != message.end() && !setConfig(Config::fromJson(*config))) {
        rollBack();
        return fail("storage");
    }
    deadline_ = hooks_.nowMs() + hooks_.countdownMs;
    return {{"ok", true}, {"secondsLeft", secondsLeft()}};
}

EngineService::Reply EngineService::setWallpaper(const json& message) {
    const auto path = message.find("path");
    if (path == message.end() || !path->is_string()) return fail("badMessage");
    if (apply_.hasPending()) return fail("pending");
    const auto prepared = hooks_.prepareWallpaper(toWide(path->get<std::string>()));
    if (!prepared) return fail("badPicture");

    nextProfile_.reset();
    const auto result = apply_.applyExact({{"desktop.wallpaper", textValue(*prepared)}});
    if (!result.ok) {
        json reply = fail(result.error.c_str());
        if (apply_.hasPending() && deadline_ == 0) deadline_ = hooks_.nowMs() + kRetryMs;
        return reply;
    }
    deadline_ = hooks_.nowMs() + hooks_.countdownMs;
    return {{"ok", true}, {"secondsLeft", secondsLeft()}};
}

EngineService::Reply EngineService::keep() {
    if (!apply_.hasPending()) return fail("nothingPending");
    // The profile is written first: if we stop in between, the settings roll back and choosing
    // standard then has nothing left to do, which is harmless.
    const auto next = std::exchange(nextProfile_, std::nullopt);
    if (next && !setProfile(*next)) return fail("storage");
    std::error_code ec;
    std::filesystem::remove(widgetsBeforePath_, ec);  // safety: WinCust's own widgets-before.json
    if (!apply_.keep()) return fail("storage");
    deadline_ = 0;
    return {{"ok", true}};
}

EngineService::Reply EngineService::listProfiles() const {
    const auto number = [](const std::optional<RegValue>& value) -> json {
        if (!value || !value->present || value->type != REG_DWORD || value->data.size() != sizeof(DWORD)) return nullptr;
        return *reinterpret_cast<const DWORD*>(value->data.data());
    };
    json list = json::array();
    std::vector<std::string> ids = {kStandardProfile};
    for (const Profile& profile : profileDefs()) ids.push_back(profile.id);
    for (const std::string& id : ids) {
        json changes = json::object();
        const auto plan = planProfile(id, profile_, root_);
        if (plan) {
            for (const auto& [setting, target] : plan->targets) {
                changes[setting] = {{"from", number(root_.read(*findSetting(setting)))}, {"to", number(target)}};
            }
        }
        list.push_back({{"id", id}, {"changes", std::move(changes)}});
    }
    return {{"ok", true}, {"active", profile_.active}, {"profiles", std::move(list)}};
}

EngineService::Reply EngineService::applyProfile(const json& message) {
    const auto id = message.find("profile");
    if (id == message.end() || !id->is_string()) return fail("badMessage");
    const auto wanted = id->get<std::string>();
    if (apply_.hasPending()) return fail("pending");
    if (wanted == kStandardProfile && profile_.active == kStandardProfile) return fail("nothingToDo");

    auto plan = planProfile(wanted, profile_, root_);
    if (!plan) return fail("unknownProfile");
    if (plan->targets.empty()) {
        // Nothing in Windows has to change, so there is nothing to confirm.
        if (!setProfile(std::move(plan->next))) return fail("storage");
        return {{"ok", true}, {"secondsLeft", 0}};
    }
    const auto result = apply_.applyExact(plan->targets);
    if (!result.ok) {
        json reply = fail(result.error.c_str());
        reply["failedId"] = result.failedId;
        if (apply_.hasPending() && deadline_ == 0) deadline_ = hooks_.nowMs() + kRetryMs;
        return reply;
    }
    nextProfile_ = std::move(plan->next);
    deadline_ = hooks_.nowMs() + hooks_.countdownMs;
    return {{"ok", true}, {"secondsLeft", secondsLeft()}};
}

EngineService::Reply EngineService::changeConfig(const json& message) {
    const auto config = message.find("config");
    const auto autostart = message.find("autostart");
    if (config == message.end() || !config->is_object()) return fail("badMessage");
    if (autostart != message.end() && !autostart->is_boolean()) return fail("badMessage");

    if (!setConfig(Config::fromJson(*config))) return fail("storage");
    if (autostart != message.end() && !hooks_.autostartSet(autostart->get<bool>())) return fail("autostartFailed");
    return {{"ok", true}};
}

// Commands that start something the rollback cannot undo: only with "confirm": true.
EngineService::Reply EngineService::confirmed(const std::string& name, const json& message) {
    const auto confirm = message.find("confirm");
    if (confirm == message.end() || !confirm->is_boolean() || !confirm->get<bool>()) return fail("notConfirmed");
    if (name == "restartToFirmware") return hooks_.restartToFirmware() ? json{{"ok", true}} : fail("notAvailable");

    const auto app = message.find("app");
    if (app == message.end() || !app->is_string()) return fail("badMessage");
    return hooks_.uninstallApp(app->get<std::string>()) ? json{{"ok", true}} : fail("notAvailable");
}

int EngineService::secondsLeft() const {
    if (deadline_ == 0) return 0;
    const uint64_t now = hooks_.nowMs();
    return now >= deadline_ ? 0 : static_cast<int>((deadline_ - now + 999) / 1000);
}

}  // namespace wincust
