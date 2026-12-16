#include "EntryPointHook.h"

#include <array>
#include <atomic>
#include <bit>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <ranges>
#include <sstream>
#include <vector>

#include "core/common/CallSiteHook.h"
#include "core/common/FunctionStartHook.h"
#include "core/game/PerkEntryPoints.h"

using json = nlohmann::json;

namespace
{
    namespace perks = f4cf::game;
    using cheats_tools::game::entry_points::EntryPoint;
    using cheats_tools::player::ResultCondition;
    using cheats_tools::player::ResultMode;

    // the entry points the engine has
    constexpr std::uint32_t ENTRY_POINT_COUNT = std::to_underlying(EntryPoint::kTotal);

    // the value type of one float result
    constexpr std::uint32_t FLOAT_VALUE_TYPE = 0;

    // the mod's handler of an entry point with a result set or a watch on, one for both, so a watch reads the result as
    // the player's leaves it
    constexpr std::string_view HANDLER_KEY = "cheats";

    // the player's results, by entry point: set, the float's bits, how it meets the game's and when it applies
    std::array<std::atomic<bool>, ENTRY_POINT_COUNT> g_resultSet{};
    std::array<std::atomic<std::uint32_t>, ENTRY_POINT_COUNT> g_resultBits{};
    std::array<std::atomic<ResultMode>, ENTRY_POINT_COUNT> g_resultModes{};
    std::array<std::atomic<ResultCondition>, ENTRY_POINT_COUNT> g_resultConditions{};

    // ObjectTypeChem, the keyword a chem's ALCH record has (Fallout4.esm KYWD 0x0F4AE7; Buffout and Jet have it)
    constexpr RE::TESFormID CHEM_KEYWORD = 0x0F4AE7;
    std::atomic<int> g_resultsSet{ 0 };

    /**
     * One call the watch keeps: the perk owner, where it was called from, and the result before the call, after the
     * original, and as the handler leaves it.
     */
    struct WatchedCall
    {
        std::uint32_t owner = 0;
        // the return address of the call into HandleEntryPoint, as an RVA, to find the code that reads the result
        std::uintptr_t caller = 0;
        std::optional<float> before;
        std::optional<float> after;
        std::optional<float> final;
        std::array<std::uintptr_t, perks::PERK_ENTRY_POINT_ARGUMENTS> arguments{};
        // each filter argument past the owner as a form, where it points to a pointer to one: its form ID and type, and
        // a reference's base form ID and type
        std::array<std::string, perks::PERK_ENTRY_POINT_ARGUMENTS> forms{};
    };

    struct Watch
    {
        std::uint64_t calls = 0;
        std::uint64_t playerCalls = 0;
        std::optional<WatchedCall> lastPlayer;
        std::optional<WatchedCall> lastOther;
    };

    std::atomic<bool> g_watching{ false };
    std::mutex g_watchMutex;
    std::map<std::uint32_t, Watch> g_watches;

    /**
     * A filter argument as text for the watch, its form ID and type, empty where it is not a form.
     */
    std::string formOfArgument(const void* argument)
    {
        const auto form = perks::getPerkEntryPointForm(argument);
        if (!form) {
            return {};
        }
        auto text = std::format("{:08X} type {}", form->GetFormID(), static_cast<int>(form->GetFormType()));
        if (const auto reference = form->As<RE::TESObjectREFR>(); reference && reference->data.objectReference) {
            const auto base = reference->data.objectReference;
            text += std::format(" base {:08X} type {}", base->GetFormID(), static_cast<int>(base->GetFormType()));
        }
        return text;
    }

    bool isPlayer(const RE::Actor* owner)
    {
        return owner && owner == RE::PlayerCharacter::GetSingleton();
    }

    /**
     * Whether a result's condition holds for a call: always, or, for a chem's, the first filter argument after the owner
     * is a chem, an ALCH with the ObjectTypeChem keyword (Mod Spell Duration passes the spell there, then the target).
     */
    bool conditionHolds(const ResultCondition condition, const perks::PerkEntryPointCall& call)
    {
        if (condition == ResultCondition::Always) {
            return true;
        }
        const auto form = perks::getPerkEntryPointForm(call.arguments[0]);
        const auto keywords = form && form->IsAlchemyItem() ? form->As<RE::BGSKeywordForm>() : nullptr;
        return keywords && keywords->HasKeywordID(CHEM_KEYWORD);
    }

    /**
     * The player's result for an entry point, written over the game's or multiplying it.
     */
    void applyPlayerResult(const std::uint32_t entryPoint, float& result)
    {
        const auto value = std::bit_cast<float>(g_resultBits[entryPoint].load(std::memory_order_relaxed));
        result = g_resultModes[entryPoint].load(std::memory_order_relaxed) == ResultMode::Multiply ? result * value : value;
    }

    bool isWatched(const std::uint32_t entryPoint)
    {
        if (!g_watching.load(std::memory_order_relaxed)) {
            return false;
        }
        std::scoped_lock lock(g_watchMutex);
        return g_watches.contains(entryPoint);
    }

    /**
     * The mod's handler of an entry point, after the perks gave their results: a float result set for the player is
     * written over what they left, where the player is the perk owner. A watched entry point keeps its counts and its
     * last calls.
     */
    void handleCall(perks::PerkEntryPointCall& call)
    {
        const auto entryPoint = std::to_underlying(call.entryPoint);
        const bool watched = isWatched(entryPoint);

        WatchedCall watchedCall;
        if (watched) {
            const auto info = perks::getPerkEntryPointInfo(call.entryPoint);
            // the filter arguments before the results; every argument where the table gives no result that fits
            const auto filters = info && info->firstResult >= 0 ? static_cast<std::size_t>(info->firstResult) : call.arguments.size();
            watchedCall.owner = call.owner ? call.owner->GetFormID() : 0;
            watchedCall.caller = call.caller - REL::Module::get().base();
            watchedCall.before = call.resultBefore;
            watchedCall.after = call.readResult();
            for (std::size_t i = 0; i < call.arguments.size(); ++i) {
                watchedCall.arguments[i] = reinterpret_cast<std::uintptr_t>(call.arguments[i]);
                if (i < filters) {
                    watchedCall.forms[i] = formOfArgument(call.arguments[i]);
                }
            }
        }

        const bool player = isPlayer(call.owner);
        if (call.result && player && g_resultSet[entryPoint].load(std::memory_order_relaxed) &&
            conditionHolds(g_resultConditions[entryPoint].load(std::memory_order_relaxed), call)) {
            applyPlayerResult(entryPoint, *call.result);
        }
        if (watched) {
            watchedCall.final = call.readResult();
            std::scoped_lock lock(g_watchMutex);
            auto& watch = g_watches[entryPoint];
            ++watch.calls;
            if (player) {
                ++watch.playerCalls;
                watch.lastPlayer = watchedCall;
            } else {
                watch.lastOther = watchedCall;
            }
        }
    }

    /**
     * Sets the mod's handler of an entry point while it has a result set for the player or a watch on, and removes it
     * when neither: the entry point costs the hook one flag again.
     */
    void updateHandler(const std::uint32_t entryPoint)
    {
        const auto point = static_cast<EntryPoint>(entryPoint);
        bool watched = false;
        {
            std::scoped_lock lock(g_watchMutex);
            watched = g_watches.contains(entryPoint);
        }
        if (g_resultSet[entryPoint].load() || watched) {
            perks::setPerkEntryPointHandler(HANDLER_KEY, point, handleCall);
        } else {
            perks::removePerkEntryPointHandler(HANDLER_KEY, point);
        }
    }

    /**
     * An entry point from a devbench argument: its number, decimal or 0x hex.
     */
    std::optional<std::uint32_t> parseEntryPoint(const std::string& text)
    {
        try {
            std::size_t used = 0;
            const auto value = std::stoul(text, &used, 0);
            if (used == text.size() && value < ENTRY_POINT_COUNT) {
                return static_cast<std::uint32_t>(value);
            }
        } catch (const std::exception&) {
        }
        return std::nullopt;
    }

    json optionalFloat(const std::optional<float>& value)
    {
        return value ? json(*value) : json();
    }

    json callJson(const std::optional<WatchedCall>& call)
    {
        if (!call) {
            return json();
        }
        json arguments = json::array();
        for (const auto argument : call->arguments) {
            arguments.push_back(std::format("{:X}", argument));
        }
        json forms = json::array();
        for (const auto& form : call->forms) {
            forms.push_back(form);
        }
        return { { "owner", std::format("{:08X}", call->owner) },
            { "caller", std::format("{:X}", call->caller) },
            { "before", optionalFloat(call->before) },
            { "after", optionalFloat(call->after) },
            { "final", optionalFloat(call->final) },
            { "arguments", arguments },
            { "forms", forms } };
    }

    json rowJson(const std::uint32_t entryPoint)
    {
        json entry{ { "id", std::format("0x{:02X}", entryPoint) } };
        const auto info = perks::getPerkEntryPointInfo(static_cast<EntryPoint>(entryPoint));
        if (!info) {
            return entry;
        }
        entry["name"] = info->name;
        entry["arguments"] = info->arguments;
        entry["valueType"] = info->valueType;
        entry["results"] = info->results;
        // among all of HandleEntryPoint's arguments, the entry point 0 and the owner 1
        entry["resultIndex"] = info->firstResult >= 0 ? info->firstResult + 2 : -1;
        if (g_resultSet[entryPoint].load()) {
            entry["playerResult"] = std::bit_cast<float>(g_resultBits[entryPoint].load());
            entry["playerMode"] = g_resultModes[entryPoint].load() == ResultMode::Multiply ? "multiply" : "set";
            entry["playerCondition"] = g_resultConditions[entryPoint].load() == ResultCondition::ChemSpell ? "chemSpell" : "always";
        } else {
            entry["playerResult"] = json();
        }
        return entry;
    }

    std::string_view placeName(const std::optional<f4cf::common::HookPlace> place)
    {
        if (!place) {
            return "";
        }
        switch (*place) {
        case f4cf::common::HookPlace::InPlace:
            return "inPlace";
        case f4cf::common::HookPlace::Covered:
            return "covered";
        default:
            return "gone";
        }
    }

    // devbench's chain test: a second hook on HandleEntryPoint from this DLL, written as another framework mod's would
    // be, which counts the calls through it and calls on
#ifdef ENABLE_FALLOUT_VR
    constexpr auto& HOOK_SITE = RE::VRHookSites::HandleEntryPointStart;
#else
    constexpr auto& HOOK_SITE = RE::FlatHookSites::HandleEntryPointStart;
#endif
    using HandleEntryPoint = void (*)(std::uint32_t, RE::Actor*, void*, void*, void*, void*, void*, void*);

    std::uintptr_t g_chainTestOriginal = 0;
    std::atomic<std::uint64_t> g_chainTestCalls{ 0 };
    std::optional<f4cf::common::FunctionStartHook> g_chainTestHook;

    void chainTestDetour(const std::uint32_t entryPoint, RE::Actor* owner, void* a3, void* a4, void* a5, void* a6, void* a7, void* a8)
    {
        g_chainTestCalls.fetch_add(1, std::memory_order_relaxed);
        reinterpret_cast<HandleEntryPoint>(g_chainTestOriginal)(entryPoint, owner, a3, a4, a5, a6, a7, a8);
    }

    /**
     * devbench's `chainTest`: the chain test's hook, written once while the game runs, before or after the cheats' hook,
     * to see the two chain in the game in either order; and where it stands.
     */
    json chainTest(const bool install)
    {
        if (install && !g_chainTestHook) {
            g_chainTestHook = f4cf::common::writeFunctionStartHook(HOOK_SITE.address(),
                HOOK_SITE.expected,
                reinterpret_cast<std::uintptr_t>(&chainTestDetour),
                g_chainTestOriginal,
                "Chain test hook",
                f4cf::common::HookMoment::WhileRunning);
        }
        if (!g_chainTestHook) {
            return json();
        }
        const auto& hook = *g_chainTestHook;
        return { { "installed", hook.written() },
            { "failure", hook.failure() },
            { "chainedOnto", hook.chainedOnto() ? f4cf::common::describeHookOwner(hook.chainedOnto()) : std::string() },
            { "place", hook.written() ? placeName(hook.place()) : "" },
            { "calls", g_chainTestCalls.load() } };
    }
}

namespace cheats_tools::game::entry_points
{
    /**
     * Sets the result an entry point gives while the player is its perk owner: written over what the perks give (no
     * spread is kModConeOfFireMult at 0) or multiplying it, at every call or only where its condition holds. Only float
     * results are written. The framework's hook calls the mod's handler of the entry point from now on.
     */
    void setPlayerResult(const EntryPoint entryPoint, const float value, const ResultMode mode, const ResultCondition condition)
    {
        const auto index = static_cast<std::uint32_t>(entryPoint);
        if (index >= ENTRY_POINT_COUNT) {
            return;
        }
        g_resultModes[index].store(mode);
        g_resultConditions[index].store(condition);
        g_resultBits[index].store(std::bit_cast<std::uint32_t>(value));
        if (!g_resultSet[index].exchange(true)) {
            ++g_resultsSet;
        }
        updateHandler(index);
    }

    void clearPlayerResult(const EntryPoint entryPoint)
    {
        const auto index = static_cast<std::uint32_t>(entryPoint);
        if (index < ENTRY_POINT_COUNT && g_resultSet[index].exchange(false)) {
            --g_resultsSet;
            updateHandler(index);
        }
    }

    bool hasPlayerResult(const EntryPoint entryPoint)
    {
        const auto index = static_cast<std::uint32_t>(entryPoint);
        return index < ENTRY_POINT_COUNT && g_resultSet[index].load();
    }

    /**
     * devbench's `cheats`, the hook's part: whether it is installed and why not, and the entry points as the engine's
     * table has them, each with its arguments, value type, results, where the first result is among the arguments, and
     * the player's result set. `watch` (entry points, comma-separated, "" to stop) records their calls from now on:
     * calls, the player's, and the last call of the player and of another owner, each its owner, the result before,
     * after the original and as the handler leaves it, and the arguments past the owner. `table` lists every entry point.
     * `set` (entry point=value, comma-separated; an empty value clears it) sets the player's result as a cheat does, to
     * try one in the game: no cheat owns it, so Reset leaves it, and it holds until cleared or the game quits. A value
     * set or a watch started installs the hook first, as a hook cheat's turn on does. `chainTest` writes a second hook
     * on the function, to see the two chain.
     */
    json readEntryPoints(const json& args)
    {
        std::string setError;
        if (const auto set = args.find("set"); set != args.end() && set->is_string()) {
            std::stringstream list(set->get<std::string>());
            for (std::string item; std::getline(list, item, ',');) {
                std::erase_if(item, [](const char c) {
                    return c == ' ';
                });
                const auto equals = item.find('=');
                const auto entryPoint = equals == std::string::npos ? std::nullopt : parseEntryPoint(item.substr(0, equals));
                if (!entryPoint) {
                    setError = std::format("not entry point=value: {}", item);
                    continue;
                }
                const auto value = item.substr(equals + 1);
                if (value.empty()) {
                    clearPlayerResult(static_cast<EntryPoint>(*entryPoint));
                    continue;
                }
                if (!perks::installPerkEntryPointHook()) {
                    setError = std::format("the hook is not installed: {}", perks::getPerkEntryPointHookState().failure);
                    continue;
                }
                try {
                    setPlayerResult(static_cast<EntryPoint>(*entryPoint), std::stof(value));
                } catch (const std::exception&) {
                    setError = std::format("not a number: {}", value);
                }
            }
        }
        std::string watchError;
        if (const auto watch = args.find("watch"); watch != args.end() && watch->is_string()) {
            std::map<std::uint32_t, Watch> watches;
            std::stringstream list(watch->get<std::string>());
            for (std::string item; std::getline(list, item, ',');) {
                std::erase_if(item, [](const char c) {
                    return c == ' ';
                });
                if (item.empty()) {
                    continue;
                }
                if (const auto entryPoint = parseEntryPoint(item)) {
                    watches[*entryPoint] = {};
                } else {
                    watchError = std::format("not an entry point: {}", item);
                }
            }
            if (!watches.empty() && !perks::installPerkEntryPointHook()) {
                watchError = std::format("the hook is not installed: {}", perks::getPerkEntryPointHookState().failure);
                watches.clear();
            }
            std::vector<std::uint32_t> changed;
            {
                std::scoped_lock lock(g_watchMutex);
                for (const auto& entryPoint : g_watches | std::views::keys) {
                    changed.push_back(entryPoint);
                }
                for (const auto& entryPoint : watches | std::views::keys) {
                    changed.push_back(entryPoint);
                }
                g_watches = std::move(watches);
                g_watching.store(!g_watches.empty());
            }
            for (const auto entryPoint : changed) {
                updateHandler(entryPoint);
            }
        }
        const auto chainTestResult = chainTest(args.value("chainTest", false));

        // read first, as its check finds the engine's tables the rows read
        const auto hook = perks::getPerkEntryPointHookState();
        json result{ { "hook",
            { { "installed", hook.installed },
                { "hotPatch", hook.atFirstUse },
                { "whyNot", hook.whyNot },
                { "failure", hook.failure },
                { "address", std::format("{:X}", hook.address) },
                { "active", g_resultsSet.load() > 0 || g_watching.load() },
                { "chainedOnto", hook.chainedOnto },
                { "place", placeName(hook.place) } } } };
        if (!watchError.empty()) {
            result["watchError"] = watchError;
        }
        if (!setError.empty()) {
            result["setError"] = setError;
        }
        if (!chainTestResult.is_null()) {
            result["chainTest"] = chainTestResult;
        }
        json watched = json::array();
        {
            std::scoped_lock lock(g_watchMutex);
            for (const auto& [entryPoint, watch] : g_watches) {
                auto entry = rowJson(entryPoint);
                entry["calls"] = watch.calls;
                entry["playerCalls"] = watch.playerCalls;
                entry["lastPlayer"] = callJson(watch.lastPlayer);
                entry["lastOther"] = callJson(watch.lastOther);
                watched.push_back(std::move(entry));
            }
        }
        result["watched"] = std::move(watched);
        if (args.value("table", false)) {
            json table = json::array();
            for (std::uint32_t entryPoint = 0; entryPoint < ENTRY_POINT_COUNT; ++entryPoint) {
                table.push_back(rowJson(entryPoint));
            }
            result["table"] = std::move(table);
        }
        return result;
    }
}
