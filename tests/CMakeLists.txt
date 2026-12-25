# The mod's unit tests, run with ctest, in two executables built of the framework's test pieces
# (external/FO4-CommonFramework/docs/mod-tests.md):
# - The files of this folder test sources under src/ that are plain std: each is compiled here by itself, with no
#   PCH, F4SE or CommonLibF4. Keep pure logic in such files, so it is tested this way.
# - The files of linked/ test code that needs the framework and CommonLibF4, and not the game to run.
# Test files sit in a folder per src/ area, and the mod's name and the folder start each test's CTest name
# ("CheatsToolsFO4VR: linked: Config: ..."), so they are a tree of their own beside the framework's, if those are built too.
# A test file is named *Tests.cpp, and its name is unique across the folders.

if(NOT TARGET F4CF::test_main)
  message(FATAL_ERROR ">> Catch2 not found for the unit tests. Add \"catch2\" to vcpkg.json, or configure with -DMOD_BUILD_TESTS=OFF.")
endif()

add_executable(${PROJECT_NAME}_tests
  actions/ActionRegistryTests.cpp
  actions/SessionTrackerTests.cpp
  actions/SwitchesTests.cpp
  actions/ValuesTests.cpp
  areas/LoadOrderIndexTests.cpp
  areas/StackRulesTests.cpp
  actors/NpcIndexTests.cpp
  actors/SpawnRegistryTests.cpp
  actors/SpawningTests.cpp
  console/CommandHistoryTests.cpp
  console/CommandLineTests.cpp
  console/CommandTableTests.cpp
  console/ConsoleCommandsTests.cpp
  console/FormIndexTests.cpp
  debugviews/BonesTests.cpp
  debugviews/CollisionKindsTests.cpp
  debugviews/HitLogTests.cpp
  debugviews/ReferenceSelectionTests.cpp
  events/EventLogTests.cpp
  favorites/FavoritesStoreTests.cpp
  favorites/FavoritesTests.cpp
  files/ModFilesTests.cpp
  items/ItemEditsTests.cpp
  items/ItemPartsTests.cpp
  items/ItemIndexTests.cpp
  items/ItemRulesTests.cpp
  items/KeepRuleTests.cpp
  items/ModIndexTests.cpp
  items/PowerArmorSetsTests.cpp
  lists/LeveledIndexTests.cpp
  navigation/BookmarksTests.cpp
  navigation/CellIndexTests.cpp
  navigation/MarkerListTests.cpp
  navigation/PluginCellsTests.cpp
  player/HookCheatsTests.cpp
  player/PerkChartTests.cpp
  player/RelationTests.cpp
  player/WeaponCheatsTests.cpp
  pointing/PointingTests.cpp
  world/ClearAreaTests.cpp
  world/SurvivalRulesTests.cpp
  records/RecordIndexTests.cpp
  search/SearchTests.cpp
  settings/SettingsTests.cpp
  changes/ChangesTests.cpp
  effects/ActiveEffectsTests.cpp
  session/CheckpointsTests.cpp
  session/SnapshotTests.cpp
  target/InspectionTests.cpp
  times/SavedTimeTests.cpp
  target/NearbyListTests.cpp
  ui/FavoriteStarsTests.cpp
  ui/NavigationTests.cpp
  ui/SectionedListTests.cpp
  world/ObjectIndexTests.cpp
  world/QuestIndexTests.cpp
  world/WeatherListTests.cpp
  # the plain-std sources under test, as ${SOURCE_DIR}/<area>/<file>.cpp
  ${SOURCE_DIR}/actions/ActionRegistry.cpp
  ${SOURCE_DIR}/actions/SessionTracker.cpp
  ${SOURCE_DIR}/actions/Switches.cpp
  ${SOURCE_DIR}/actions/Values.cpp
  ${SOURCE_DIR}/actors/NpcIndex.cpp
  ${SOURCE_DIR}/actors/SpawnRegistry.cpp
  ${SOURCE_DIR}/actors/Spawning.cpp
  ${SOURCE_DIR}/areas/developer/console/CommandHistory.cpp
  ${SOURCE_DIR}/areas/developer/console/CommandLine.cpp
  ${SOURCE_DIR}/areas/developer/console/CommandTable.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleCommands.cpp
  ${SOURCE_DIR}/areas/developer/console/FormIndex.cpp
  ${SOURCE_DIR}/areas/items/StackRules.cpp
  ${SOURCE_DIR}/debugviews/Bones.cpp
  ${SOURCE_DIR}/debugviews/CollisionKinds.cpp
  ${SOURCE_DIR}/debugviews/HitLog.cpp
  ${SOURCE_DIR}/debugviews/ReferenceSelection.cpp
  ${SOURCE_DIR}/events/EventLog.cpp
  ${SOURCE_DIR}/favorites/Favorites.cpp
  ${SOURCE_DIR}/favorites/FavoritesStore.cpp
  ${SOURCE_DIR}/files/ModFiles.cpp
  ${SOURCE_DIR}/items/ItemEdits.cpp
  ${SOURCE_DIR}/items/ItemParts.cpp
  ${SOURCE_DIR}/items/ItemIndex.cpp
  ${SOURCE_DIR}/items/ItemRules.cpp
  ${SOURCE_DIR}/items/KeepRule.cpp
  ${SOURCE_DIR}/items/ModIndex.cpp
  ${SOURCE_DIR}/items/PowerArmorSets.cpp
  ${SOURCE_DIR}/lists/LeveledIndex.cpp
  ${SOURCE_DIR}/navigation/Bookmarks.cpp
  ${SOURCE_DIR}/navigation/CellIndex.cpp
  ${SOURCE_DIR}/navigation/MarkerList.cpp
  ${SOURCE_DIR}/navigation/PluginCells.cpp
  ${SOURCE_DIR}/player/HookCheats.cpp
  ${SOURCE_DIR}/player/PerkChart.cpp
  ${SOURCE_DIR}/player/WeaponCheats.cpp
  ${SOURCE_DIR}/pointing/Pointing.cpp
  ${SOURCE_DIR}/records/RecordIndex.cpp
  ${SOURCE_DIR}/search/Search.cpp
  ${SOURCE_DIR}/changes/Changes.cpp
  ${SOURCE_DIR}/effects/ActiveEffects.cpp
  ${SOURCE_DIR}/session/Checkpoints.cpp
  ${SOURCE_DIR}/session/Snapshot.cpp
  ${SOURCE_DIR}/settings/SettingIndex.cpp
  ${SOURCE_DIR}/settings/SettingValues.cpp
  ${SOURCE_DIR}/target/Inspection.cpp
  ${SOURCE_DIR}/target/NearbyList.cpp
  ${SOURCE_DIR}/times/SavedTime.cpp
  ${SOURCE_DIR}/ui/FavoriteStars.cpp
  ${SOURCE_DIR}/ui/Navigation.cpp
  ${SOURCE_DIR}/ui/SectionedList.cpp
  ${SOURCE_DIR}/world/ClearArea.cpp
  ${SOURCE_DIR}/world/ObjectIndex.cpp
  ${SOURCE_DIR}/world/QuestIndex.cpp
  ${SOURCE_DIR}/world/WeatherList.cpp
  # the framework's plain-std sources they build on
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/imgui/controls/TextSearch.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/common/LineBreaks.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/game/HeldSettings.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/game/PowerArmorSlots.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/game/SaveHolds.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/game/SaveNames.cpp
)

# No link-time optimization, which the framework's test pieces are not compiled for
set_target_properties(${PROJECT_NAME}_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
target_compile_features(${PROJECT_NAME}_tests PRIVATE cxx_std_23)
target_include_directories(${PROJECT_NAME}_tests PRIVATE ${SOURCE_DIR} ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src)
target_compile_options(${PROJECT_NAME}_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_tests PRIVATE F4CF::test_main ZLIB::ZLIB)

f4cf_discover_tests_by_folder(${PROJECT_NAME}_tests PREFIX ${PROJECT_NAME})


# >>> The tests of linked/, linked with the framework and CommonLibF4. There is no game in the process:
# F4CF::test_no_game sets REL::NO_GAME, so a game address resolves into a range that cannot be used, and a test
# that calls the game fails with an access violation.
# Every test file under linked/ and every source of the mod, as the DLL globs them, so a new one needs no line here.
# Left out is the game side no test reaches: the mod class with the F4SE exports, the panel in the game, and the shipped
# lists' buttons in Mods Config.
file(GLOB_RECURSE linked_tests RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS "linked/*Tests.cpp")
file(GLOB_RECURSE linked_sources CONFIGURE_DEPENDS "${SOURCE_DIR}/*.cpp")
list(REMOVE_ITEM linked_sources
  ${SOURCE_DIR}/CheatsToolsFO4.cpp
  ${SOURCE_DIR}/game/GamePanel.cpp
  ${SOURCE_DIR}/game/ShippedLists.cpp
)
add_executable(${PROJECT_NAME}_linked_tests
  ${linked_tests}
  ${linked_sources}
  # the mod's embedded resources, which the tests read from the executable as the mod does from its DLL
  ${BUILD_DIR}/resources.rc
)

# The texts of data/strings/ written on each build as the game reads them, <PROJECT_NAME>_<language>.txt with the
# framework's English, by the framework's script that writes them into the game (strings/TestTexts.h)
set(TEST_STRINGS_DIR "${CMAKE_CURRENT_BINARY_DIR}/strings")
add_custom_target(${PROJECT_NAME}_test_strings
  COMMAND ${CMAKE_COMMAND}
          "-DMOD_ENGLISH=${ROOT_DIR}/data/strings/CheatsToolsFO4_en.txt"
          "-DOUTPUT_DIR=${TEST_STRINGS_DIR}"
          "-DNAME=${PROJECT_NAME}"
          -P "${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/cmake/strings.cmake"
  COMMENT "Writing the texts for the tests"
  VERBATIM
)
add_dependencies(${PROJECT_NAME}_linked_tests ${PROJECT_NAME}_test_strings)

set_target_properties(${PROJECT_NAME}_linked_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
target_compile_definitions(${PROJECT_NAME}_linked_tests PRIVATE
  _UNICODE
  # where the render tests save their images (ui/TestRender.h)
  CHEATS_TOOLS_TEST_OUTPUT_DIR="${CMAKE_CURRENT_BINARY_DIR}/render"
  # the texts as the game reads them (strings/TestTexts.h)
  CHEATS_TOOLS_TEST_STRINGS_DIR="${TEST_STRINGS_DIR}"
  # the English file and its translations, and the sources and the config spec whose keys the texts test checks
  CHEATS_TOOLS_STRINGS_EN="${ROOT_DIR}/data/strings/CheatsToolsFO4_en.txt"
  CHEATS_TOOLS_SOURCE_DIR="${SOURCE_DIR}"
  CHEATS_TOOLS_SPEC_DIR="${ROOT_DIR}/data/mod/ModsConfigFO4/Config"
)
target_include_directories(${PROJECT_NAME}_linked_tests PRIVATE ${BUILD_DIR}/include ${SOURCE_DIR})
target_precompile_headers(${PROJECT_NAME}_linked_tests PRIVATE ${SOURCE_DIR}/PCH.h)
target_compile_options(${PROJECT_NAME}_linked_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE F4CF::framework F4CF::test_main F4CF::test_no_game F4CF::test_imgui F4CF::test_texts ZLIB::ZLIB delayimp)

# VR: openvr_api.dll is in the game's folder and not here, and the executable would not start without it. So it is
# loaded on its first call, which no test makes. Release drops the unused import whole, hence the ignored warning.
if(NOT F4CF_RUNTIME STREQUAL "FLAT")
  target_link_options(${PROJECT_NAME}_linked_tests PRIVATE /DELAYLOAD:openvr_api.dll /IGNORE:4199)
endif()

f4cf_discover_tests_by_folder(${PROJECT_NAME}_linked_tests PREFIX ${PROJECT_NAME})
