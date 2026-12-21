cmake_minimum_required(VERSION 3.22)
project(TournamentDesk VERSION 2.0 LANGUAGES CXX)

include(CTest)
include(FetchContent)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

option(TOURNAMENT_FETCH_SQLITE "Download SQLite if it is not installed" ${WIN32})
option(BUILD_MANAGER "Build the Qt Widgets desktop application" ON)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

if(NOT WIN32 OR NOT TOURNAMENT_FETCH_SQLITE)
    find_package(SQLite3 3.37 QUIET)
endif()
if(TARGET SQLite3::SQLite3 AND SQLite3_FOUND)
    set(tournament_sqlite SQLite3::SQLite3)
elseif(TARGET SQLite::SQLite3 AND SQLite3_FOUND)
    set(tournament_sqlite SQLite::SQLite3)
elseif(TOURNAMENT_FETCH_SQLITE)
    enable_language(C)
    FetchContent_Declare(sqlite_amalgamation
        URL https://www.sqlite.org/2025/sqlite-amalgamation-3500400.zip
        URL_HASH SHA256=1d3049dd0f830a025a53105fc79fd2ab9431aea99e137809d064d8ee8356b032)
    FetchContent_MakeAvailable(sqlite_amalgamation)
    add_library(tournament_sqlite STATIC "${sqlite_amalgamation_SOURCE_DIR}/sqlite3.c")
    target_include_directories(tournament_sqlite PUBLIC "${sqlite_amalgamation_SOURCE_DIR}")
    if(UNIX)
        find_package(Threads REQUIRED)
        target_link_libraries(tournament_sqlite PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
    endif()
    set(tournament_sqlite tournament_sqlite)
else()
    message(FATAL_ERROR "Install SQLite 3.37+ or use -DTOURNAMENT_FETCH_SQLITE=ON")
endif()

function(tournament_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/W4;/utf-8;/permissive->")
    else()
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Wall;-Wextra;-Wpedantic>")
    endif()
endfunction()

add_library(tournament_core STATIC source/tournament.cpp)
target_include_directories(tournament_core PUBLIC include)
tournament_warnings(tournament_core)

add_library(tournament_store STATIC source/storage.cpp)
target_link_libraries(tournament_store PUBLIC tournament_core PRIVATE ${tournament_sqlite})
tournament_warnings(tournament_store)

add_executable(tournament_demo source/console_main.cpp)
target_link_libraries(tournament_demo PRIVATE tournament_store)
tournament_warnings(tournament_demo)

if(BUILD_MANAGER)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
    add_library(tournament_widgets STATIC source/window.cpp)
    target_link_libraries(tournament_widgets PUBLIC tournament_store Qt6::Widgets)
    tournament_warnings(tournament_widgets)

    add_executable(tournament WIN32 source/main.cpp)
    target_link_libraries(tournament PRIVATE tournament_widgets)
    tournament_warnings(tournament)

    if(WIN32)
        # Keep the application and its runtime separate from the test executables.
        set_target_properties(tournament PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app")
        set(qt_bin "$<TARGET_FILE_DIR:Qt6::qmake>")
        if(MINGW)
            set(deploy_runtime --compiler-runtime)
        else()
            set(deploy_runtime --no-compiler-runtime)
        endif()
        add_custom_command(TARGET tournament POST_BUILD
            COMMAND "${qt_bin}/windeployqt.exe" --no-translations ${deploy_runtime}
                    "$<TARGET_FILE:tournament>"
            VERBATIM)
        install(DIRECTORY "$<TARGET_FILE_DIR:tournament>/" DESTINATION "."
            PATTERN "*.pdb" EXCLUDE
            PATTERN "*.ilk" EXCLUDE)
    endif()
endif()

if(BUILD_TESTING)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)
    FetchContent_MakeAvailable(googletest)

    add_executable(tournament_tests tests/tournament_tests.cpp)
    target_link_libraries(tournament_tests PRIVATE tournament_store ${tournament_sqlite} GTest::gtest_main)
    tournament_warnings(tournament_tests)

    include(GoogleTest)
    gtest_discover_tests(tournament_tests DISCOVERY_MODE PRE_TEST PROPERTIES TIMEOUT 30)

    if(BUILD_MANAGER)
        add_executable(tournament_ui_tests tests/ui_tests.cpp)
        target_link_libraries(tournament_ui_tests PRIVATE tournament_widgets)
        tournament_warnings(tournament_ui_tests)
        add_test(NAME tournament.widgets COMMAND tournament_ui_tests -platform offscreen)
        set_tests_properties(tournament.widgets PROPERTIES TIMEOUT 30)
        if(WIN32)
            set_tests_properties(tournament.widgets PROPERTIES ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:${qt_bin};QT_QPA_PLATFORM_PLUGIN_PATH=set:$<TARGET_FILE_DIR:Qt6::qmake>/../plugins/platforms")
        endif()
    endif()
endif()
