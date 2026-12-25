#include "ScriptsJson.h"

#include <format>

#include "core/game/Scripts.h"

using nlohmann::json;

namespace
{
    /**
     * A script variable's value: a number, a switch, a text or null as it is, an object, a struct and an array as an
     * object with what the read has of it.
     */
    json scriptValueJson(const f4cf::game::ScriptValue& value)
    {
        using Kind = f4cf::game::ScriptValue::Kind;
        switch (value.kind) {
        case Kind::None:
            return nullptr;
        case Kind::Text:
            return value.text;
        case Kind::Whole:
            return value.whole;
        case Kind::Decimal:
            return value.decimal;
        case Kind::Switch:
            return value.on;
        case Kind::Object: {
            json object{ { "type", value.text }, { "formId", std::format("{:08X}", value.owner.formId) }, { "name", value.ownerName } };
            if (value.owner.aliasId) {
                object["alias"] = *value.owner.aliasId;
            }
            if (value.owner.part) {
                object["part"] = true;
            }
            return object;
        }
        case Kind::Struct: {
            json members = json::object();
            for (const auto& member : value.members) {
                members[member.name] = scriptValueJson(member.value);
            }
            return { { "struct", value.text }, { "count", value.size }, { "members", std::move(members) } };
        }
        case Kind::Array: {
            json elements = json::array();
            for (const auto& element : value.elements) {
                elements.push_back(scriptValueJson(element));
            }
            return { { "count", value.size }, { "first", std::move(elements) } };
        }
        }
        return nullptr;
    }
}

namespace cheats_tools::areas::scripts
{
    /**
     * The scripts attached to a form, a quest or a reference, as its page reads them, for devbench, each its name, state, variables and properties.
     */
    json scriptsJson(const RE::TESForm& form)
    {
        json scripts = json::array();
        for (const auto& script : f4cf::game::readAttachedScripts(form)) {
            json variables = json::object();
            json properties = json::object();
            for (const auto& variable : script.variables) {
                (variable.property ? properties : variables)[variable.name] = scriptValueJson(variable.value);
            }
            scripts.push_back({ { "name", script.name }, { "state", script.state }, { "variables", std::move(variables) }, { "properties", std::move(properties) } });
        }
        return scripts;
    }
}
