// The tool palette.
//
// Costs and footprints duplicate the gCostOf and gToolSize tables in
// engine/src/tool.cpp, which are static there and so cannot be read from
// outside.  If the engine's prices change, these have to change with them -
// the engine remains the authority, and a mismatch only makes the palette lie
// about the price, never the charge.
//
// iconTile is the top-left tile of the artwork drawn on the button; because
// Micropolis numbers a zone's tiles consecutively in row-major order, drawing
// iconSpan x iconSpan tiles from there gives the whole building.  A negative
// iconTile means the tool has no artwork and the button draws a glyph.
//
// Note LHRAIL and LHPOWER rather than HRAIL and HPOWER: the unprefixed tiles
// are the versions that cross water, and they are drawn on a blue ground.

#ifndef MICROPOLIS_WASM_TOOLS_TABLE_H
#define MICROPOLIS_WASM_TOOLS_TABLE_H

#include "micropolis.h"
#include "tool.h"

struct ToolEntry {
    EditingTool tool;
    const char *name;
    int cost;
    int span;       ///< Footprint in tiles, per side.
    int iconTile;
    int iconSpan;
    char shortcut;  ///< Lower-case key that selects this tool.
};

inline constexpr ToolEntry kTools[] = {
    {TOOL_BULLDOZER,     "Bulldozer",      1, 1, RUBBLE,       1, 'b'},
    {TOOL_ROAD,          "Road",          10, 1, ROADS,        1, 'r'},
    {TOOL_RAILROAD,      "Rail",          20, 1, LHRAIL,       1, 't'},
    {TOOL_WIRE,          "Power Line",     5, 1, LHPOWER,      1, 'p'},
    {TOOL_PARK,          "Park",          10, 1, WOODS2,       1, 'k'},
    {TOOL_RESIDENTIAL,   "Residential",  100, 3, RESBASE,      3, '1'},
    {TOOL_COMMERCIAL,    "Commercial",   100, 3, COMBASE,      3, '2'},
    {TOOL_INDUSTRIAL,    "Industrial",   100, 3, INDBASE,      3, '3'},
    {TOOL_POLICESTATION, "Police Dept",  500, 3, POLICESTBASE, 3, 'o'},
    {TOOL_FIRESTATION,   "Fire Dept",    500, 3, FIRESTBASE,   3, 'f'},
    {TOOL_STADIUM,       "Stadium",     5000, 4, STADIUMBASE,  4, 's'},
    {TOOL_SEAPORT,       "Sea Port",    3000, 4, PORTBASE,     4, 'h'},
    {TOOL_COALPOWER,     "Coal Power",  3000, 4, COALBASE,     4, 'c'},
    {TOOL_NUCLEARPOWER,  "Nuclear",     5000, 4, NUCLEARBASE,  4, 'n'},
    {TOOL_AIRPORT,       "Airport",    10000, 6, AIRPORTBASE,  6, 'a'},
    {TOOL_QUERY,         "Query",          0, 1, -1,           1, 'q'},
};

inline constexpr int kToolCount = int(sizeof(kTools) / sizeof(kTools[0]));

#endif  // MICROPOLIS_WASM_TOOLS_TABLE_H
