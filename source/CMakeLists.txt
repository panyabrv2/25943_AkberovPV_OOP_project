add_library(tournament_core STATIC
    tournament.cpp
    schedule.cpp
    standings.cpp
    scoring.cpp
    match.cpp
    text.cpp
    report.cpp)
target_include_directories(tournament_core PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(tournament_core PUBLIC cxx_std_17)
tournament_warnings(tournament_core)

add_library(tournament_store STATIC storage.cpp)
target_link_libraries(tournament_store PUBLIC tournament_core PRIVATE ${tournament_sqlite})
tournament_warnings(tournament_store)

add_executable(tournament_demo console_main.cpp)
target_link_libraries(tournament_demo PRIVATE tournament_store)
tournament_warnings(tournament_demo)

if(BUILD_MANAGER)
    find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
    add_library(tournament_widgets STATIC window.cpp)
    target_include_directories(tournament_widgets PUBLIC "${PROJECT_SOURCE_DIR}/include")
    target_link_libraries(tournament_widgets PUBLIC tournament_store Qt${QT_VERSION_MAJOR}::Widgets)
    tournament_warnings(tournament_widgets)
    add_executable(tournament WIN32 main.cpp)
    target_link_libraries(tournament PRIVATE tournament_widgets)
    tournament_warnings(tournament)
    if(MINGW)
        target_link_options(tournament PRIVATE -static-libgcc -static-libstdc++)
    endif()
endif()
