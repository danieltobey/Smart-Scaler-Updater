qt_add_library(ssucore STATIC
    Authenticode.cpp Authenticode.h
    Catalogue.cpp Catalogue.h
    Discovery.cpp Discovery.h
    DiscoveryWatcher.cpp DiscoveryWatcher.h
    AntiCheat.cpp AntiCheat.h
    Game.cpp Game.h
    GameUpgrader.cpp GameUpgrader.h
    Gpus.cpp Gpus.h
    LaunchOptions.cpp LaunchOptions.h
    SteamRunning.cpp SteamRunning.h
    GameChoices.cpp GameChoices.h
    KeyValues.cpp KeyValues.h
    LauncherReader.cpp LauncherReader.h
    LibraryScanner.cpp LibraryScanner.h
    LibrarySources.cpp LibrarySources.h
    LibraryStore.cpp LibraryStore.h
    LibraryRecords.cpp LibraryRecords.h
    ChoiceApplier.cpp ChoiceApplier.h
    GameWriter.cpp GameWriter.h
    Originals.cpp Originals.h
    Log.cpp Log.h
    OtherReaders.cpp OtherReaders.h
    PeVersion.cpp PeVersion.h
    PortalPaths.cpp PortalPaths.h
    Scan.cpp Scan.h
    SteamReader.cpp SteamReader.h
    VendorVersions.cpp VendorVersions.h
    Version.cpp Version.h
)
qt_add_resources(ssucore catalogue
    PREFIX /ssu
    BASE ${PROJECT_SOURCE_DIR}/data
    FILES ${PROJECT_SOURCE_DIR}/data/catalogue.json ${PROJECT_SOURCE_DIR}/data/authenticode-roots.pem
          ${PROJECT_SOURCE_DIR}/data/anticheat.json
)
target_include_directories(ssucore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ssucore PUBLIC Qt6::Core Qt6::DBus Qt6::Network Qt6::Sql Qt6::Concurrent PRIVATE OpenSSL::Crypto)
