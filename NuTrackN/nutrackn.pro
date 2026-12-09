TEMPLATE = app

# Qt modules
QT += core gui
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# Compiler configuration (matches installed CERN ROOT C++17 configuration)
CONFIG += qt warn_on thread c++17 release
CONFIG -= c++11 c++14 debug

# Use GCC 14 if installed, otherwise use system default compiler
exists(/usr/bin/g++-14) {
    QMAKE_CXX = g++-14
    QMAKE_CC = gcc-14
    QMAKE_LINK = g++-14
}

QMAKE_CXXFLAGS += -fPIC -O3
QMAKE_CXXFLAGS_RELEASE += -O3
QMAKE_CXXFLAGS_CXX17 = -std=c++17

linux {
    QMAKE_LFLAGS += -Wl,--as-needed
}
macx {
    QMAKE_LFLAGS += -Wl,-dead_strip_dylibs
    BREW_PREFIX = $$system(brew --prefix 2>/dev/null)
    !isEmpty(BREW_PREFIX) {
        INCLUDEPATH += $$BREW_PREFIX/include
        LIBS += -L$$BREW_PREFIX/lib
    }
    LIBSSH2_PREFIX = $$system(brew --prefix libssh2 2>/dev/null)
    !isEmpty(LIBSSH2_PREFIX) {
        INCLUDEPATH += $$LIBSSH2_PREFIX/include
        LIBS += -L$$LIBSSH2_PREFIX/lib
    }
    exists(/opt/homebrew/include): INCLUDEPATH += /opt/homebrew/include
    exists(/opt/homebrew/lib): LIBS += -L/opt/homebrew/lib
    exists(/usr/local/include): INCLUDEPATH += /usr/local/include
    exists(/usr/local/lib): LIBS += -L/usr/local/lib
}

# Project and ROOT header directories
# Automatically detect ROOT via root-config or ROOTSYS environment variable.
ROOT_INCDIR = $$system(root-config --incdir 2>/dev/null)
isEmpty(ROOT_INCDIR) {
    ROOT_INCDIR = $(ROOTSYS)/include $(ROOTSYS)/include/root
}
INCLUDEPATH += \
            $$ROOT_INCDIR \
            $(ROOTSYS)/include \
            $(ROOTSYS)/include/root \
            Include

ROOT_LIBDIR = $$system(root-config --libdir 2>/dev/null)
isEmpty(ROOT_LIBDIR) {
    ROOT_LIBDIR = $(ROOTSYS)/lib
}

# ROOT libraries (only modules directly used by NuTrackN)
LIBS += \
    -L$$ROOT_LIBDIR \
    -lCore \
    -lRIO \
    -lHist \
    -lGraf \
    -lGpad \
    -lRint \
    -lPostscript \
    -lMatrix \
    -lGui \
    -lMathCore \
    -lSpectrum \
    -lssh2

# Project headers
HEADERS += \
    Include/canvas.h \
    Include/Integral.h \
    Include/calib.h \
    Include/tracknhistogram.h \
    Include/Design.h \
    Include/PeakFit.h \
    Include/SpectrumImportDialog.h \
    Include/SpectrumExportDialog.h \
    Include/TrackFitDialog.h \
    Include/complib.h \
    Include/MatrixReader.h \
    Include/MatrixDialog.h \
    Include/IntegralDialog.h \
    Include/DisplayParamsDialog.h \
    Include/EfficiencyDialog.h \
    Include/AutoCalibDialog.h \
    Include/CalibSources.h \
    Include/MacroDialog.h \
    Include/LogSettingsDialog.h \
    Include/HelpDialog.h \
    Include/RemoteClient.h \
    Include/RemoteConnectDialog.h \
    Include/NuFileDialog.h \
    Include/RunByRunEngine.h \
    Include/RunByRunManager.h

# Project source files
SOURCES += \
    Sources/canvas.cxx \
    Sources/ZoomHUD.cxx \
    Sources/RootCanvas.cxx \
    Sources/CanvasGrid.cxx \
    Sources/CanvasNavigation.cxx \
    Sources/CanvasMarkers.cxx \
    Sources/CanvasPeaks.cxx \
    Sources/main.cxx \
    Sources/Integral.cxx \
    Sources/calib.cxx \
    Sources/tracknhistogram.cxx \
    Sources/Design.cxx \
    Sources/PeakFit.cxx \
    Sources/SpectrumImportDialog.cxx \
    Sources/SpectrumExportDialog.cxx \
    Sources/TrackFitDialog.cxx \
    Sources/complib.c \
    Sources/MatrixReader.cxx \
    Sources/MatrixDialog.cxx \
    Sources/IntegralDialog.cxx \
    Sources/DisplayParamsDialog.cxx \
    Sources/EfficiencyDialog.cxx \
    Sources/AutoCalibDialog.cxx \
    Sources/MacroDialog.cxx \
    Sources/LogSettingsDialog.cxx \
    Sources/HelpDialog.cxx \
    Sources/RemoteClient.cxx \
    Sources/RemoteConnectDialog.cxx \
    Sources/NuFileDialog.cxx \
    Sources/RunByRunEngine.cxx \
    Sources/RunByRunManager.cxx

RESOURCES += \
    nutrackn.qrc
