#include "EntryPointHook.h"

#include <array>
#include <atomic>
#include <bit>
#include <cstring>
#include <format>
#include <intrin.h>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <sstream>

#include "hooks/HotPatch.h"

using json = nlohmann::json;

namespace
{
    using cheats_tools::game::entry_points::EntryPoint;
    using cheats_tools::player::ResultCondition;
    using cheats_tools::player::ResultMode;

    // the entry points the engine has: HandleEntryPoint returns at once for one at or past it (cmp ebx, 0x9E)
    constexpr std::uint32_t ENTRY_POINT_COUNT = std::to_underlying(EntryPoint::kTotal);

    // the arguments the detour forwards: the entry point, the perk owner, then at most 3 more filter arguments and 3
    // results (the engine's table: 4 arguments at most, a value type of 3 results at most)
    constexpr std::size_t FORWARDED_ARGUMENTS = 8;

    // HandleEntryPoint's start, which the detour goes over: the 4 instructions FO4-CommonLib's hook site has, the same in
    // VR 1.2.72 (0x14054B7E0) and flat 1.10.163 (0x140560D00), 1.10.984 (0x1405C4B70) and 1.11.240 (0x140618860), none
    // with a RIP-relative operand, so the thunk runs them as they are copied, and each 16-byte aligned. The site's
    // padding, 5 int3 bytes before the start, is there in VR (16, at 0x14054B7D0) and 1.10.163 (16), not in 1.10.984
    // and 1.11.240 (1). Checked in the decrypted exes of D:\Modding\ with capstone, and in the VR game with devbench's
    // memory.
#ifdef ENABLE_FALLOUT_VR
    constexpr auto& HOOK_SITE = RE::VRHookSites::HandleEntryPointStart;
#else
    constexpr auto& HOOK_SITE = RE::FlatHookSites::HandleEntryPointStart;
#endif

    using cheats_tools::hooks::ABSOLUTE_JUMP_SIZE;
    using cheats_tools::hooks::HOT_PATCH_PADDING;
    using cheats_tools::hooks::LONG_JUMP_SIZE;
    using cheats_tools::hooks::SHORT_JUMP_SIZE;

    // the instruction the hot patch's short jump goes over, mov rax, rsp, which its thunk copies
    constexpr std::size_t HOT_PATCH_COPIED = 3;
    // F4SE's 5-byte branch of the install at load
    constexpr std::size_t BRANCH_SIZE = 5;

    // a row of the engine's entry point table (FO4-CommonLib's BGSEntryPoint::EntryPointData; VR 0x3739860, flat 1.10.163
    // 0x3711FC0, 1.10.984 0x2C95F70, 1.11.240 0x2F07200): its name, the number of filter arguments the caller passes, the
    // perk owner first, and the value type its results follow
    using EntryPointRow = RE::BGSEntryPoint::EntryPointData;

    // the value type of one float result; each type's result count is the engine's (VR 0x373AE60, flat 1.10.163
    // 0x37135A0, 1.10.984 0x2C974E0, 1.11.240 0x2F08770)
    constexpr std::uint32_t FLOAT_VALUE_TYPE = 0;

    // HandleEntryPoint as the detour calls it: variadic in the game, so the detour passes a fixed number of slots, more
    // than any entry point reads; on x64 the caller owns its stack, so the slots past the real arguments are harmless
    using HandleEntryPoint = void (*)(std::uint32_t, RE::Actor*, void*, void*, void*, void*, void*, void*);

    HandleEntryPoint g_original = nullptr;
    std::uintptr_t g_function = 0;
    // the engine's tables, kept once the install's checks found them as expected, before the install, so never written
    // while the detour reads them
    const EntryPointRow* g_rows = nullptr;
    const std::uint32_t* g_resultCounts = nullptr;
    std::atomic<bool> g_installed{ false };
    // the install's tries, on the game thread: at game load, and at a hook cheat's first turn on
    std::mutex g_installMutex;
    std::string g_failure;
    // the hook goes in at first use as a hot patch, chosen at game load where the function has room for it
    bool g_hotPatch = false;

    // a result set for the player or a watch on: the one flag the detour reads while neither is
    std::atomic<bool> g_active{ false };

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
     * original, and as the detour leaves it.
     */
    struct WatchedCall
    {
        std::uint32_t owner = 0;
        // the return address of the call into HandleEntryPoint, as an RVA, to find the code that reads the result
        std::uintptr_t caller = 0;
        std::optional<float> before;
        std::optional<float> after;
        std::optional<float> final;
        std::array<std::uintptr_t, FORWARDED_ARGUMENTS - 2> arguments{};
        // each filter argument past the owner as a form, where it points to a pointer to one: its form ID and type, and
        // a reference's base form ID and type
        std::array<std::string, FORWARDED_ARGUMENTS - 2> forms{};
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

    void updateActive()
    {
        g_active.store(g_resultsSet.load() > 0 || g_watching.load());
    }

    const EntryPointRow* entryPointTable()
    {
        return g_rows;
    }

    /**
     * How many results an entry point's value type has, from the engine's table.
     */
    std::uint32_t resultCount(const std::uint32_t valueType)
    {
        return g_resultCounts && valueType < RE::BGSEntryPoint::RESULT_TYPE_COUNT ? g_resultCounts[valueType] : 0;
    }

    /**
     * Where an entry point's first result is among the forwarded arguments: after the entry point, the perk owner and
     * the rest of its filter arguments, so at the argument count plus one. -1 where the table gives none that fits.
     */
    int resultIndex(const std::uint32_t entryPoint)
    {
        const auto row = entryPointTable();
        if (!row || entryPoint >= ENTRY_POINT_COUNT) {
            return -1;
        }
        const auto index = static_cast<std::size_t>(row[entryPoint].argumentCount) + 1;
        const auto count = resultCount(row[entryPoint].resultType);
        return count > 0 && index + count <= FORWARDED_ARGUMENTS ? static_cast<int>(index) : -1;
    }

    // __except's filter: EXCEPTION_EXECUTE_HANDLER
    constexpr int EXECUTE_HANDLER = 1;

    constexpr std::uintptr_t FORM_ID_OFFSET = offsetof(RE::TESForm, formID);

    /**
     * Reads a float a watch is told to read, where the table's count may still be wrong: a bad pointer answers false
     * instead of crashing the game. No C++ object here, as SEH needs.
     */
    bool readFloatGuarded(const float* where, float* out)
    {
        __try {
            *out = *where;
            return true;
        } __except (EXECUTE_HANDLER) {
            return false;
        }
    }

    /**
     * Reads a pointer-sized value a watch is told to read, guarded as readFloatGuarded.
     */
    bool readPointerGuarded(const std::uintptr_t* where, std::uintptr_t* out)
    {
        __try {
            *out = *where;
            return true;
        } __except (EXECUTE_HANDLER) {
            return false;
        }
    }

    /**
     * The form a filter argument points to, none where it is not one: the engine passes each as a pointer to a pointer
     * to the form (DetectionManager::CanRunDetection builds them on its stack), so the form is the pointer the argument
     * points to, taken where the game finds a form of its form ID at that very address.
     */
    RE::TESForm* formAtArgument(const void* argument)
    {
        std::uintptr_t pointer = 0;
        if (!argument || !readPointerGuarded(static_cast<const std::uintptr_t*>(argument), &pointer) || pointer < 0x10000) {
            return nullptr;
        }
        std::uintptr_t idWord = 0;
        if (!readPointerGuarded(reinterpret_cast<const std::uintptr_t*>(pointer + FORM_ID_OFFSET), &idWord)) {
            return nullptr;
        }
        const auto form = RE::TESForm::GetFormByID(static_cast<std::uint32_t>(idWord));
        return form && reinterpret_cast<std::uintptr_t>(form) == pointer ? form : nullptr;
    }

    /**
     * A filter argument as text for the watch, its form ID and type, empty where it is not a form.
     */
    std::string formOfArgument(const void* argument)
    {
        const auto form = formAtArgument(argument);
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

    std::optional<float> readFloat(const void* where)
    {
        float value = 0.0f;
        if (where && readFloatGuarded(static_cast<const float*>(where), &value)) {
            return value;
        }
        return std::nullopt;
    }

    bool isPlayer(const RE::Actor* owner)
    {
        return owner && owner == RE::PlayerCharacter::GetSingleton();
    }

    /**
     * Whether a result's condition holds for a call: always, or, for a chem's, the first filter argument after the owner
     * is a chem, an ALCH with the ObjectTypeChem keyword (Mod Spell Duration passes the spell there, then the target).
     */
    bool conditionHolds(const ResultCondition condition, const std::array<void*, FORWARDED_ARGUMENTS>& arguments)
    {
        if (condition == ResultCondition::Always) {
            return true;
        }
        const auto form = formAtArgument(arguments[2]);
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

    /**
     * The detour's work while a result is set or a watch is on: the original runs, then a float result set for the
     * player is written over what it left, where the player is the perk owner. A watched entry point keeps its counts
     * and its last calls.
     */
    void handleActive(const std::uint32_t entryPoint, RE::Actor* owner, const std::array<void*, FORWARDED_ARGUMENTS>& arguments, const std::uintptr_t caller)
    {
        const auto index = resultIndex(entryPoint);
        const auto row = entryPointTable();
        const bool isFloat = index >= 0 && row[entryPoint].resultType == FLOAT_VALUE_TYPE;
        void* const result = isFloat ? arguments[static_cast<std::size_t>(index)] : nullptr;
        const bool watched = g_watching.load(std::memory_order_relaxed) && entryPoint < ENTRY_POINT_COUNT && [&] {
            std::scoped_lock lock(g_watchMutex);
            return g_watches.contains(entryPoint);
        }();

        WatchedCall call;
        if (watched) {
            call.owner = owner ? owner->GetFormID() : 0;
            call.caller = caller - REL::Module::get().base();
            call.before = readFloat(result);
            const auto filters = index >= 0 ? static_cast<std::size_t>(index) : FORWARDED_ARGUMENTS;
            for (std::size_t i = 0; i < call.arguments.size(); ++i) {
                call.arguments[i] = reinterpret_cast<std::uintptr_t>(arguments[i + 2]);
                if (i + 2 < filters) {
                    call.forms[i] = formOfArgument(arguments[i + 2]);
                }
            }
        }

        g_original(entryPoint, owner, arguments[2], arguments[3], arguments[4], arguments[5], arguments[6], arguments[7]);

        const bool player = isPlayer(owner);
        if (watched) {
            call.after = readFloat(result);
        }
        if (result && player && entryPoint < ENTRY_POINT_COUNT && g_resultSet[entryPoint].load(std::memory_order_relaxed) &&
            conditionHolds(g_resultConditions[entryPoint].load(std::memory_order_relaxed), arguments)) {
            applyPlayerResult(entryPoint, *static_cast<float*>(result));
        }
        if (watched) {
            call.final = readFloat(result);
            std::scoped_lock lock(g_watchMutex);
            auto& watch = g_watches[entryPoint];
            ++watch.calls;
            if (player) {
                ++watch.playerCalls;
                watch.lastPlayer = call;
            } else {
                watch.lastOther = call;
            }
        }
    }

    /**
     * The detour on BGSEntryPoint::HandleEntryPoint, which every perk entry point goes through, very often: with no
     * result set and no watch on it tests one flag and calls the original. The function's entry jumps here, so the
     * return address is its caller's.
     */
    void detour(const std::uint32_t entryPoint, RE::Actor* owner, void* a3, void* a4, void* a5, void* a6, void* a7, void* a8)
    {
        if (!g_active.load(std::memory_order_relaxed)) {
            g_original(entryPoint, owner, a3, a4, a5, a6, a7, a8);
            return;
        }
        handleActive(entryPoint, owner, { nullptr, owner, a3, a4, a5, a6, a7, a8 }, reinterpret_cast<std::uintptr_t>(_ReturnAddress()));
    }

    std::string hexBytes(const std::uint8_t* bytes, const std::size_t count)
    {
        std::string text;
        for (std::size_t i = 0; i < count; ++i) {
            text += std::format("{}{:02X}", i ? " " : "", bytes[i]);
        }
        return text;
    }

    /**
     * Whether this game's HandleEntryPoint has room for the hot patch: the 5 int3 bytes before it, and a start where
     * the short jump's 2 bytes are one atomic store.
     */
    bool hasRoomForHotPatch()
    {
        return g_function && HOOK_SITE.HasPadding() && cheats_tools::hooks::isAtomicStore(g_function, SHORT_JUMP_SIZE);
    }

    /**
     * Why the hook cannot go in now, empty where it can, checked without writing to the game: the function's start as
     * the four exes have it (another plugin's detour changes it), for the hot patch its padding and an aligned start,
     * the engine's tables with a row's name checked, and room in the trampoline.
     */
    std::string checkBeforeInstall(const bool hotPatch)
    {
        if (!g_function) {
            return "HandleEntryPoint has no address on this game";
        }
        if (!HOOK_SITE.Verify()) {
            return std::format("HandleEntryPoint does not start as expected (another plugin may hook it): {}",
                hexBytes(reinterpret_cast<const std::uint8_t*>(g_function), HOOK_SITE.expected.size()));
        }
        if (hotPatch && !HOOK_SITE.HasPadding()) {
            return std::format("the {} bytes before HandleEntryPoint are not int3 padding (another plugin may use them): {}",
                HOT_PATCH_PADDING,
                hexBytes(reinterpret_cast<const std::uint8_t*>(g_function - HOT_PATCH_PADDING), HOT_PATCH_PADDING));
        }
        if (hotPatch && !cheats_tools::hooks::isAtomicStore(g_function, SHORT_JUMP_SIZE)) {
            return std::format("HandleEntryPoint at {:X} is not 2-byte aligned, so its short jump is not one atomic store", g_function);
        }
        if (!g_rows) {
            const auto rows = RE::BGSEntryPoint::GetEntryPoints();
            const auto& coneOfFire = rows[std::to_underlying(EntryPoint::kModConeOfFireMult)];
            if (!coneOfFire.name || std::strcmp(coneOfFire.name, "Mod Cone-of-fire Mult") != 0 || coneOfFire.argumentCount == 0) {
                return "the engine's entry point table is not where it is expected";
            }
            g_rows = rows.data();
            g_resultCounts = RE::BGSEntryPoint::GetResultCounts().data();
        }
        // the thunk and its jump back, and a jump on to the detour
        const auto copied = hotPatch ? HOT_PATCH_COPIED : HOOK_SITE.expected.size();
        if (const auto free = F4SE::GetTrampoline().free_size(); free < copied + 2 * ABSOLUTE_JUMP_SIZE) {
            return std::format("{} bytes of trampoline are free", free);
        }
        return {};
    }

    /**
     * Puts a thunk in the trampoline that runs the copied instructions and jumps on into the function past them: the
     * original the detour calls.
     */
    void writeThunk(const std::span<const std::uint8_t> copied)
    {
        const auto bytes = cheats_tools::hooks::thunk(copied, g_function + copied.size());
        auto* thunk = F4SE::GetTrampoline().allocate(bytes.size());
        std::memcpy(thunk, bytes.data(), bytes.size());
        g_original = reinterpret_cast<HandleEntryPoint>(thunk);
    }

    /**
     * The detour at game load, where no thread runs the function: the thunk copies the 4 instructions, then the
     * function's first 5 bytes branch to the detour, written in one go.
     */
    void writeDetourAtLoad()
    {
        writeThunk(HOOK_SITE.expected);
        F4SE::GetTrampoline().write_branch<BRANCH_SIZE>(g_function, &detour);
    }

    /**
     * Stores the short jump over the function's first 2 bytes as one locked write, the page made writable around it:
     * a thread fetching the start sees `mov rax, rsp` or the short jump, never half of each.
     */
    bool storeShortJump()
    {
        auto* at = reinterpret_cast<std::uint16_t*>(g_function);
        std::uint32_t protection = 0;
        if (!REX::W32::VirtualProtect(at, SHORT_JUMP_SIZE, REX::W32::PAGE_EXECUTE_READWRITE, &protection)) {
            return false;
        }
        const auto bytes = cheats_tools::hooks::shortJumpBack();
        std::uint16_t value = 0;
        std::memcpy(&value, bytes.data(), sizeof(value));
        std::atomic_ref(*at).store(value);
        REX::W32::VirtualProtect(at, SHORT_JUMP_SIZE, protection, &protection);
        return true;
    }

    /**
     * The detour during play, as a hot patch: the long jump to the detour goes into the int3 padding before the
     * function, which no thread runs, then the function's first 2 bytes become a short jump to it in one atomic store.
     * The bytes from the third on never change, so a thread past `mov rax, rsp` is not touched. Empty, or why not.
     */
    std::string writeHotPatch()
    {
        auto& trampoline = F4SE::GetTrampoline();
        const auto toDetour = cheats_tools::hooks::absoluteJump(reinterpret_cast<std::uintptr_t>(&detour));
        auto* jump = trampoline.allocate(toDetour.size());
        std::memcpy(jump, toDetour.data(), toDetour.size());
        const auto padding = g_function - HOT_PATCH_PADDING;
        const auto longJump = cheats_tools::hooks::longJump(padding, reinterpret_cast<std::uintptr_t>(jump));
        if (!longJump) {
            return "the trampoline is out of a long jump's reach of HandleEntryPoint";
        }
        // the thunk is the original before a thread can reach the detour: the short jump's locked store comes after
        writeThunk(HOOK_SITE.expected.first(HOT_PATCH_COPIED));
        REL::safe_write(padding, longJump->data(), LONG_JUMP_SIZE);
        REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), reinterpret_cast<void*>(padding), LONG_JUMP_SIZE);
        if (!storeShortJump()) {
            return "HandleEntryPoint's start could not be made writable";
        }
        REX::W32::FlushInstructionCache(REX::W32::GetCurrentProcess(), reinterpret_cast<void*>(g_function), SHORT_JUMP_SIZE);
        return {};
    }

    /**
     * Installs the detour the given way, under the install's lock: true where it went in, the reason kept otherwise.
     */
    bool installLocked(const bool hotPatch)
    {
        g_failure = checkBeforeInstall(hotPatch);
        if (g_failure.empty()) {
            if (hotPatch) {
                g_failure = writeHotPatch();
            } else {
                writeDetourAtLoad();
            }
        }
        if (!g_failure.empty()) {
            logger::error("Entry point hook not installed: {}", g_failure);
            return false;
        }
        g_installed.store(true);
        logger::info("Entry point hook installed on HandleEntryPoint at {:X}, {}", g_function, hotPatch ? "hot patched" : "at game load");
        return true;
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
        const auto row = entryPointTable();
        json entry{ { "id", std::format("0x{:02X}", entryPoint) } };
        if (!row) {
            return entry;
        }
        const auto& r = row[entryPoint];
        entry["name"] = r.name ? r.name : "";
        entry["arguments"] = r.argumentCount;
        entry["valueType"] = r.resultType;
        entry["results"] = resultCount(r.resultType);
        entry["resultIndex"] = resultIndex(entryPoint);
        if (g_resultSet[entryPoint].load()) {
            entry["playerResult"] = std::bit_cast<float>(g_resultBits[entryPoint].load());
            entry["playerMode"] = g_resultModes[entryPoint].load() == ResultMode::Multiply ? "multiply" : "set";
            entry["playerCondition"] = g_resultConditions[entryPoint].load() == ResultCondition::ChemSpell ? "chemSpell" : "always";
        } else {
            entry["playerResult"] = json();
        }
        return entry;
    }
}

namespace cheats_tools::game::entry_points
{
    /**
     * At game load, finds BGSEntryPoint::HandleEntryPoint at FO4-CommonLib's hook site (VR 0x14054B7E0; flat's function
     * is ID 714336 on 1.10.163, 2206243 on NG and AE, the same code in each) and picks how the detour goes in: where
     * the function has room for the hot patch (VR, flat 1.10.163) it waits for the first use; where not (flat 1.10.984
     * and 1.11.240) it goes in now, while no other thread runs the function, as a write during play could tear.
     */
    void onGameDataLoaded()
    {
        std::scoped_lock lock(g_installMutex);
        if (g_installed.load() || g_function) {
            return;
        }
        g_function = HOOK_SITE.address();
        g_hotPatch = hasRoomForHotPatch();
        if (g_hotPatch) {
            logger::debug("Entry point hook: HandleEntryPoint at {:X} takes a hot patch at first use", g_function);
            return;
        }
        installLocked(false);
    }

    /**
     * Installs the detour at its first use, a hook cheat turned on or devbench's `cheats` setting a result or starting a
     * watch, as the hot patch, after its checks; true where it is in, false with the reason kept for `failure`. Where
     * the game took it at load, only that install's result: no other moment is safe for it.
     */
    bool install()
    {
        if (g_installed.load()) {
            return true;
        }
        std::scoped_lock lock(g_installMutex);
        if (g_installed.load()) {
            return true;
        }
        if (!g_hotPatch) {
            if (g_failure.empty()) {
                g_failure = "the game's data is not loaded yet";
            }
            return false;
        }
        return installLocked(true);
    }

    bool installed()
    {
        return g_installed.load();
    }

    /**
     * Why the hook cannot go in now, empty where it is in or can go in, checked without writing to the game: what the
     * cheats' rows ask before a turn on installs it.
     */
    std::string whyNotInstall()
    {
        if (g_installed.load()) {
            return {};
        }
        std::scoped_lock lock(g_installMutex);
        if (!g_hotPatch) {
            return g_failure.empty() ? "the game's data is not loaded yet" : g_failure;
        }
        return checkBeforeInstall(true);
    }

    /**
     * Why the hook did not go in, empty where it did or has not been tried.
     */
    std::string failure()
    {
        return g_failure;
    }

    /**
     * Sets the result an entry point gives while the player is its perk owner: written over what the perks give (no
     * spread is kModConeOfFireMult at 0) or multiplying it, at every call or only where its condition holds. Only float
     * results are written.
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
        updateActive();
    }

    void clearPlayerResult(const EntryPoint entryPoint)
    {
        const auto index = static_cast<std::uint32_t>(entryPoint);
        if (index < ENTRY_POINT_COUNT && g_resultSet[index].exchange(false)) {
            --g_resultsSet;
        }
        updateActive();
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
     * after the original and as the detour leaves it, and the arguments past the owner. `table` lists every entry point.
     * `set` (entry point=value, comma-separated; an empty value clears it) sets the player's result as a cheat does, to
     * try one in the game: no cheat owns it, so Reset leaves it, and it holds until cleared or the game quits. A value
     * set or a watch started installs the hook first, as a hook cheat's turn on does.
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
                if (!install()) {
                    setError = std::format("the hook is not installed: {}", g_failure);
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
            if (!watches.empty() && !install()) {
                watchError = std::format("the hook is not installed: {}", g_failure);
                watches.clear();
            }
            {
                std::scoped_lock lock(g_watchMutex);
                g_watches = std::move(watches);
                g_watching.store(!g_watches.empty());
            }
            updateActive();
        }

        // checked first, as it finds the engine's tables the rows read
        const auto whyNot = whyNotInstall();
        json result{ { "hook",
            { { "installed", g_installed.load() },
                { "hotPatch", g_hotPatch },
                { "whyNot", whyNot },
                { "failure", g_failure },
                { "address", std::format("{:X}", g_function) },
                { "active", g_active.load() } } } };
        if (!watchError.empty()) {
            result["watchError"] = watchError;
        }
        if (!setError.empty()) {
            result["setError"] = setError;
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
