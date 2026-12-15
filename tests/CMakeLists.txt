cmake_minimum_required(VERSION 3.22)
project(IceAdventureRulesTests LANGUAGES CXX)
include(../cmake/HouseCatalog.cmake)
enable_testing()
set(project_root "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(source "${project_root}/Classes")

add_library(puzzle_rules STATIC
    "${source}/Puzzle.cpp" "${source}/LevelRules.cpp" "${source}/OriginalBoard.cpp"
    "${source}/RoomDesign.cpp" "${source}/Rewards.cpp" "${source}/OriginalLevel.cpp" "${source}/Campaign.cpp")
target_include_directories(puzzle_rules PUBLIC "${source}" "${HOUSE_INCLUDE_DIR}" PRIVATE "${project_root}/engine/external")
# Compile the shared game sources in Android's C++11 mode, even on newer hosts.
set_target_properties(puzzle_rules PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_features(puzzle_rules INTERFACE cxx_std_14)

foreach(test_name IN ITEMS puzzle_test original_test rewards_test)
    add_executable(${test_name} "${test_name}.cpp")
    target_link_libraries(${test_name} PRIVATE puzzle_rules)
    if(MSVC)
        target_compile_options(${test_name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_name} PRIVATE -UNDEBUG)
    endif()
endforeach()
add_test(NAME custom_campaign COMMAND puzzle_test Resources/campaign.json)
add_test(NAME original_campaign COMMAND original_test)
add_test(NAME map_rewards COMMAND rewards_test)
set_tests_properties(custom_campaign original_campaign map_rewards PROPERTIES WORKING_DIRECTORY "${project_root}")

add_executable(index_original "../tools/index_original.cpp")
target_link_libraries(index_original PRIVATE puzzle_rules)

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME house_layout COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/house_layout_test.py")
endif()

# Optional authoring utility. The game itself consumes the baked textures.
add_executable(export_house EXCLUDE_FROM_ALL "../tools/house/export_layout.cpp")
target_link_libraries(export_house PRIVATE puzzle_rules)
