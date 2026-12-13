add_executable(tournament_tests core_tests.cpp
    test_registration.cpp test_matches.cpp test_standings.cpp test_storage.cpp test_reports.cpp)
target_link_libraries(tournament_tests PRIVATE tournament_store ${tournament_sqlite})
tournament_warnings(tournament_tests)

foreach(scenario IN ITEMS
    roster.names roster.identity roster.limits roster.lock schedule.all_sizes
    match.score match.dates match.stages match.reset
    ranking.rules ranking.correction ranking.difference ranking.goals ranking.order
    storage.rollback storage.legacy storage.incomplete storage.foreign storage.maximum
    report.escape report.snapshot)
    add_test(NAME ${scenario} COMMAND tournament_tests ${scenario})
endforeach()

if(TOURNAMENT_GOOGLE_TEST)
    set(TOURNAMENT_GTEST_SOURCE "" CACHE PATH "Optional local GoogleTest source checkout")
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    if(TOURNAMENT_GTEST_SOURCE)
        add_subdirectory("${TOURNAMENT_GTEST_SOURCE}" "${CMAKE_BINARY_DIR}/googletest" EXCLUDE_FROM_ALL)
    else()
        find_package(GTest CONFIG QUIET)
        if(NOT TARGET GTest::gtest_main)
            FetchContent_Declare(googletest URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip)
            FetchContent_MakeAvailable(googletest)
        endif()
    endif()
    add_executable(tournament_gtest gtest.cpp)
    target_link_libraries(tournament_gtest PRIVATE tournament_core GTest::gtest_main)
    tournament_warnings(tournament_gtest)
    include(GoogleTest)
    gtest_discover_tests(tournament_gtest)
endif()

if(BUILD_MANAGER)
    add_executable(tournament_ui_tests ui_tests.cpp)
    target_link_libraries(tournament_ui_tests PRIVATE tournament_widgets)
    tournament_warnings(tournament_ui_tests)
    add_test(NAME tournament.widgets COMMAND tournament_ui_tests -platform offscreen)
    set_tests_properties(tournament.widgets PROPERTIES TIMEOUT 30)
endif()
