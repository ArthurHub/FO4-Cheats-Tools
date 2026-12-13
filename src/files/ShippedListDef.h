#pragma once

// Plain std: a reader's header states its list with it.

namespace cheats_tools::files
{
    /**
     * A list file the DLL ships the defaults of, stated once by its reader: what its read, its first-run write, the
     * merge of new shipped entries and the restore all go by.
     */
    struct ShippedListDef
    {
        // its name in the mod's folder
        const char* file;
        // the embedded resource of its defaults, an IDR_* of Resources.h
        int resource;
        // its entries' TOML key: an entry is a table of the `[[key]]` array
        const char* key;
    };
}
