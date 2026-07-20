cmake_minimum_required(VERSION 3.16)

project(TransitNavigation VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

set(PROJECT_SOURCES
    main.cpp
    core/types.h
    core/routetypes.h
    core/graph.h
    core/graph.cpp
    core/minheap.h
    core/minheap.cpp
    core/dijkstra.h
    core/dijkstra.cpp
    core/routeguide.h
    core/routeguide.cpp
    algorithm/routeplanner.h
    algorithm/routeplanner.cpp
    data/networkdata.h
    data/networkdata.cpp
    ui/mainwindow.cpp
    ui/mainwindow.h
    ui/mainwindow.ui
    ui/routecardwidget.h
    ui/routecardwidget.cpp
    ui/routepointtypes.h
    ui/routepointlistwidget.h
    ui/routepointlistwidget.cpp
    ui/routepointrowwidget.h
    ui/routepointrowwidget.cpp
    ui/mapview.h
    ui/mapview.cpp
    ui/transitmaprenderer.h
    ui/transitmaprenderer.cpp
    ui/calibrationpointitem.h
    ui/calibrationpointitem.cpp
    ui/stationitem.h
    ui/stationitem.cpp
    ui/stationlabelitem.h
    ui/stationlabelitem.cpp
    ui/transfericonitem.h
    ui/transfericonitem.cpp
    ui/transferpathitem.h
    ui/transferpathitem.cpp
    assets/resources.qrc
)

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
    qt_add_executable(TransitNavigation
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
else()
    add_executable(TransitNavigation ${PROJECT_SOURCES})
endif()

target_link_libraries(TransitNavigation PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
target_include_directories(TransitNavigation PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ui)

if(MSVC)
    target_compile_options(TransitNavigation PRIVATE /utf-8)
endif()

set_target_properties(TransitNavigation PROPERTIES
    WIN32_EXECUTABLE TRUE
)

option(BUILD_NETWORKDATA_TEST "Build the non-routing NetworkData validation test" OFF)

if(BUILD_NETWORKDATA_TEST)
    add_executable(NetworkDataTest
        tests/networkdata_test.cpp
        core/types.h
        core/routetypes.h
        core/graph.h
        core/graph.cpp
        data/networkdata.h
        data/networkdata.cpp
        ui/transitmaprenderer.h
        ui/transitmaprenderer.cpp
        ui/mapview.h
        ui/mapview.cpp
        ui/calibrationpointitem.h
        ui/calibrationpointitem.cpp
        ui/stationitem.h
        ui/stationitem.cpp
        ui/stationlabelitem.h
        ui/stationlabelitem.cpp
        ui/transfericonitem.h
        ui/transfericonitem.cpp
        ui/transferpathitem.h
        ui/transferpathitem.cpp
        assets/resources.qrc
    )
    target_link_libraries(NetworkDataTest PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
    target_include_directories(NetworkDataTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ui)

    if(MSVC)
        target_compile_options(NetworkDataTest PRIVATE /utf-8)
    endif()

    add_executable(RoutePlannerTest
        tests/routeplanner_test.cpp
        core/types.h
        core/routetypes.h
        core/graph.h
        core/graph.cpp
        core/minheap.h
        core/minheap.cpp
        data/networkdata.h
        data/networkdata.cpp
        algorithm/routeplanner.h
        algorithm/routeplanner.cpp
        ui/mainwindow.h
        ui/mainwindow.cpp
        ui/mainwindow.ui
        ui/routecardwidget.h
        ui/routecardwidget.cpp
        ui/routepointtypes.h
        ui/routepointlistwidget.h
        ui/routepointlistwidget.cpp
        ui/routepointrowwidget.h
        ui/routepointrowwidget.cpp
        ui/mapview.h
        ui/mapview.cpp
        ui/transitmaprenderer.h
        ui/transitmaprenderer.cpp
        ui/calibrationpointitem.h
        ui/calibrationpointitem.cpp
        ui/stationitem.h
        ui/stationitem.cpp
        ui/stationlabelitem.h
        ui/stationlabelitem.cpp
        ui/transfericonitem.h
        ui/transfericonitem.cpp
        ui/transferpathitem.h
        ui/transferpathitem.cpp
        assets/resources.qrc
    )
    target_link_libraries(RoutePlannerTest PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
    target_include_directories(RoutePlannerTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ui)
    if(MSVC)
        target_compile_options(RoutePlannerTest PRIVATE /utf-8)
    endif()

    add_executable(Stage15ETest
        tests/stage15e_test.cpp
        core/types.h
        core/routetypes.h
        core/graph.h
        core/graph.cpp
        core/minheap.h
        core/minheap.cpp
        data/networkdata.h
        data/networkdata.cpp
        algorithm/routeplanner.h
        algorithm/routeplanner.cpp
        ui/mainwindow.h
        ui/mainwindow.cpp
        ui/mainwindow.ui
        ui/routecardwidget.h
        ui/routecardwidget.cpp
        ui/routepointtypes.h
        ui/routepointlistwidget.h
        ui/routepointlistwidget.cpp
        ui/routepointrowwidget.h
        ui/routepointrowwidget.cpp
        ui/mapview.h
        ui/mapview.cpp
        ui/transitmaprenderer.h
        ui/transitmaprenderer.cpp
        ui/calibrationpointitem.h
        ui/calibrationpointitem.cpp
        ui/stationitem.h
        ui/stationitem.cpp
        ui/stationlabelitem.h
        ui/stationlabelitem.cpp
        ui/transfericonitem.h
        ui/transfericonitem.cpp
        ui/transferpathitem.h
        ui/transferpathitem.cpp
        assets/resources.qrc
    )
    target_link_libraries(Stage15ETest PRIVATE Qt${QT_VERSION_MAJOR}::Widgets)
    target_include_directories(Stage15ETest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/ui)
    if(MSVC)
        target_compile_options(Stage15ETest PRIVATE /utf-8)
    endif()
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(TransitNavigation)
endif()
