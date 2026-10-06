qt_add_library(ssucore STATIC
    Catalogue.cpp Catalogue.h
    Discovery.cpp Discovery.h
    DiscoveryWatcher.cpp DiscoveryWatcher.h
    Game.cpp Game.h
    KeyValues.cpp KeyValues.h
    LauncherReader.cpp LauncherReader.h
    LibraryScanner.cpp LibraryScanner.h
    LibraryStore.cpp LibraryStore.h
    Log.cpp Log.h
    OtherReaders.cpp OtherReaders.h
    PeVersion.cpp PeVersion.h
    Scan.cpp Scan.h
    SteamReader.cpp SteamReader.h
    Version.cpp Version.h
)
qt_add_resources(ssucore catalogue
    PREFIX /ssu
    BASE ${PROJECT_SOURCE_DIR}/data
    FILES ${PROJECT_SOURCE_DIR}/data/catalogue.json
)
target_include_directories(ssucore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ssucore PUBLIC Qt6::Core Qt6::Sql Qt6::Concurrent)
