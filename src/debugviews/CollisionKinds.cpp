#include "CollisionKinds.h"

namespace cheats_tools::debugviews
{
    /**
     * A layer's group, by its number as the game's COL_LAYER has it; one a plugin adds is Other.
     */
    LayerGroup layerGroupOf(const std::uint32_t layer)
    {
        switch (layer) {
        case 1: // static
        case 2: // animStatic
        case 9: // trees
        case 10: // props
        case 13: // terrain
        case 14: // trap
        case 17: // ground
        case 31: // stairHelper
            return LayerGroup::Solid;
        case 3: // transparent
        case 26: // transparentSmall
        case 28: // transparentSmallAnim
            return LayerGroup::SeeThrough;
        case 27: // invisibleWall
        case 35: // collisionBox
            return LayerGroup::InvisibleWall;
        case 4: // clutter
        case 5: // weapon
        case 19: // debrisSmall
        case 20: // debrisLarge
        case 25: // shellCasing
        case 29: // clutterLarge
            return LayerGroup::Loose;
        case 8: // biped
        case 30: // charController
        case 32: // deadBip
        case 33: // bipedNoCC
            return LayerGroup::Actor;
        case 11: // water
        case 12: // trigger
        case 16: // cloudTrap
        case 18: // portal
        case 21: // acousticSpace
        case 22: // actorZone
        case 23: // projectileZone
        case 24: // gasTrap
        case 34: // avoidBox
        case 37: // doorDetection
            return LayerGroup::Zone;
        case 15: // nonCollidable
            return LayerGroup::NoCollision;
        default:
            return LayerGroup::Other;
        }
    }

    /**
     * A group's color: those of the references' kinds where the two are alike, actors red, loose things amber, what is
     * built violet; the zones white, as the volumes.
     */
    KindColor layerGroupColor(const LayerGroup group)
    {
        switch (group) {
        case LayerGroup::Solid:
            return kindColor(ReferenceKind::Static);
        case LayerGroup::SeeThrough:
            return kindColor(ReferenceKind::DoorOrContainer);
        case LayerGroup::InvisibleWall:
            return unseenColor(UnseenKind::MissingModel);
        case LayerGroup::Loose:
            return kindColor(ReferenceKind::Item);
        case LayerGroup::Actor:
            return kindColor(ReferenceKind::Actor);
        case LayerGroup::Zone:
            return unseenColor(UnseenKind::Volume);
        case LayerGroup::NoCollision:
            return unseenColor(UnseenKind::Precombined);
        case LayerGroup::Other:
            break;
        }
        return kindColor(ReferenceKind::Other);
    }

    /**
     * A group's id, as its text's key in the legend ends (`debug.layers.actors`).
     */
    std::string_view layerGroupId(const LayerGroup group)
    {
        switch (group) {
        case LayerGroup::Solid:
            return "solid";
        case LayerGroup::SeeThrough:
            return "seeThrough";
        case LayerGroup::InvisibleWall:
            return "invisibleWalls";
        case LayerGroup::Loose:
            return "loose";
        case LayerGroup::Actor:
            return "actors";
        case LayerGroup::Zone:
            return "zones";
        case LayerGroup::NoCollision:
            return "noCollision";
        case LayerGroup::Other:
            break;
        }
        return "other";
    }

    /**
     * A body's kind: a zone by its layer whatever moves it, any other by what moves it.
     */
    CollisionKind collisionKindOf(const bool dynamic, const bool keyframed, const std::uint32_t layer)
    {
        if (layerGroupOf(layer) == LayerGroup::Zone) {
            return CollisionKind::Zone;
        }
        return dynamic ? CollisionKind::Physics : (keyframed ? CollisionKind::Animated : CollisionKind::Static);
    }

    std::string_view collisionKindId(const CollisionKind kind)
    {
        switch (kind) {
        case CollisionKind::Static:
            return "static";
        case CollisionKind::Physics:
            return "physics";
        case CollisionKind::Animated:
            return "animated";
        case CollisionKind::Zone:
            break;
        }
        return "zone";
    }
}
