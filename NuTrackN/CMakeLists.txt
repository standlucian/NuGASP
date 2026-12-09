cmake_minimum_required(VERSION 3.12 FATAL_ERROR)

project(NuTrackN LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt5 COMPONENTS Core Gui Widgets REQUIRED)
find_package(ROOT REQUIRED COMPONENTS Core RIO Hist Graf Gpad Rint Postscript Matrix Gui MathCore Spectrum)
include(${ROOT_USE_FILE})

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")
if(UNIX AND NOT APPLE)
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,--as-needed")
endif()

include_directories(
    Include
    ${ROOT_INCLUDE_DIRS}
)

set(SOURCES
    Sources/canvas.cxx
    Sources/ZoomHUD.cxx
    Sources/RootCanvas.cxx
    Sources/CanvasGrid.cxx
    Sources/CanvasNavigation.cxx
    Sources/CanvasMarkers.cxx
    Sources/CanvasPeaks.cxx
    Sources/main.cxx
    Sources/Integral.cxx
    Sources/calib.cxx
    Sources/tracknhistogram.cxx
    Sources/Design.cxx
    Sources/PeakFit.cxx
    Sources/SpectrumImportDialog.cxx
    Sources/SpectrumExportDialog.cxx
    Sources/TrackFitDialog.cxx
    Sources/complib.c
    Sources/MatrixReader.cxx
    Sources/MatrixDialog.cxx
    Sources/DisplayParamsDialog.cxx
    Sources/EfficiencyDialog.cxx
    Sources/AutoCalibDialog.cxx
    Sources/MacroDialog.cxx
    Sources/LogSettingsDialog.cxx
    Sources/HelpDialog.cxx
    Sources/RemoteClient.cxx
    Sources/RemoteConnectDialog.cxx
    Sources/NuFileDialog.cxx
    Sources/RunByRunEngine.cxx
    Sources/RunByRunManager.cxx
)

set(HEADERS
    Include/canvas.h
    Include/Integral.h
    Include/calib.h
    Include/tracknhistogram.h
    Include/Design.h
    Include/PeakFit.h
    Include/SpectrumImportDialog.h
    Include/SpectrumExportDialog.h
    Include/TrackFitDialog.h
    Include/complib.h
    Include/MatrixReader.h
    Include/MatrixDialog.h
    Include/DisplayParamsDialog.h
    Include/EfficiencyDialog.h
    Include/AutoCalibDialog.h
    Include/CalibSources.h
    Include/MacroDialog.h
    Include/LogSettingsDialog.h
    Include/HelpDialog.h
    Include/RemoteClient.h
    Include/RemoteConnectDialog.h
    Include/NuFileDialog.h
    Include/RunByRunEngine.h
    Include/RunByRunManager.h
)

set(RESOURCES
    nutrackn.qrc
)

add_executable(nutrackn ${SOURCES} ${HEADERS} ${RESOURCES})

target_link_libraries(nutrackn
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    ${ROOT_LIBRARIES}
    ssh2
)
