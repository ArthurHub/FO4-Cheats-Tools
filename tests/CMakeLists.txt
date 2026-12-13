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
  actions/CheatHoldsTests.cpp
  actions/HeldSettingsTests.cpp
  actions/SessionTrackerTests.cpp
  actors/NpcIndexTests.cpp
  actors/SpawnRegistryTests.cpp
  actors/SpawningTests.cpp
  console/CommandHistoryTests.cpp
  console/ConsoleCommandsTests.cpp
  debugviews/HitLogTests.cpp
  debugviews/ReferenceSelectionTests.cpp
  developer/SaveNamesTests.cpp
  favorites/FavoritesTests.cpp
  files/ModFilesTests.cpp
  items/ItemPartsTests.cpp
  items/GameTextTests.cpp
  items/ItemIndexTests.cpp
  items/KeepRuleTests.cpp
  items/ModIndexTests.cpp
  items/PowerArmorSetsTests.cpp
  navigation/BookmarksTests.cpp
  navigation/MarkerListTests.cpp
  player/HookCheatsTests.cpp
  player/PerkChartTests.cpp
  player/RelationTests.cpp
  player/WeaponCheatsTests.cpp
  world/SurvivalRulesTests.cpp
  search/SearchTests.cpp
  session/CheckpointsTests.cpp
  ui/FavoriteStarsTests.cpp
  ui/NavigationTests.cpp
  ui/SectionedListTests.cpp
  world/GameDateTests.cpp
  world/QuestIndexTests.cpp
  world/WeatherListTests.cpp
  # the plain-std sources under test, as ${SOURCE_DIR}/<area>/<file>.cpp
  ${SOURCE_DIR}/actions/ActionRegistry.cpp
  ${SOURCE_DIR}/actions/CheatHolds.cpp
  ${SOURCE_DIR}/actions/HeldSettings.cpp
  ${SOURCE_DIR}/actions/SessionTracker.cpp
  ${SOURCE_DIR}/actors/NpcIndex.cpp
  ${SOURCE_DIR}/actors/SpawnRegistry.cpp
  ${SOURCE_DIR}/actors/Spawning.cpp
  ${SOURCE_DIR}/areas/developer/console/CommandHistory.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleCommands.cpp
  ${SOURCE_DIR}/areas/developer/SaveNames.cpp
  ${SOURCE_DIR}/debugviews/HitLog.cpp
  ${SOURCE_DIR}/debugviews/ReferenceSelection.cpp
  ${SOURCE_DIR}/favorites/Favorites.cpp
  ${SOURCE_DIR}/files/ModFiles.cpp
  ${SOURCE_DIR}/items/ItemParts.cpp
  ${SOURCE_DIR}/items/GameText.cpp
  ${SOURCE_DIR}/items/ItemIndex.cpp
  ${SOURCE_DIR}/items/KeepRule.cpp
  ${SOURCE_DIR}/items/ModIndex.cpp
  ${SOURCE_DIR}/items/PowerArmorSets.cpp
  ${SOURCE_DIR}/navigation/Bookmarks.cpp
  ${SOURCE_DIR}/navigation/MarkerList.cpp
  ${SOURCE_DIR}/player/HookCheats.cpp
  ${SOURCE_DIR}/player/PerkChart.cpp
  ${SOURCE_DIR}/player/WeaponCheats.cpp
  ${SOURCE_DIR}/search/Search.cpp
  ${SOURCE_DIR}/session/Checkpoints.cpp
  ${SOURCE_DIR}/ui/FavoriteStars.cpp
  ${SOURCE_DIR}/ui/Navigation.cpp
  ${SOURCE_DIR}/ui/SectionedList.cpp
  ${SOURCE_DIR}/world/GameDate.cpp
  ${SOURCE_DIR}/world/QuestIndex.cpp
  ${SOURCE_DIR}/world/WeatherList.cpp
  # the framework's plain-std sources they build on
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/imgui/controls/TextSearch.cpp
  ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src/core/common/LineBreaks.cpp
)

# No link-time optimization, which the framework's test pieces are not compiled for
set_target_properties(${PROJECT_NAME}_tests PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)
target_compile_features(${PROJECT_NAME}_tests PRIVATE cxx_std_23)
target_include_directories(${PROJECT_NAME}_tests PRIVATE ${SOURCE_DIR} ${F4VR_COMMON_FRAMEWORK_PATH_SELECTED}/src)
target_compile_options(${PROJECT_NAME}_tests PRIVATE /utf-8 /permissive- /W4 /external:anglebrackets /external:W0)
target_link_libraries(${PROJECT_NAME}_tests PRIVATE F4CF::test_main)

f4cf_discover_tests_by_folder(${PROJECT_NAME}_tests PREFIX ${PROJECT_NAME})


# >>> The tests of linked/, linked with the framework and CommonLibF4. There is no game in the process:
# F4CF::test_no_game sets REL::NO_GAME, so a game address resolves into a range that cannot be used, and a test
# that calls the game fails with an access violation.
add_executable(${PROJECT_NAME}_linked_tests
  linked/ConfigTests.cpp
  linked/areas/AreasTests.cpp
  linked/areas/BookmarksFileTests.cpp
  linked/areas/CheckpointsViewTests.cpp
  linked/areas/SavesViewTests.cpp
  linked/areas/CommonNpcsTests.cpp
  linked/areas/CompanionsFileTests.cpp
  linked/areas/CompanionsViewTests.cpp
  linked/areas/VendorsFileTests.cpp
  linked/areas/VendorsViewTests.cpp
  linked/areas/FavoriteActionsTests.cpp
  linked/areas/FavoritesViewTests.cpp
  linked/areas/BookmarksViewTests.cpp
  linked/areas/BulkAddsViewTests.cpp
  linked/areas/ConsoleShortcutsTests.cpp
  linked/areas/ConsoleViewTests.cpp
  linked/areas/ItemBrowserViewTests.cpp
  linked/areas/ItemKitsTests.cpp
  linked/areas/ItemQueriesTests.cpp
  linked/areas/KitsViewTests.cpp
  linked/areas/MapMarkersViewTests.cpp
  linked/areas/ModQueriesTests.cpp
  linked/areas/ModsViewTests.cpp
  linked/areas/NpcSpawnViewTests.cpp
  linked/areas/PowerArmorViewTests.cpp
  linked/areas/TestCellsViewTests.cpp
  linked/areas/WeatherViewTests.cpp
  linked/areas/QuestPageViewTests.cpp
  linked/areas/QuestsViewTests.cpp
  linked/areas/PerksViewTests.cpp
  linked/areas/ReputationFileTests.cpp
  linked/areas/ReputationViewTests.cpp
  linked/favorites/FavoritesFileTests.cpp
  linked/files/ShippedListTests.cpp
  linked/files/TomlTests.cpp
  linked/session/CheckpointsFileTests.cpp
  linked/strings/ModTextsTests.cpp
  linked/strings/TextsFilesTests.cpp
  linked/tool/ActionJsonTests.cpp
  linked/tool/DevBenchToolTests.cpp
  linked/tool/QueryArgsTests.cpp
  linked/ui/PanelRenderTests.cpp
  linked/ui/ToolPanelTests.cpp
  # the mod's sources under test
  ${SOURCE_DIR}/Config.cpp
  ${SOURCE_DIR}/actions/ActionRegistry.cpp
  ${SOURCE_DIR}/actions/CheatHolds.cpp
  ${SOURCE_DIR}/actions/HeldSettings.cpp
  ${SOURCE_DIR}/actions/SessionTracker.cpp
  ${SOURCE_DIR}/actors/NpcIndex.cpp
  ${SOURCE_DIR}/actors/SpawnRegistry.cpp
  ${SOURCE_DIR}/actors/Spawning.cpp
  ${SOURCE_DIR}/areas/Areas.cpp
  ${SOURCE_DIR}/areas/GameForms.cpp
  ${SOURCE_DIR}/areas/actors/ActorActions.cpp
  ${SOURCE_DIR}/areas/actors/ActorsModule.cpp
  ${SOURCE_DIR}/areas/actors/CommonNpcs.cpp
  ${SOURCE_DIR}/areas/actors/CompanionActions.cpp
  ${SOURCE_DIR}/areas/actors/CompanionsFile.cpp
  ${SOURCE_DIR}/areas/actors/CompanionsView.cpp
  ${SOURCE_DIR}/areas/actors/VendorActions.cpp
  ${SOURCE_DIR}/areas/actors/VendorsFile.cpp
  ${SOURCE_DIR}/areas/actors/VendorsView.cpp
  ${SOURCE_DIR}/areas/actors/NpcSpawnView.cpp
  ${SOURCE_DIR}/areas/developer/CheckpointRows.cpp
  ${SOURCE_DIR}/areas/developer/CheckpointsView.cpp
  ${SOURCE_DIR}/areas/developer/debugviews/DamageView.cpp
  ${SOURCE_DIR}/areas/developer/debugviews/DebugViewsActions.cpp
  ${SOURCE_DIR}/areas/developer/debugviews/DebugViewsQueries.cpp
  ${SOURCE_DIR}/areas/developer/debugviews/HitReadout.cpp
  ${SOURCE_DIR}/areas/developer/debugviews/NearbyReferences.cpp
  ${SOURCE_DIR}/areas/developer/DeveloperModule.cpp
  ${SOURCE_DIR}/areas/developer/SaveNames.cpp
  ${SOURCE_DIR}/areas/developer/SavesView.cpp
  ${SOURCE_DIR}/areas/developer/SessionActions.cpp
  ${SOURCE_DIR}/areas/developer/console/CommandHistory.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleActions.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleCommands.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleShortcuts.cpp
  ${SOURCE_DIR}/areas/developer/console/ConsoleView.cpp
  ${SOURCE_DIR}/areas/developer/console/GameConsole.cpp
  ${SOURCE_DIR}/areas/favorites/FavoriteActions.cpp
  ${SOURCE_DIR}/areas/favorites/FavoritesModule.cpp
  ${SOURCE_DIR}/areas/favorites/FavoritesView.cpp
  ${SOURCE_DIR}/areas/items/BulkActions.cpp
  ${SOURCE_DIR}/areas/items/BulkAddsView.cpp
  ${SOURCE_DIR}/areas/items/Inventory.cpp
  ${SOURCE_DIR}/areas/items/ItemActions.cpp
  ${SOURCE_DIR}/areas/items/ItemBrowserView.cpp
  ${SOURCE_DIR}/areas/items/ItemKits.cpp
  ${SOURCE_DIR}/areas/items/ItemQueries.cpp
  ${SOURCE_DIR}/areas/items/ItemScan.cpp
  ${SOURCE_DIR}/areas/items/ItemsModule.cpp
  ${SOURCE_DIR}/areas/items/ModActions.cpp
  ${SOURCE_DIR}/areas/items/ModQueries.cpp
  ${SOURCE_DIR}/areas/items/ModScan.cpp
  ${SOURCE_DIR}/areas/items/PowerArmorActions.cpp
  ${SOURCE_DIR}/areas/items/PowerArmorQueries.cpp
  ${SOURCE_DIR}/areas/items/PowerArmorView.cpp
  ${SOURCE_DIR}/areas/items/KitsView.cpp
  ${SOURCE_DIR}/areas/items/ModsView.cpp
  ${SOURCE_DIR}/areas/items/RemoveAll.cpp
  ${SOURCE_DIR}/areas/navigation/BookmarksFile.cpp
  ${SOURCE_DIR}/areas/navigation/BookmarksView.cpp
  ${SOURCE_DIR}/areas/navigation/MapMarkersView.cpp
  ${SOURCE_DIR}/areas/navigation/NavigationActions.cpp
  ${SOURCE_DIR}/areas/navigation/NavigationModule.cpp
  ${SOURCE_DIR}/areas/navigation/TestCellsView.cpp
  ${SOURCE_DIR}/areas/player/PerkActions.cpp
  ${SOURCE_DIR}/areas/player/PerksView.cpp
  ${SOURCE_DIR}/areas/player/PlayerActions.cpp
  ${SOURCE_DIR}/areas/player/PlayerModule.cpp
  ${SOURCE_DIR}/areas/player/GameplayCheats.cpp
  ${SOURCE_DIR}/areas/player/PowerArmorCheats.cpp
  ${SOURCE_DIR}/areas/player/ReputationActions.cpp
  ${SOURCE_DIR}/areas/player/ReputationFile.cpp
  ${SOURCE_DIR}/areas/player/ReputationView.cpp
  ${SOURCE_DIR}/areas/player/WeaponActions.cpp
  ${SOURCE_DIR}/areas/world/DifficultyActions.cpp
  ${SOURCE_DIR}/areas/world/QuestActions.cpp
  ${SOURCE_DIR}/areas/world/SurvivalActions.cpp
  ${SOURCE_DIR}/areas/world/QuestPageView.cpp
  ${SOURCE_DIR}/areas/world/QuestQueries.cpp
  ${SOURCE_DIR}/areas/world/Quests.cpp
  ${SOURCE_DIR}/areas/world/QuestsView.cpp
  ${SOURCE_DIR}/areas/world/WeatherActions.cpp
  ${SOURCE_DIR}/areas/world/WeatherView.cpp
  ${SOURCE_DIR}/areas/world/WorldActions.cpp
  ${SOURCE_DIR}/areas/world/WorldModule.cpp
  ${SOURCE_DIR}/areas/world/Workshops.cpp
  ${SOURCE_DIR}/areas/world/WorkshopActions.cpp
  ${SOURCE_DIR}/areas/world/WorkshopsView.cpp
  ${SOURCE_DIR}/debugviews/HitLog.cpp
  ${SOURCE_DIR}/debugviews/ReferenceSelection.cpp
  ${SOURCE_DIR}/favorites/Favorites.cpp
  ${SOURCE_DIR}/favorites/FavoritesFile.cpp
  ${SOURCE_DIR}/files/ModFiles.cpp
  ${SOURCE_DIR}/files/ShippedList.cpp
  ${SOURCE_DIR}/game/EntryPointHook.cpp
  ${SOURCE_DIR}/game/GameSettings.cpp
  ${SOURCE_DIR}/items/ItemParts.cpp
  ${SOURCE_DIR}/items/GameText.cpp
  ${SOURCE_DIR}/items/ItemIndex.cpp
  ${SOURCE_DIR}/items/KeepRule.cpp
  ${SOURCE_DIR}/items/ModIndex.cpp
  ${SOURCE_DIR}/items/PowerArmorSets.cpp
  ${SOURCE_DIR}/navigation/Bookmarks.cpp
  ${SOURCE_DIR}/navigation/MarkerList.cpp
  ${SOURCE_DIR}/player/HookCheats.cpp
  ${SOURCE_DIR}/player/PerkChart.cpp
  ${SOURCE_DIR}/player/WeaponCheats.cpp
  ${SOURCE_DIR}/search/Search.cpp
  ${SOURCE_DIR}/session/Checkpoints.cpp
  ${SOURCE_DIR}/session/CheckpointsFile.cpp
  ${SOURCE_DIR}/strings/ModTexts.cpp
  ${SOURCE_DIR}/tool/ActionJson.cpp
  ${SOURCE_DIR}/tool/DevBenchTool.cpp
  ${SOURCE_DIR}/tool/QueryArgs.cpp
  ${SOURCE_DIR}/ui/ActionRows.cpp
  ${SOURCE_DIR}/ui/FavoriteStars.cpp
  ${SOURCE_DIR}/ui/HelpLine.cpp
  ${SOURCE_DIR}/ui/NameRow.cpp
  ${SOURCE_DIR}/ui/Navigation.cpp
  ${SOURCE_DIR}/ui/Rows.cpp
  ${SOURCE_DIR}/ui/SectionedList.cpp
  ${SOURCE_DIR}/ui/SectionedListPane.cpp
  ${SOURCE_DIR}/ui/ToolPanel.cpp
  ${SOURCE_DIR}/world/GameDate.cpp
  ${SOURCE_DIR}/world/QuestIndex.cpp
  ${SOURCE_DIR}/world/WeatherList.cpp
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
target_link_libraries(${PROJECT_NAME}_linked_tests PRIVATE F4CF::framework F4CF::test_main F4CF::test_no_game F4CF::test_imgui F4CF::test_texts delayimp)

# VR: openvr_api.dll is in the game's folder and not here, and the executable would not start without it. So it is
# loaded on its first call, which no test makes. Release drops the unused import whole, hence the ignored warning.
if(NOT F4CF_RUNTIME STREQUAL "FLAT")
  target_link_options(${PROJECT_NAME}_linked_tests PRIVATE /DELAYLOAD:openvr_api.dll /IGNORE:4199)
endif()

f4cf_discover_tests_by_folder(${PROJECT_NAME}_linked_tests PREFIX ${PROJECT_NAME})
