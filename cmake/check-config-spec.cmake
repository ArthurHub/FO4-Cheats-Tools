# Checks the one config spec as a game's Mods Config reads it, against the one config both games ship, with the
# framework's checker (external/F4VR-CommonFramework/tools/config-spec-check/). The spec's $ tokens are the panel's
# texts, which the release ships as Interface\Translations\<name>_en.txt (cmake/package.cmake), so the checker reads a
# Data tree staged as the release has it: data/mod and that file, under the game's name. Run from the repository's root,
# by pre-commit and the build workflow:
#
#   cmake -DGAME=vr -P cmake/check-config-spec.cmake        # or -DGAME=flat

if(GAME STREQUAL "vr")
  set(NAME "CheatsToolsFO4VR")
elseif(GAME STREQUAL "flat")
  set(NAME "CheatsToolsFO4")
else()
  message(FATAL_ERROR "GAME is vr or flat, not '${GAME}'")
endif()

get_filename_component(ROOT_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(FRAMEWORK_DIR "${ROOT_DIR}/external/F4VR-CommonFramework")
set(STAGE_DIR "${ROOT_DIR}/build/spec-check/${GAME}")

# staged from scratch, so a file removed from data/mod is not checked from an earlier run
file(REMOVE_RECURSE "${STAGE_DIR}")
file(MAKE_DIRECTORY "${STAGE_DIR}")
file(COPY "${ROOT_DIR}/data/mod/" DESTINATION "${STAGE_DIR}")
include("${FRAMEWORK_DIR}/cmake/strings.cmake")
f4cf_write_strings_template("${ROOT_DIR}/data/strings/CheatsToolsFO4_en.txt" "${STAGE_DIR}/Interface/Translations/${NAME}_en.txt")

execute_process(
  COMMAND "${FRAMEWORK_DIR}/tools/config-spec-check/ModsConfigSpecCheck.exe"
          "${STAGE_DIR}/ModsConfigFO4/Config/CheatsToolsFO4"
          --data "${STAGE_DIR}"
          --file "config=${ROOT_DIR}/data/config/CheatsToolsFO4.toml"
          --game "${GAME}"
  RESULT_VARIABLE CHECK_RESULT
)
if(NOT CHECK_RESULT EQUAL 0)
  message(FATAL_ERROR "The config spec does not pass the check (${GAME})")
endif()
