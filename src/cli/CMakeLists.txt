find_package(Qt6 REQUIRED COMPONENTS Concurrent)
qt_add_executable(ssu-scan main.cpp)
target_link_libraries(ssu-scan PRIVATE ssucore Qt6::Concurrent)
