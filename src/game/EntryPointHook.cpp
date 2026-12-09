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
#include <sstream>

using json = nlohmann::json;

namespace
{
    using cheats_tools::game::entry_points::EntryPoint;
    using cheats_tools::player::ResultCondition;
    using cheats_tools::player::ResultMode;

    // the entry points the engine has: HandleEntryPoint returns at once for one at or past it (cmp ebx, 0x9E)
    constexpr std::uint32_t ENTRY_POINT_COUNT = 0x9E;

    // the arguments the detour forwards: the entry point, the perk owner, then at most 3 more filter arguments and 3
    // results (the engine's table: 4 arguments at most, a value type of 3 results at most)
    constexpr std::size_t FORWARDED_ARGUMENTS = 8;

    // HandleEntryPoint's first 4 instructions, the same in VR 1.2.72 (0x14054B7E0) and flat 1.10.163 (0x140560D00),
    // 1.10.984 (0x1405C4B70) and 1.11.240 (0x140618860): mov rax, rsp, then rdx, r8 and r9 stored to the shadow space.
    // No RIP-relative operand, so the thunk runs them as they are copied. Checked in the decrypted exes of
    // D:\Modding\ with capstone, and in the VR game with devbench's memory.
    constexpr std::array<std::uint8_t, 15> PROLOGUE{ 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x4C, 0x89, 0x40, 0x18, 0x4C, 0x89, 0x48, 0x20 };

    // how far into HandleEntryPoint its table reads are looked for: at 0x89 to 0xA9 in each of the four exes
    constexpr std::size_t TABLE_READS_SPAN = 0x100;

    // HandleEntryPoint's reads of its tables, each a displacement from the image base (rcx) after these bytes:
    // `movzx ebp, byte [rax+rcx+disp32]`, a row's argument count (row + 8); `movzx r14d, byte [rax+rcx+disp32]`, its
    // value type (row + 0x18); `movzx esi|edi, byte [rcx+r14*4+disp32]`, the value type's result count (ModRM B4 or BC)
    constexpr std::array<std::uint8_t, 4> READ_ARGUMENT_COUNT{ 0x0F, 0xB6, 0xAC, 0x08 };
    constexpr std::array<std::uint8_t, 5> READ_VALUE_TYPE{ 0x44, 0x0F, 0xB6, 0xB4, 0x08 };
    constexpr std::array<std::uint8_t, 3> READ_RESULT_COUNT{ 0x42, 0x0F, 0xB6 };
    constexpr std::uint8_t RESULT_COUNT_SIB = 0xB1;
    constexpr std::uint32_t ARGUMENT_COUNT_OFFSET = 0x8;
    constexpr std::uint32_t VALUE_TYPE_OFFSET = 0x18;

    // jmp qword ptr [rip+0], then the absolute address: the thunk's way back into the function, and F4SE's branch
    constexpr std::size_t ABSOLUTE_JUMP_SIZE = 14;
    constexpr std::size_t BRANCH_SIZE = 5;

    /**
     * A row of the engine's entry point table, which HandleEntryPoint reads: its name (static), then the number of
     * filter arguments the caller passes, the perk owner first, their types, and the value type, filled by a static
     * initializer at startup (the file has zeros there). HandleEntryPoint reads the count at the row's +8 and the value
     * type at +0x18, the row the entry point times 0x20 from the table (VR 0x3739860, flat 1.10.163 0x3711FC0, 1.10.984
     * 0x2C95F70, 1.11.240 0x2F07200), which `findTables` reads from its code.
     */
    struct EntryPointRow
    {
        const char* name;
        std::uint64_t argumentCount;
        const void* argumentTypes;
        std::uint64_t valueType;
    };

    static_assert(sizeof(EntryPointRow) == 0x20);

    // the value type each entry point's results follow, 4 bytes a type, the result count the first (VR 0x373AE60, flat
    // 1.10.163 0x37135A0, 1.10.984 0x2C974E0, 1.11.240 0x2F08770); type 0, a float, has 1
    constexpr std::uint64_t FLOAT_VALUE_TYPE = 0;
    constexpr std::uint32_t VALUE_TYPE_COUNT = 7;

    // HandleEntryPoint as the detour calls it: variadic in the game, so the detour passes a fixed number of slots, more
    // than any entry point reads; on x64 the caller owns its stack, so the slots past the real arguments are harmless
    using HandleEntryPoint = void (*)(std::uint32_t, RE::Actor*, void*, void*, void*, void*, void*, void*);

    HandleEntryPoint g_original = nullptr;
    std::uintptr_t g_function = 0;
    // the engine's tables, read from HandleEntryPoint's code at install (findTables)
    const EntryPointRow* g_rows = nullptr;
    const std::uint32_t* g_resultCounts = nullptr;
    bool g_installed = false;
    std::string g_failure;
    std::once_flag g_installOnce;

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
     * How many results an entry point's value type has, from the engine's table (4 bytes a type, the count the first).
     */
    std::uint32_t resultCount(const std::uint64_t valueType)
    {
        return g_resultCounts && valueType < VALUE_TYPE_COUNT ? g_resultCounts[valueType] & 0xFF : 0;
    }

    /**
     * The displacement after the first match of an instruction's leading bytes in HandleEntryPoint's first
     * TABLE_READS_SPAN bytes, none where it has none; `sib`, where given, is the byte after the ModRM that follows them,
     * the ModRM itself any.
     */
    template <std::size_t N>
    std::optional<std::uint32_t> displacementAfter(const std::array<std::uint8_t, N>& bytes, const std::optional<std::uint8_t> sib = std::nullopt)
    {
        const auto code = reinterpret_cast<const std::uint8_t*>(g_function);
        const std::size_t length = N + (sib ? 2 : 0);
        for (std::size_t at = 0; at + length + sizeof(std::uint32_t) <= TABLE_READS_SPAN; ++at) {
            if (std::memcmp(code + at, bytes.data(), N) != 0 || (sib && code[at + N + 1] != *sib)) {
                continue;
            }
            std::uint32_t displacement = 0;
            std::memcpy(&displacement, code + at + length, sizeof(displacement));
            return displacement;
        }
        return std::nullopt;
    }

    /**
     * Finds the engine's tables from HandleEntryPoint's own reads of them, so one build works on each game and version
     * whose function has the same code: the rows from the argument count's read, checked against the value type's, and
     * the result counts. Their displacements are from the image base, which the function loads into rcx. Why not, where
     * a read is missing or the two reads disagree.
     */
    std::string findTables()
    {
        const auto argumentCount = displacementAfter(READ_ARGUMENT_COUNT);
        const auto valueType = displacementAfter(READ_VALUE_TYPE);
        // the result count's read: 42 0F B6, a ModRM for esi or edi (B4 or BC), then the SIB B1 (rcx + r14 * 4)
        const auto resultCounts = displacementAfter(READ_RESULT_COUNT, RESULT_COUNT_SIB);
        if (!argumentCount || !valueType || !resultCounts) {
            return "HandleEntryPoint does not read its tables as expected";
        }
        if (*valueType - *argumentCount != VALUE_TYPE_OFFSET - ARGUMENT_COUNT_OFFSET) {
            return std::format("HandleEntryPoint's table reads disagree: {:X} and {:X}", *argumentCount, *valueType);
        }
        const auto base = REL::Module::get().base();
        g_rows = reinterpret_cast<const EntryPointRow*>(base + *argumentCount - ARGUMENT_COUNT_OFFSET);
        g_resultCounts = reinterpret_cast<const std::uint32_t*>(base + *resultCounts);
        logger::info("Entry point tables at RVA {:X} (rows) and {:X} (result counts)", *argumentCount - ARGUMENT_COUNT_OFFSET, *resultCounts);
        return {};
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
        const auto count = resultCount(row[entryPoint].valueType);
        return count > 0 && index + count <= FORWARDED_ARGUMENTS ? static_cast<int>(index) : -1;
    }

    // __except's filter: EXCEPTION_EXECUTE_HANDLER
    constexpr int EXECUTE_HANDLER = 1;

    // TESForm::formID, as CommonLibF4VR's TESForm lays it out (TESForms.h, `formID; // 14`)
    constexpr std::uintptr_t FORM_ID_OFFSET = 0x14;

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
        const bool isFloat = index >= 0 && row[entryPoint].valueType == FLOAT_VALUE_TYPE;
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
     * Why the hook cannot go in, empty where it can: the function's prologue as the four exes have it (another plugin's
     * detour changes it), the engine's tables found from its code and a row's name checked, and room in the trampoline.
     */
    std::string checkBeforeInstall()
    {
        const auto prologue = reinterpret_cast<const std::uint8_t*>(g_function);
        if (std::memcmp(prologue, PROLOGUE.data(), PROLOGUE.size()) != 0) {
            return std::format("HandleEntryPoint does not start as expected (another plugin may hook it): {}", hexBytes(prologue, PROLOGUE.size()));
        }
        if (auto why = findTables(); !why.empty()) {
            return why;
        }
        const auto row = entryPointTable();
        const auto coneOfFire = static_cast<std::uint32_t>(EntryPoint::kModConeOfFireMult);
        if (!row[coneOfFire].name || std::strcmp(row[coneOfFire].name, "Mod Cone-of-fire Mult") != 0 || row[coneOfFire].argumentCount == 0) {
            return "the engine's entry point table is not where it is expected";
        }
        auto& trampoline = F4SE::GetTrampoline();
        if (trampoline.free_size() < PROLOGUE.size() + 2 * ABSOLUTE_JUMP_SIZE) {
            return std::format("{} bytes of trampoline are free", trampoline.free_size());
        }
        return {};
    }

    /**
     * Writes the detour: a thunk in the trampoline runs the 4 copied instructions and jumps on into the function past
     * them, which is the original the detour calls; then the function's first 5 bytes branch to the detour.
     */
    void writeDetour()
    {
        auto& trampoline = F4SE::GetTrampoline();
        auto* thunk = static_cast<std::uint8_t*>(trampoline.allocate(PROLOGUE.size() + ABSOLUTE_JUMP_SIZE));
        std::memcpy(thunk, PROLOGUE.data(), PROLOGUE.size());
        auto* jump = thunk + PROLOGUE.size();
        jump[0] = 0xFF;
        jump[1] = 0x25;
        std::memset(jump + 2, 0, 4);
        const std::uintptr_t back = g_function + PROLOGUE.size();
        std::memcpy(jump + 6, &back, sizeof(back));
        g_original = reinterpret_cast<HandleEntryPoint>(thunk);
        trampoline.write_branch<BRANCH_SIZE>(g_function, &detour);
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
        entry["valueType"] = r.valueType;
        entry["results"] = resultCount(r.valueType);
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
     * Installs the detour on BGSEntryPoint::HandleEntryPoint once (CommonLibF4VR's BGSEntryPoint.h, ID 714336, VR
     * 0x14054B7E0, status 4 in the VR address library; the address and the prologue checked in the game), after its
     * checks; false, with the reason kept for `failure`, where it does not go in. Flat's is ID 2206243 (NG and AE),
     * 714336 on 1.10.163, the same code in each.
     */
    bool install()
    {
        std::call_once(g_installOnce, [] {
            g_function = REL::Relocation<std::uintptr_t>{ REL::RelocationID(714336, 2206243) }.address();
            g_failure = checkBeforeInstall();
            if (!g_failure.empty()) {
                logger::error("Entry point hook not installed: {}", g_failure);
                return;
            }
            writeDetour();
            g_installed = true;
            logger::info("Entry point hook installed on HandleEntryPoint at {:X}", g_function);
        });
        return g_installed;
    }

    bool installed()
    {
        return g_installed;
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
     * try one in the game: no cheat owns it, so Reset leaves it, and it holds until cleared or the game quits.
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
            {
                std::scoped_lock lock(g_watchMutex);
                g_watches = std::move(watches);
                g_watching.store(!g_watches.empty());
            }
            updateActive();
        }

        json result{ { "hook", { { "installed", g_installed }, { "failure", g_failure }, { "address", std::format("{:X}", g_function) }, { "active", g_active.load() } } } };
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
