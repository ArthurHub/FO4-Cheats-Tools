#pragma once

#include "navigation/CellIndex.h"

// Cells of the game and its Commonwealth, for the tests of the page that lists them.
namespace sample_cells
{
    /**
     * Three interiors, two with a name of the game's, and two exteriors of the Commonwealth, which has five squares, 1, 0
     * not among them.
     */
    inline cheats_tools::navigation::CellIndex index()
    {
        using cheats_tools::navigation::CellKind;
        return { { "Fallout4.esm", "DLCCoast.esm" },
            { { .formId = 0x1F7A9, .localId = 0x1F7A9, .editorId = "QASmoke" },
                { .formId = 0x220CB, .localId = 0x220CB, .name = "Boston Public Library", .editorId = "BostonPublicLibrary01" },
                { .formId = 0x3D4A2, .localId = 0x3D4A2, .name = "Abernathy Farm Cellar", .editorId = "AbernathyFarmCellar" },
                { .formId = 0xDB45, .localId = 0xDB45, .editorId = "PoseidonEnergyTurbineExt", .kind = CellKind::Exterior, .square = { 2, 7 } },
                { .formId = 0xE0A1, .localId = 0xE0A1, .editorId = "AbernathyFarmExt", .kind = CellKind::Exterior, .square = { -21, 17 } } },
            { { .plugin = "Fallout4.esm",
                  .localId = 0x3C,
                  .editorId = "Commonwealth",
                  .name = "Commonwealth",
                  .squares = { { -30, -28 }, { -21, 17 }, { 0, 0 }, { 2, 7 }, { 25, 27 } } },
                { .plugin = "DLCCoast.esm", .localId = 0xB0F, .editorId = "DLC03FarHarbor", .name = "Far Harbor", .squares = { { 0, 0 } } } } };
    }
}
