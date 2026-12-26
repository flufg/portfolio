cmake_minimum_required(VERSION 3.21)
project(LogInspector VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets)

add_library(inspector STATIC
    src/model/dataset.h
    src/model/tablemodel.h src/model/tablemodel.cpp
    src/worker/tasks.h src/worker/tasks.cpp
    src/worker/reader.h src/worker/reader.cpp
    src/worker/worker.h src/worker/worker.cpp
    src/ui/artwork.h src/ui/artwork.cpp
    src/ui/rowdelegate.h src/ui/rowdelegate.cpp
    src/ui/windowlayout.h src/ui/windowlayout.cpp
    src/ui/mainwindow.h src/ui/mainwindow.cpp
)
target_include_directories(inspector PUBLIC src)
target_link_libraries(inspector PUBLIC Qt6::Widgets)
if(MSVC)
    target_compile_options(inspector PUBLIC /utf-8)
    target_compile_options(inspector PRIVATE /W4)
else()
    target_compile_options(inspector PRIVATE -Wall -Wextra -Wpedantic)
endif()

qt_add_executable(LogInspector src/main.cpp)
set_target_properties(LogInspector PROPERTIES WIN32_EXECUTABLE TRUE)
target_link_libraries(LogInspector PRIVATE inspector)
qt_add_resources(LogInspector "theme" FILES styles.qss)
install(TARGETS LogInspector RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(inspector_tests tests/inspector_tests.cpp)
    target_link_libraries(inspector_tests PRIVATE inspector Qt6::Test)
    qt_add_resources(inspector_tests "test_theme" FILES styles.qss)
    add_test(NAME inspector_tests COMMAND inspector_tests)
    set_tests_properties(inspector_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
