qt_add_library(ssugui STATIC
    AppSettings.cpp AppSettings.h
    ChoiceController.cpp ChoiceController.h
    GamePanel.cpp GamePanel.h
    GamesModel.cpp GamesModel.h
    GamesTab.cpp GamesTab.h
    LogModel.cpp LogModel.h
    LibraryController.cpp LibraryController.h
    LogTab.cpp LogTab.h
    MainWindow.cpp MainWindow.h
    ScanController.cpp ScanController.h
    SelectorRows.h
    SettingsTab.cpp SettingsTab.h
    UpgradeController.cpp UpgradeController.h
    VersionSelector.cpp VersionSelector.h
)
target_include_directories(ssugui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ssugui PUBLIC ssucore Qt6::Widgets KF6::ColorScheme KF6::WidgetsAddons)

qt_add_executable(ssu main.cpp)
target_compile_definitions(ssu PRIVATE SSU_VERSION="${PROJECT_VERSION}")
target_link_libraries(ssu PRIVATE ssugui)
