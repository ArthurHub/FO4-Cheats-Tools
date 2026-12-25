#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::world
{
    /**
     * What a world object is, by its record's type, in the Type list's order.
     */
    enum class ObjectType : std::uint8_t
    {
        Furniture,
        Containers,
        Activators,
        Doors,
        Lights,
        Flora,
        MovableStatics,
        Statics
    };

    inline constexpr std::array OBJECT_TYPES{ ObjectType::Furniture,
        ObjectType::Containers,
        ObjectType::Activators,
        ObjectType::Doors,
        ObjectType::Lights,
        ObjectType::Flora,
        ObjectType::MovableStatics,
        ObjectType::Statics };

    /**
     * An object of the load order to place: its form ID in this game, its plugin by its place in the index's plugins, its
     * form ID within it, its editor ID, or its form ID where the game has none for it, the name the player sees, empty for
     * most, and its type.
     */
    struct WorldObject
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string editorId;
        std::string name;
        ObjectType type = ObjectType::Statics;
    };

    /**
     * Every object of the load order, by editor ID, and what the page asks of it: the plugins with objects, how many a
     * plugin has of a type, and those a query finds. Places in it are stable for its life.
     */
    class ObjectIndex
    {
    public:
        ObjectIndex(std::vector<std::string> plugins, std::vector<WorldObject> objects);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<WorldObject>& objects() const
        {
            return _objects;
        }

        // the plugins that have objects, by place, in load order
        [[nodiscard]] const std::vector<std::size_t>& sources() const
        {
            return _sources;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> plugin, std::optional<ObjectType> type, const search::SearchQuery& query) const;
        [[nodiscard]] std::size_t count(std::optional<std::size_t> plugin, std::optional<ObjectType> type) const;
        [[nodiscard]] const WorldObject* byForm(std::uint32_t formId) const;

    private:
        std::vector<std::string> _plugins;
        std::vector<WorldObject> _objects;
        // each object's editor ID and name, folded once
        std::vector<search::FoldedName> _editorIds;
        std::vector<search::FoldedName> _names;
        std::vector<std::size_t> _sources;
        // how many objects each plugin has of each type
        std::vector<std::array<std::size_t, OBJECT_TYPES.size()>> _counts;
    };

    std::string_view objectTypeId(ObjectType type);
    std::optional<ObjectType> objectTypeOf(std::string_view recordType);
    bool needsPlugin(std::optional<std::size_t> plugin, ObjectType type, const search::SearchQuery& query);
}
