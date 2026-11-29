cmake_minimum_required(VERSION 3.22)

project(BattleSync VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Qt6 6.2 REQUIRED COMPONENTS Core Gui Widgets Test)
qt_standard_project_setup()

set(QRC_FILE resources/resources.qrc)

set(CORE_SOURCES
    src/core/GameConfiguration.cpp
    src/core/Types.cpp
    src/core/GameEvent.cpp
    src/synchronization/SynchronizationManager.cpp
    src/synchronization/SharedResources.cpp
    src/messaging/EventDispatcher.cpp
    src/monitoring/ThreadMonitor.cpp
    src/monitoring/StatisticsManager.cpp
    src/combat/DamageCalculator.cpp
    src/combat/BattleContext.cpp
    src/combat/Boss.cpp
    src/characters/Character.cpp
    src/characters/HeroClasses.cpp
    src/inventory/Inventory.cpp
    src/simulation/GameSession.cpp
    src/simulation/SimulationController.cpp
    src/persistence/CsvRepository.cpp
    src/laboratory/ExperimentRunner.cpp
)

add_library(battlesync_core STATIC ${CORE_SOURCES} ${QRC_FILE})
target_include_directories(battlesync_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core
    ${CMAKE_CURRENT_SOURCE_DIR}/src/characters
    ${CMAKE_CURRENT_SOURCE_DIR}/src/combat
    ${CMAKE_CURRENT_SOURCE_DIR}/src/inventory
    ${CMAKE_CURRENT_SOURCE_DIR}/src/synchronization
    ${CMAKE_CURRENT_SOURCE_DIR}/src/simulation
    ${CMAKE_CURRENT_SOURCE_DIR}/src/messaging
    ${CMAKE_CURRENT_SOURCE_DIR}/src/monitoring
    ${CMAKE_CURRENT_SOURCE_DIR}/src/persistence
    ${CMAKE_CURRENT_SOURCE_DIR}/src/laboratory
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/theme
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui/components
)
target_link_libraries(battlesync_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
target_compile_definitions(battlesync_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)

set(UI_WIDGET_SOURCES
    src/ui/theme/Theme.cpp
    src/ui/components/GameWidgets.cpp
    src/ui/components/ArenaView.cpp
    src/ui/components/MechanismStage.cpp
    src/ui/MainWindow.cpp
    src/ui/MenuWidget.cpp
    src/ui/SetupWidget.cpp
    src/ui/BattleWidget.cpp
    src/ui/GameScene.cpp
    src/ui/CharacterSprite.cpp
    src/ui/LaboratoryWidget.cpp
    src/ui/HistoryWidget.cpp
    src/ui/SettingsWidget.cpp
    src/ui/ResultsWidget.cpp
    src/ui/CreditsWidget.cpp
    src/laboratory/ExperimentWorker.cpp
)

qt_add_executable(BattleSync WIN32 src/main.cpp ${UI_WIDGET_SOURCES})
target_link_libraries(BattleSync PRIVATE battlesync_core Qt6::Widgets)
set_target_properties(BattleSync PROPERTIES
    WIN32_EXECUTABLE TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

qt_add_executable(BattleSyncScreenshots tools/screenshots.cpp ${UI_WIDGET_SOURCES})
target_link_libraries(BattleSyncScreenshots PRIVATE battlesync_core Qt6::Widgets)
set_target_properties(BattleSyncScreenshots PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

enable_testing()
add_executable(battlesync_tests tests/test_battlesync.cpp)
target_link_libraries(battlesync_tests PRIVATE battlesync_core Qt6::Test)
add_test(NAME BattleSyncTests COMMAND battlesync_tests)
set_tests_properties(BattleSyncTests PROPERTIES TIMEOUT 300)
