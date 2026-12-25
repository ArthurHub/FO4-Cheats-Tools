#include "GameValues.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <unordered_map>
#include <utility>

#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/GameSettings.h"
#include "core/game/LoadOrder.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::records::ListedRecord;
    using cheats_tools::records::RecordIndex;
    using cheats_tools::settings::Setting;
    using cheats_tools::settings::SettingIndex;
    using cheats_tools::settings::SettingKind;
    using cheats_tools::settings::SettingSource;
    using cheats_tools::settings::SettingValue;
    using json = nlohmann::json;
    using enum RE::ENUM_FORM_ID;

    // the record flag of a global its plugin has as Constant (xEdit's Constant, 0x40)
    constexpr std::uint32_t CONSTANT_FLAG = 1u << 6;

    // the globals changed in this session, each with its value from before the first change
    std::unordered_map<std::uint32_t, float> g_starts;

    // the session tracker's, given at the actions' registration, which puts them back at a load
    f4cf::game::HeldSettings* g_settings = nullptr;

    /**
     * A worker: reads the load order's globals (copied on the game thread), each by the editor ID the game finds it by,
     * or its form ID where the game has none.
     */
    RecordIndex scanGlobals(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::vector<ListedRecord> globals;
        for (const auto form : forms.of<RE::TESGlobal>()) {
            const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank == ranks.end()) {
                continue;
            }
            // a global keeps its editor ID itself
            const std::string editorId = form->formEditorID.c_str() ? form->formEditorID.c_str() : "";
            globals.push_back({ .formId = form->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .editorId = editorId.empty() ? std::format("{:08X}", form->GetFormID()) : editorId,
                .constant = (form->GetFormFlags() & CONSTANT_FLAG) != 0,
                .record = form });
        }
        logger::info("Globals: {} read", globals.size());
        return { std::move(plugins), std::move(globals) };
    }

    /**
     * A worker: reads the names of the game's settings, which the game makes at its start and keeps: its game settings,
     * its INI settings and its preferences. One with a name of no kind is left out.
     */
    SettingIndex scanSettings()
    {
        F4CF_PERF_FUNCTION();
        std::vector<Setting> settings;
        const auto add = [&](const RE::Setting* setting, const SettingSource source) {
            if (const auto kind = setting ? cheats_tools::settings::settingKind(setting->GetKey()) : std::nullopt) {
                settings.push_back({ .name = std::string(setting->GetKey()), .source = source, .kind = *kind, .record = setting });
            }
        };
        if (const auto game = RE::GameSettingCollection::GetSingleton()) {
            for (const auto& entry : game->settings) {
                add(entry.second, SettingSource::Game);
            }
        }
        if (const auto ini = RE::INISettingCollection::GetSingleton()) {
            for (const auto setting : ini->settings) {
                add(setting, SettingSource::Ini);
            }
        }
        if (const auto preferences = RE::INIPrefSettingCollection::GetSingleton()) {
            for (const auto setting : preferences->settings) {
                add(setting, SettingSource::Preference);
            }
        }
        logger::info("Settings: {} read", settings.size());
        return SettingIndex(std::move(settings));
    }

    // both read on a worker from the first ask on
    f4cf::common::BackgroundRead<RecordIndex> g_globals([] {
        return [forms = f4cf::game::FormArrays::copy({ kGLOB })] {
            return scanGlobals(forms);
        };
    });
    f4cf::common::BackgroundRead<SettingIndex> g_settingIndex([] {
        return [] {
            return scanSettings();
        };
    });
    bool g_dataLoaded = false;

    RE::TESGlobal* globalOf(const Params& params)
    {
        const auto form = cheats_tools::areas::formOf(params.getForm("global"));
        return form ? form->As<RE::TESGlobal>() : nullptr;
    }

    std::string globalName(const RE::TESGlobal& global)
    {
        const auto editorId = global.formEditorID.c_str();
        return editorId && *editorId ? std::string(editorId) : std::format("{:08X}", global.GetFormID());
    }

    ActionResult noGlobal(const Params& params)
    {
        const auto& global = params.getForm("global");
        return ActionResult::refused(common::formatText("globals.none", std::format("0x{:X}", global.localId), global.plugin));
    }

    /**
     * Sets a global in the game, which its scripts, quests and conditions read from then on, and keeps its value from
     * before the first change in the session, which goes as the global has it again.
     */
    ActionResult setGlobal(const Params& params)
    {
        if (!f4cf::game::getLoadedPlayer()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto global = globalOf(params);
        if (!global) {
            return noGlobal(params);
        }
        const float value = params.getFloat(VALUE_PARAM);
        if (!std::isfinite(value)) {
            return ActionResult::refused(common::text("globals.notFinite"));
        }
        const auto start = g_starts.try_emplace(global->GetFormID(), global->value).first;
        logger::info("Globals: {} set from {} to {}", globalName(*global), global->value, value);
        global->value = value;
        if (cheats_tools::settings::sameValue(start->second, value)) {
            g_starts.erase(start);
        }
        auto result = ActionResult::done(common::formatText("globals.set", globalName(*global), std::format("{}", value)));
        result.data = { { "value", value } };
        return result;
    }

    /**
     * Puts a global back to its value from before the first change in the session.
     */
    ActionResult resetGlobal(const Params& params)
    {
        const auto global = globalOf(params);
        if (!global) {
            return noGlobal(params);
        }
        const auto start = g_starts.find(global->GetFormID());
        if (start == g_starts.end()) {
            return ActionResult::refused(common::formatText("globals.notChanged", globalName(*global)));
        }
        const float value = start->second;
        g_starts.erase(start);
        logger::info("Globals: {} put back from {} to {}", globalName(*global), global->value, value);
        global->value = value;
        auto result = ActionResult::done(common::formatText("globals.reset", globalName(*global), std::format("{}", value)));
        result.data = { { "value", value } };
        return result;
    }

    /**
     * The game setting of a name, null for none and for an INI setting, which is not edited.
     */
    const RE::Setting* gameSetting(const std::string& name)
    {
        const auto game = RE::GameSettingCollection::GetSingleton();
        return game ? game->GetSetting(name) : nullptr;
    }

    /**
     * Holds a game setting at a value written as text, until it is put back, or a load puts it back, as no save has it.
     * The value it had before gives it up again.
     */
    ActionResult setSetting(const Params& params)
    {
        const auto& name = params.getString("setting");
        const auto setting = gameSetting(name);
        const auto now = setting ? f4cf::game::readSetting(*setting) : std::nullopt;
        if (!now) {
            return ActionResult::refused(common::formatText(setting ? "settings.notEditable" : "settings.none", name));
        }
        const auto& text = params.getString(VALUE_PARAM);
        const auto value = cheats_tools::settings::parseValue(*now, text);
        if (!value) {
            return ActionResult::refused(common::formatText("settings.badValue", text, name));
        }
        if (const auto original = g_settings->original(name); original && cheats_tools::settings::sameValue(*original, *value)) {
            g_settings->putBack(name);
        } else if (!g_settings->hold(name, *value)) {
            return ActionResult::failed(common::formatText("settings.notEditable", name));
        }
        auto result = ActionResult::done(common::formatText("settings.set", name, text));
        result.data = { { "value", text } };
        return result;
    }

    /**
     * Puts a held game setting back to the game's own value, whatever of the mod holds it.
     */
    ActionResult resetSetting(const Params& params)
    {
        const auto& name = params.getString("setting");
        const auto original = g_settings->original(name);
        if (!original) {
            return ActionResult::refused(common::formatText("settings.notChanged", name));
        }
        g_settings->putBack(name);
        const auto text = cheats_tools::settings::valueText(*original);
        auto result = ActionResult::done(common::formatText("settings.reset", name, text));
        result.data = { { "value", text } };
        return result;
    }

    /**
     * A setting's value as devbench reads it: a number, a switch or a text.
     */
    json valueJson(const SettingValue& value)
    {
        return std::visit(
            [](const auto& of) {
                return json(of);
            },
            value);
    }

    /**
     * The place of an id in a list of ids, none for one that is not in it.
     */
    template <typename Enum, std::size_t N>
    std::optional<Enum> idOf(const std::array<std::string_view, N>& ids, const std::string& id)
    {
        const auto found = std::ranges::find(ids, id);
        return found == ids.end() ? std::nullopt : std::optional(static_cast<Enum>(found - ids.begin()));
    }
}

namespace cheats_tools::areas::developer::settings
{
    /**
     * The changes of a global and of a game setting, and their way back. None is a favorite or run again: a value set is
     * one of the moment, and its row has Reset.
     */
    void registerValueActions(ActionRegistry& registry, f4cf::game::HeldSettings& settings)
    {
        g_settings = &settings;
        const auto add = [&registry](const char* id, std::vector<ParamDef> params, std::function<ActionResult(const Params&)> run) {
            registry.add({ .id = id, .actionClass = ActionClass::Persistent, .params = std::move(params), .run = std::move(run), .favorite = false, .recent = false });
        };
        add(SET_GLOBAL, { { .name = "global", .type = ParamType::Form }, { .name = VALUE_PARAM, .type = ParamType::Float } }, setGlobal);
        add(RESET_GLOBAL, { { .name = "global", .type = ParamType::Form } }, resetGlobal);
        add(SET_SETTING, { { .name = "setting", .type = ParamType::String }, { .name = VALUE_PARAM, .type = ParamType::String } }, setSetting);
        add(RESET_SETTING, { { .name = "setting", .type = ParamType::String } }, resetSetting);
    }

    /**
     * The game's data is loaded, so the globals and the settings can be read from now.
     */
    void setGameDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * On a new game and each save load: the save has its globals' values, so what they were before is forgotten. A
     * constant is in no save, so a load leaves the changed value: it goes back here.
     */
    void onValuesSessionLoaded()
    {
        for (const auto& [formId, value] : std::exchange(g_starts, {})) {
            const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId);
            if (global && (global->GetFormFlags() & CONSTANT_FLAG) != 0) {
                logger::info("Globals: constant {} put back from {} to {}", globalName(*global), global->value, value);
                global->value = value;
            }
        }
    }

    /**
     * The load order's globals, read on a worker from the first ask once the game's data is loaded. Null before that,
     * and while the worker reads them unless the ask waits. Game thread only.
     */
    const RecordIndex* globalIndex(const common::Await await)
    {
        return g_dataLoaded ? g_globals.get(await) : nullptr;
    }

    /**
     * The game's settings by name, read as the globals are.
     */
    const SettingIndex* settingIndex(const common::Await await)
    {
        return g_dataLoaded ? g_settingIndex.get(await) : nullptr;
    }

    float globalValue(const ListedRecord& global)
    {
        return static_cast<const RE::TESGlobal*>(global.record)->value;
    }

    /**
     * A changed global's value from before the first change in the session; none for one at that value.
     */
    std::optional<float> globalStart(const ListedRecord& global)
    {
        const auto start = g_starts.find(global.formId);
        return start == g_starts.end() || cheats_tools::settings::sameValue(start->second, globalValue(global)) ? std::nullopt : std::optional(start->second);
    }

    /**
     * Developer » Globals: its texts, its choices of Show, and the actions of its rows.
     */
    ValuesPage globalsPage()
    {
        return { .texts = "globals",
            .keys = { .filters = "globals.filters",
                .options = "",
                .section = "",
                .notReadYet = "globals.notReadYet",
                .nothingHere = "globals.nothingHere",
                .nothingMatches = "globals.nothingMatches",
                .matchesElsewhere = "globals.matchesElsewhere" },
            .listId = "GlobalRows",
            .fromKey = "globals.from",
            .showKey = "globals.show",
            .allPlugins = "globals.source.all",
            .allValues = "globals.heading.all",
            .shows = { ValuesShown::All, ValuesShown::Switches, ValuesShown::NotZero, ValuesShown::Changed },
            .setAction = SET_GLOBAL,
            .resetAction = RESET_GLOBAL,
            .formParam = "global" };
    }

    /**
     * A global's text in the help line: its form ID and plugin, and what a save and a load do to a change.
     */
    std::string globalHelp(const ListedRecord& global, const std::string& plugin)
    {
        return common::formatText(global.constant ? "globals.row.constant.help" : "globals.row.help", std::format("{:08X}", global.formId), plugin);
    }

    /**
     * The globals changed in the session, a line each for a snapshot: "TimeScale (0000003A), 20 from 16".
     */
    std::vector<std::string> changedGlobalLines()
    {
        std::vector<std::string> lines;
        for (const auto& [formId, start] : g_starts) {
            if (const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId); global && !cheats_tools::settings::sameValue(start, global->value)) {
                lines.push_back(std::format("{} ({:08X}), {} from {}",
                    globalName(*global),
                    formId,
                    cheats_tools::settings::valueText(global->value),
                    cheats_tools::settings::valueText(start)));
            }
        }
        std::ranges::sort(lines);
        return lines;
    }

    /**
     * A setting's value as the game runs with it now: a color as its parts, "255, 128, 0", a character as its number.
     */
    SettingValue settingValue(const Setting& setting)
    {
        const auto& record = *static_cast<const RE::Setting*>(setting.record);
        if (auto value = f4cf::game::readSetting(record)) {
            return *value;
        }
        switch (record.GetType()) {
        case RE::Setting::SETTING_TYPE::kRGB:
        case RE::Setting::SETTING_TYPE::kRGBA: {
            std::string parts;
            for (const auto part :
                record.GetType() == RE::Setting::SETTING_TYPE::kRGB ? std::span<const std::uint8_t>(record.GetRGB()) : std::span<const std::uint8_t>(record.GetRGBA())) {
                parts += std::format("{}{}", parts.empty() ? "" : ", ", part);
            }
            return parts;
        }
        case RE::Setting::SETTING_TYPE::kChar:
            return static_cast<std::int32_t>(record.GetChar());
        case RE::Setting::SETTING_TYPE::kUChar:
            return static_cast<std::int32_t>(record.GetUChar());
        default:
            return std::string();
        }
    }

    /**
     * The game's own value of a game setting the mod holds, by this page or by a cheat; none for one at that value.
     */
    std::optional<SettingValue> settingStart(const Setting& setting)
    {
        const auto original = setting.source == SettingSource::Game ? g_settings->original(setting.name) : std::nullopt;
        return original && !cheats_tools::settings::sameValue(*original, settingValue(setting)) ? original : std::nullopt;
    }
}

namespace
{
    namespace settings = cheats_tools::areas::developer::settings;

    /**
     * devbench's `globals`: the globals a query finds, each with its value now and before the first change.
     */
    json readGlobals(const json& args)
    {
        const auto index = settings::globalIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        std::optional<std::size_t> plugin;
        if (const auto name = cheats_tools::tool::textArg(args, "plugin", ""); !name.empty()) {
            const auto found = std::ranges::find(index->plugins(), name);
            if (found == index->plugins().end()) {
                return { { "error", std::format("no plugin {} is loaded", name) } };
            }
            plugin = static_cast<std::size_t>(found - index->plugins().begin());
        }
        const bool changedOnly = cheats_tools::tool::flagArg(args, "changed");
        const auto limit = cheats_tools::tool::limitArg(args, 500);
        std::size_t total = 0;
        auto globals = json::array();
        for (const auto place : index->find(plugin, cheats_tools::search::SearchQuery(cheats_tools::tool::textArg(args, "query", "")))) {
            const auto& global = index->records()[place];
            const auto start = settings::globalStart(global);
            if ((changedOnly && !start) || ++total > limit) {
                continue;
            }
            globals.push_back({ { "formId", std::format("{:08X}", global.formId) },
                { "editorId", global.editorId },
                { "plugin", index->plugins()[global.plugin] },
                { "localId", std::format("0x{:X}", global.localId) },
                { "constant", global.constant },
                { "value", settings::globalValue(global) },
                { "start", start ? json(*start) : json(nullptr) } });
        }
        return { { "total", total }, { "plugins", index->sources().size() }, { "globals", std::move(globals) } };
    }

    /**
     * devbench's `settings`: the settings a query finds, each with its value now and the game's own while it is held.
     */
    json readSettings(const json& args)
    {
        const auto index = settings::settingIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        std::optional<SettingSource> source;
        if (const auto id = cheats_tools::tool::textArg(args, "source", ""); !id.empty()) {
            source = idOf<SettingSource>(cheats_tools::settings::SETTING_SOURCE_IDS, id);
            if (!source) {
                return { { "error", "source is game, ini or preference" } };
            }
        }
        std::optional<SettingKind> kind;
        if (const auto id = cheats_tools::tool::textArg(args, "type", ""); !id.empty()) {
            kind = idOf<SettingKind>(cheats_tools::settings::SETTING_KIND_IDS, id);
            if (!kind) {
                return { { "error", "type is decimal, whole, switch, text or color" } };
            }
        }
        const bool changedOnly = cheats_tools::tool::flagArg(args, "changed");
        const auto limit = cheats_tools::tool::limitArg(args, 500);
        std::size_t total = 0;
        auto settings = json::array();
        for (const auto place : index->find(source, kind, cheats_tools::search::SearchQuery(cheats_tools::tool::textArg(args, "query", "")))) {
            const auto& setting = index->settings()[place];
            const auto start = settings::settingStart(setting);
            if ((changedOnly && !start) || ++total > limit) {
                continue;
            }
            settings.push_back({ { "name", setting.name },
                { "source", cheats_tools::settings::SETTING_SOURCE_IDS[static_cast<std::size_t>(setting.source)] },
                { "type", cheats_tools::settings::SETTING_KIND_IDS[static_cast<std::size_t>(setting.kind)] },
                { "value", valueJson(settings::settingValue(setting)) },
                { "start", start ? valueJson(*start) : json(nullptr) } });
        }
        return { { "total", total }, { "settings", std::move(settings) } };
    }
}

namespace cheats_tools::areas::developer::settings
{
    /**
     * devbench's `globals` and `settings`: the lists of the Globals and Game settings pages.
     */
    void addValueQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "globals",
            .summary = "globals lists the load order's globals with their values, changed with run developer.setGlobal and put back with run developer.resetGlobal",
            .description = "the globals, as Developer » Globals finds them: total, plugins (how many have globals) and globals (at most limit, by editor ID), each its "
                           "formId, editorId, plugin, localId, constant (no save keeps it, so a load puts a change back), value (now) and start (its value before the "
                           "first change in the session, null while it has that one)",
            .arguments = { { "query", { { "type", "string" }, { "description", "globals: a search, as the page's: words of the editor ID, or a form ID" } } },
                { "plugin", { { "type", "string" }, { "description", "globals: a plugin's file name, all at first" } } },
                { "changed", { { "type", "boolean" }, { "description", "globals: true lists only those changed in the session" } } } },
            .handler = readGlobals });
        tool.addQuery({ .name = "settings",
            .summary = "settings lists the game's settings and INI settings with their values, a game setting changed with run developer.setSetting and put back with run "
                       "developer.resetSetting",
            .description = "the game's settings, as Developer » Game settings finds them: total and settings (at most limit, by name), each its name (an INI one's with "
                           "its section, fDefaultWorldFOV:Display), source, type, value (what the game runs with now; a color as its parts, 'r, g, b') and start (the "
                           "game's own value while the mod holds another, null while it does not). Only the source game is changed; a load puts it back",
            .arguments = { { "query", { { "type", "string" }, { "description", "settings: a search, as the page's: words of the name" } } },
                { "source", { { "type", "string" }, { "description", "settings: game, ini or preference, all at first" } } },
                { "type", { { "type", "string" }, { "description", "settings: decimal, whole, switch, text or color, all at first" } } },
                { "changed", { { "type", "boolean" }, { "description", "settings: true lists only those the mod holds" } } } },
            .handler = readSettings });
    }
}
