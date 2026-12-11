#!/usr/bin/env bash
# ==============================================================================
# NuGASP / NuTrackN - 1-Click Linux AppImage Packaging Script
# Bundles NuTrackN, Qt5 runtimes, and CERN ROOT libraries into a single portable
# standalone AppImage executable.
# ==============================================================================

set -eo pipefail

# Script directory and workspace root
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
NUTRACKN_DIR="${ROOT_DIR}/NuTrackN"
BUILD_DIR="${SCRIPT_DIR}/build"
APPDIR="${BUILD_DIR}/AppDir"
DIST_DIR="${ROOT_DIR}/dist"
CACHE_DIR="${SCRIPT_DIR}/.cache"

APP_NAME="NuTrackN"
APP_EXE="nutrackn"
APPIMAGE_OUTPUT="${DIST_DIR}/${APP_NAME}-x86_64.AppImage"

echo "======================================================================"
echo "    🚀  Building 1-Click Linux AppImage for ${APP_NAME}               "
echo "======================================================================"

# ------------------------------------------------------------------------------
# 1. Check prerequisites
# ------------------------------------------------------------------------------
echo "==> [1/6] Checking build prerequisites..."

if ! command -v qmake >/dev/null 2>&1 && ! command -v qt5-qmake >/dev/null 2>&1; then
    echo "[-] Error: Qt5 qmake was not found in PATH." >&2
    exit 1
fi
QMAKE_BIN="$(command -v qmake || command -v qt5-qmake)"
QT_PLUGINS_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_PLUGINS)"
QT_LIBS_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_LIBS)"

# Detect ROOT
if [ -z "${ROOTSYS}" ]; then
    if command -v root-config >/dev/null 2>&1; then
        ROOTSYS="$(root-config --prefix)"
    elif [ -d "${HOME}/root" ]; then
        ROOTSYS="${HOME}/root"
    elif [ -d "/opt/root" ]; then
        ROOTSYS="/opt/root"
    fi
fi

if [ -z "${ROOTSYS}" ] || [ ! -d "${ROOTSYS}" ]; then
    echo "[-] Error: CERN ROOT (ROOTSYS) could not be located." >&2
    echo "    Please source your thisroot.sh (e.g. 'source /path/to/root/bin/thisroot.sh') and re-run." >&2
    exit 1
fi
echo "    ✓ Found Qt5 installation: ${QT_LIBS_DIR}"
echo "    ✓ Found CERN ROOT: ${ROOTSYS}"

# ------------------------------------------------------------------------------
# 2. Compile NuTrackN binary
# ------------------------------------------------------------------------------
echo "==> [2/6] Compiling ${APP_NAME} binary..."
cd "${NUTRACKN_DIR}"
"${QMAKE_BIN}" nutrackn.pro
make -j"$(nproc)"

if [ ! -f "${NUTRACKN_DIR}/${APP_EXE}" ]; then
    echo "[-] Error: Compilation failed. Binary '${APP_EXE}' was not found." >&2
    exit 1
fi
echo "    ✓ Compiled binary: ${NUTRACKN_DIR}/${APP_EXE}"

# ------------------------------------------------------------------------------
# 3. Assemble AppDir structure
# ------------------------------------------------------------------------------
echo "==> [3/6] Assembling AppDir structure..."
rm -rf "${APPDIR}"
mkdir -p "${APPDIR}/usr/bin"
mkdir -p "${APPDIR}/usr/lib"
mkdir -p "${APPDIR}/usr/plugins"
mkdir -p "${APPDIR}/usr/share/applications"
mkdir -p "${APPDIR}/usr/share/icons/hicolor/scalable/apps"
mkdir -p "${APPDIR}/usr/share/icons/hicolor/512x512/apps"
mkdir -p "${DIST_DIR}"
mkdir -p "${CACHE_DIR}"

# Copy binary
cp -a "${NUTRACKN_DIR}/${APP_EXE}" "${APPDIR}/usr/bin/${APP_EXE}"

# Copy icons & desktop metadata
cp -a "${SCRIPT_DIR}/nutrackn.desktop" "${APPDIR}/nutrackn.desktop"
cp -a "${SCRIPT_DIR}/nutrackn.desktop" "${APPDIR}/usr/share/applications/${APP_EXE}.desktop"

# Copy MIME definition for .cmat
mkdir -p "${APPDIR}/usr/share/mime/packages"
if [ -f "${SCRIPT_DIR}/nutrackn-cmat.xml" ]; then
    cp -a "${SCRIPT_DIR}/nutrackn-cmat.xml" "${APPDIR}/usr/share/mime/packages/nutrackn-cmat.xml"
fi

# Copy multi-resolution icons
if [ -f "${NUTRACKN_DIR}/nutrackn.png" ]; then
    cp -a "${NUTRACKN_DIR}/nutrackn.png" "${APPDIR}/nutrackn.png"
    cp -a "${NUTRACKN_DIR}/nutrackn.png" "${APPDIR}/usr/share/icons/hicolor/512x512/apps/${APP_EXE}.png"
elif [ -f "${NUTRACKN_DIR}/icon.png" ]; then
    cp -a "${NUTRACKN_DIR}/icon.png" "${APPDIR}/nutrackn.png"
    cp -a "${NUTRACKN_DIR}/icon.png" "${APPDIR}/usr/share/icons/hicolor/512x512/apps/${APP_EXE}.png"
fi

for s in 16 32 48 64 128 256; do
    if [ -f "${NUTRACKN_DIR}/nutrackn_${s}.png" ]; then
        mkdir -p "${APPDIR}/usr/share/icons/hicolor/${s}x${s}/apps"
        cp -a "${NUTRACKN_DIR}/nutrackn_${s}.png" "${APPDIR}/usr/share/icons/hicolor/${s}x${s}/apps/${APP_EXE}.png"
    fi
done

# Copy ROOT runtime data (etc/, fonts/, include/) and prune unused subsystems
if [ -d "${ROOTSYS}/etc" ]; then
    mkdir -p "${APPDIR}/usr/etc"
    cp -a "${ROOTSYS}/etc" "${APPDIR}/usr/"
    rm -rf "${APPDIR}/usr/etc/notebook" \
           "${APPDIR}/usr/etc/proof" \
           "${APPDIR}/usr/etc/html" \
           "${APPDIR}/usr/etc/http" \
           "${APPDIR}/usr/etc/daemons" \
           "${APPDIR}/usr/etc/vmc" \
           "${APPDIR}/usr/etc/pdg_table.txt" \
           "${APPDIR}/usr/etc/RadioNuclides.txt" 2>/dev/null || true
fi
if [ -d "${ROOTSYS}/fonts" ]; then
    mkdir -p "${APPDIR}/usr/fonts"
    cp -a "${ROOTSYS}/fonts" "${APPDIR}/usr/"
    # Remove bulky CJK fallback and decorative novelty fonts
    rm -f "${APPDIR}/usr/fonts/DroidSansFallback.ttf" \
          "${APPDIR}/usr/fonts/BlackChancery.ttf" \
          "${APPDIR}/usr/fonts/comic"*.ttf \
          "${APPDIR}/usr/fonts/impact.ttf" \
          "${APPDIR}/usr/fonts/webdings.ttf" \
          "${APPDIR}/usr/fonts/wingding.ttf" \
          "${APPDIR}/usr/fonts/ariblk.ttf" \
          "${APPDIR}/usr/fonts/monotype.ttf" 2>/dev/null || true
fi
if [ -d "${ROOTSYS}/include" ]; then
    mkdir -p "${APPDIR}/usr/include"
    cp -a "${ROOTSYS}/include" "${APPDIR}/usr/"
fi

# Detect the GCC major version that CERN ROOT was compiled with (e.g. 11 on Ubuntu 22.04 CI, 13 on Ubuntu 24.04)
ROOT_CXX_VER=""
if [ -f "${ROOTSYS}/include/compiledata.h" ]; then
    ROOT_CXX_VER="$(sed -n 's/.*COMPILERVERS "gcc\([0-9][0-9]\).*/\1/p' "${ROOTSYS}/include/compiledata.h" | head -n 1)"
fi
if [ -z "${ROOT_CXX_VER}" ] || [ ! -d "/usr/include/c++/${ROOT_CXX_VER}" ]; then
    ROOT_CXX_VER="$(ls -1 /usr/include/c++ 2>/dev/null | grep -E '^[0-9]+$' | sort -n | tail -n 1)"
fi
[ -z "${ROOT_CXX_VER}" ] && ROOT_CXX_VER="11"

# Bundle C++ standard library headers to ensure Cling runtime Clang modules match across any Linux host
if [ -d "/usr/include/c++/${ROOT_CXX_VER}" ]; then
    echo "    Bundling C++ standard library headers (v${ROOT_CXX_VER}) for Cling..."
    mkdir -p "${APPDIR}/usr/include/c++/${ROOT_CXX_VER}"
    cp -a "/usr/include/c++/${ROOT_CXX_VER}/"* "${APPDIR}/usr/include/c++/${ROOT_CXX_VER}/" 2>/dev/null || true
    if [ -d "/usr/include/x86_64-linux-gnu/c++/${ROOT_CXX_VER}" ]; then
        mkdir -p "${APPDIR}/usr/include/x86_64-linux-gnu/c++/${ROOT_CXX_VER}"
        cp -a "/usr/include/x86_64-linux-gnu/c++/${ROOT_CXX_VER}/"* "${APPDIR}/usr/include/x86_64-linux-gnu/c++/${ROOT_CXX_VER}/" 2>/dev/null || true
    fi
fi

# Copy documentation
if [ -d "${ROOT_DIR}/docs" ]; then
    mkdir -p "${APPDIR}/usr/share/doc/nutrackn"
    cp -a "${ROOT_DIR}/docs/"* "${APPDIR}/usr/share/doc/nutrackn/"
fi

# ------------------------------------------------------------------------------
# 4. Bundle Shared Libraries & Qt Plugins
# ------------------------------------------------------------------------------
echo "==> [4/6] Bundling slimmed Qt5 and CERN ROOT runtime libraries..."

# Copy only required Qt plugins (XCB/offscreen platforms, GL integrations, standard image/SVG icons)
# Avoids KIconEnginePlugin.so (KDE frameworks) and Wayland/EGLFS/VNC plugins
mkdir -p "${APPDIR}/usr/plugins/platforms" \
         "${APPDIR}/usr/plugins/xcbglintegrations" \
         "${APPDIR}/usr/plugins/imageformats" \
         "${APPDIR}/usr/plugins/iconengines"

for p in libqxcb.so libqoffscreen.so libqminimal.so; do
    if [ -f "${QT_PLUGINS_DIR}/platforms/${p}" ]; then
        cp -a "${QT_PLUGINS_DIR}/platforms/${p}" "${APPDIR}/usr/plugins/platforms/"
    fi
done
if [ -d "${QT_PLUGINS_DIR}/xcbglintegrations" ]; then
    cp -a "${QT_PLUGINS_DIR}/xcbglintegrations/"*.so "${APPDIR}/usr/plugins/xcbglintegrations/" 2>/dev/null || true
fi
for img in libqico.so libqjpeg.so libqsvg.so libqgif.so; do
    if [ -f "${QT_PLUGINS_DIR}/imageformats/${img}" ]; then
        cp -a "${QT_PLUGINS_DIR}/imageformats/${img}" "${APPDIR}/usr/plugins/imageformats/"
    fi
done
if [ -f "${QT_PLUGINS_DIR}/iconengines/libqsvgicon.so" ]; then
    cp -a "${QT_PLUGINS_DIR}/iconengines/libqsvgicon.so" "${APPDIR}/usr/plugins/iconengines/"
fi

# Copy only essential CERN ROOT libraries and Cling PCMs needed by NuTrackN
# (Excludes RooFit, TMVA, RNTuple, RDataFrame, Eve, RGL, Geom, WebGui6, Gpadv7, PyROOT, SQL, etc.)
if [ -d "${ROOTSYS}/lib" ]; then
    echo "    Bundling essential CERN ROOT libraries and Cling dictionaries..."
    ROOT_ESSENTIAL_MODULES=(
        Core Cling RIO Thread Imt Rint
        MathCore Matrix Minuit Minuit2 Fumili Physics
        Hist HistPainter Spectrum SpectrumPainter
        Graf Graf3d Gpad Postscript ASImage ASImageGui
        GX11 GX11TTF Gui Ged FitPanel Tree Net
    )
    # Minuit2 is loaded at run time through ROOT's plugin manager (not a link dependency), so it must be
    # listed here; without it every fit silently falls back to TMinuit, which also forces the Run-by-Run
    # engine onto a single thread.
    for mod in "${ROOT_ESSENTIAL_MODULES[@]}"; do
        cp -a "${ROOTSYS}/lib/lib${mod}.so"* "${APPDIR}/usr/lib/" 2>/dev/null || true
    done

    # Bundle ALL CERN ROOT Cling precompiled modules (.pcm) to resolve all cross-module imports
    # (e.g. MultiProc imported by Imt and MathCore, Thread, Matrix, Spectrum, Hist, etc.)
    cp -a "${ROOTSYS}/lib/"*.pcm "${APPDIR}/usr/lib/" 2>/dev/null || true
    if [ ! -e "${APPDIR}/usr/lib/_Builtin_stddef_max_align_t.pcm" ] && [ -f "${APPDIR}/usr/lib/_Builtin_stddef.pcm" ]; then
        ln -s _Builtin_stddef.pcm "${APPDIR}/usr/lib/_Builtin_stddef_max_align_t.pcm" 2>/dev/null || true
    elif [ ! -e "${APPDIR}/usr/lib/_Builtin_stddef.pcm" ] && [ -f "${APPDIR}/usr/lib/_Builtin_stddef_max_align_t.pcm" ]; then
        ln -s _Builtin_stddef_max_align_t.pcm "${APPDIR}/usr/lib/_Builtin_stddef.pcm" 2>/dev/null || true
    fi

    # Create Cling compiler probe interceptor in usr/bin so Cling finds bundled C++ standard library
    cat << 'INTERCEPTOR_EOF' > "${APPDIR}/usr/bin/x86_64-linux-gnu-g++-11"
#!/usr/bin/env bash
SELF_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
APP_USR="$(dirname "$SELF_DIR")"
CXX_VER="@@ROOT_CXX_VER@@"

HAS_V=false
HAS_DM=false
for arg in "$@"; do
    if [ "$arg" = "-v" ]; then HAS_V=true; fi
    if [ "$arg" = "-dM" ]; then HAS_DM=true; fi
done

if [ "$HAS_DM" = true ]; then
    cat >/dev/null 2>&1 || true
    echo "#define __cplusplus 201703L"
    echo "#define _GLIBCXX_RELEASE ${CXX_VER}"
    echo "#define __GLIBCXX__ 20230528"
    exit 0
fi

if [ "$HAS_V" = true ]; then
    cat >&2 << PROBE_EOF
#include <...> search starts here:
 ${APP_USR}/include/c++/${CXX_VER}
 ${APP_USR}/include/x86_64-linux-gnu/c++/${CXX_VER}
 ${APP_USR}/include/c++/${CXX_VER}/backward
 ${APP_USR}/include
 /usr/local/include
 /usr/include/x86_64-linux-gnu
 /usr/include
End of search list.
PROBE_EOF
    exit 0
fi

COMPILER_NAME="$(basename "$0")"
HOST_COMPILER="$(PATH="$(echo "$PATH" | tr ':' '\n' | grep -v "^${SELF_DIR}" | tr '\n' ':')" which "$COMPILER_NAME" 2>/dev/null || true)"
[ -z "$HOST_COMPILER" ] && HOST_COMPILER="$(PATH="$(echo "$PATH" | tr ':' '\n' | grep -v "^${SELF_DIR}" | tr '\n' ':')" which g++ 2>/dev/null || true)"
if [ -n "$HOST_COMPILER" ] && [ -x "$HOST_COMPILER" ]; then
    exec "$HOST_COMPILER" "$@"
fi
exit 0
INTERCEPTOR_EOF
    sed -i "s/@@ROOT_CXX_VER@@/${ROOT_CXX_VER}/g" "${APPDIR}/usr/bin/x86_64-linux-gnu-g++-11"
    chmod +x "${APPDIR}/usr/bin/x86_64-linux-gnu-g++-11"
    for alt in x86_64-linux-gnu-g++-12 x86_64-linux-gnu-g++-13 x86_64-linux-gnu-g++-14 x86_64-linux-gnu-g++ g++ c++; do
        ln -sf x86_64-linux-gnu-g++-11 "${APPDIR}/usr/bin/${alt}"
    done
fi

# Collect all dynamic library dependencies
collect_libs() {
    local target="$1"
    ldd "$target" 2>/dev/null | awk '/=>/ { print $3 }' | while read -r lib; do
        if [ -n "$lib" ] && [ -f "$lib" ]; then
            local base
            base="$(basename "$lib")"
            # Exclude core libc/glibc/driver system libraries to maximize portability across distributions
            case "$base" in
                ld-linux*.so*|libc.so*|libm.so*|libpthread.so*|libdl.so*|librt.so*|libresolv.so*|libutil.so*)
                    continue
                    ;;
                libGL.so*|libGLX.so*|libGLdispatch.so*|libEGL.so*|libdrm.so*|libasound.so*|libpulse.so*)
                    continue
                    ;;
                libX11.so*|libxcb.so*|libXau.so*|libXdmcp.so*|libXext.so*)
                    continue
                    ;;
                libselinux.so*|libsystemd.so*|libudev.so*|libaudit.so*)
                    continue
                    ;;
                *)
                    if [ ! -f "${APPDIR}/usr/lib/${base}" ]; then
                        cp -aL "$lib" "${APPDIR}/usr/lib/"
                    fi
                    ;;
            esac
        fi
    done
}

# Scan binary, plugins, and bundled ROOT libraries iteratively for all transitive dependencies
collect_libs "${APPDIR}/usr/bin/${APP_EXE}"
for iter in 1 2 3; do
    find "${APPDIR}/usr/plugins" "${APPDIR}/usr/lib" -maxdepth 2 -type f -name "*.so*" | while read -r sofile; do
        collect_libs "$sofile"
    done
done

# Strip debug & unneeded symbols from non-JIT shared libraries (never strip main executable, libCling, or libCore, which export atexit/at_quick_exit for Cling ORC JIT)
if command -v strip >/dev/null 2>&1; then
    echo "    Stripping unneeded symbols from non-JIT shared libraries..."
    find "${APPDIR}/usr/lib" "${APPDIR}/usr/plugins" -type f -name "*.so*" \
        ! -name "libCling*" ! -name "libCore*" \
        -exec strip --strip-unneeded {} + 2>/dev/null || true
fi

# Bundle backward-compatibility glibc runtime to support older distributions (e.g. Ubuntu 22.04 with glibc 2.35)
echo "    Bundling backward-compatibility glibc runtime..."
mkdir -p "${APPDIR}/usr/lib/compat"
for glibc_lib in /lib/x86_64-linux-gnu/ld-linux-x86-64.so.2 \
                 /lib/x86_64-linux-gnu/libc.so.6 \
                 /lib/x86_64-linux-gnu/libm.so.6 \
                 /lib/x86_64-linux-gnu/libpthread.so.0 \
                 /lib/x86_64-linux-gnu/libdl.so.2 \
                 /lib/x86_64-linux-gnu/librt.so.1 \
                 /lib/x86_64-linux-gnu/libresolv.so.2 \
                 /lib/x86_64-linux-gnu/libutil.so.1 \
                 /lib/x86_64-linux-gnu/libnss_files.so.2 \
                 /lib/x86_64-linux-gnu/libnss_dns.so.2 \
                 /lib/x86_64-linux-gnu/libnss_compat.so.2 \
                 /lib/x86_64-linux-gnu/libnss_hesiod.so.2; do
    if [ -f "$glibc_lib" ]; then
        cp -aL "$glibc_lib" "${APPDIR}/usr/lib/compat/"
    fi
done

# Create AppRun launcher with smart 1-click terminal & desktop integration
cat << 'EOF' > "${APPDIR}/AppRun"
#!/usr/bin/env bash
set -e

# Resolve AppDir absolute path
SELF="$(readlink -f "$0")"
APPDIR="$(dirname "$SELF")"

export APPDIR="${APPDIR}"
export PATH="${APPDIR}/usr/bin:${PATH}"
# Strictly isolate library paths to bundled runtime
export LD_LIBRARY_PATH="${APPDIR}/usr/lib"
unset LD_PRELOAD
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"
export QT_XCB_GL_INTEGRATION="${QT_XCB_GL_INTEGRATION:-none}"
export QT_QPA_PLATFORM_PLUGIN_PATH="${APPDIR}/usr/plugins/platforms"
export QT_PLUGIN_PATH="${APPDIR}/usr/plugins"
export QT_QPA_PLATFORMTHEME=""
export QT_STYLE_OVERRIDE="Fusion"

# Configure embedded ROOT runtime
CXX_VER="$(ls -1 "${APPDIR}/usr/include/c++" 2>/dev/null | grep -E '^[0-9]+$' | head -n 1)"
[ -z "${CXX_VER}" ] && CXX_VER="11"
export ROOTSYS="${APPDIR}/usr"
export ROOT_CONFIG_SEARCH_PATH="${APPDIR}/usr/etc"
export ROOT_INCLUDE_PATH="${APPDIR}/usr/include:${APPDIR}/usr/include/c++/${CXX_VER}:${APPDIR}/usr/include/x86_64-linux-gnu/c++/${CXX_VER}:${APPDIR}/usr/include/c++/${CXX_VER}/backward"
export CPLUS_INCLUDE_PATH="${APPDIR}/usr/include/c++/${CXX_VER}:${APPDIR}/usr/include/x86_64-linux-gnu/c++/${CXX_VER}:${APPDIR}/usr/include/c++/${CXX_VER}/backward:${APPDIR}/usr/include:${CPLUS_INCLUDE_PATH}"
export EXTRA_CLING_ARGS="-cxx-isystem ${APPDIR}/usr/include/c++/${CXX_VER} -cxx-isystem ${APPDIR}/usr/include/x86_64-linux-gnu/c++/${CXX_VER} -cxx-isystem ${APPDIR}/usr/include/c++/${CXX_VER}/backward -I${APPDIR}/usr/include"
if [ -f "${APPDIR}/usr/etc/system.rootrc" ]; then
    export ROOTRC="${APPDIR}/usr/etc/system.rootrc"
fi
export CLING_STANDARD_PCH=none
if [ -d "${APPDIR}/usr/fonts" ]; then
    export ROOT_TTFONTS="${APPDIR}/usr/fonts"
fi

# ------------------------------------------------------------------------------
# Smart Desktop & CLI Shortcut Integration Helper
# ------------------------------------------------------------------------------
install_shortcut() {
    local install_dir="${HOME}/.local/share/nutrackn"
    local target_bin="${HOME}/.local/bin/nutrackn"
    local bin_dir="${HOME}/.local/bin"
    local apps_dir="${HOME}/.local/share/applications"
    local icons_dir="${HOME}/.local/share/icons/hicolor/512x512/apps"
    local icons_base="${HOME}/.local/share/icons/hicolor"

    mkdir -p "${bin_dir}"
    mkdir -p "${apps_dir}"
    mkdir -p "${icons_dir}"
    mkdir -p "${HOME}/bin"

    echo "==> Integrating NuTrackN with your system..."

    rm -f "${target_bin}" "${HOME}/bin/nutrackn"

    # Install executable binary / copy permanent runtime payload
    if [ -n "${APPIMAGE}" ] && [ -f "${APPIMAGE}" ]; then
        cp -a "${APPIMAGE}" "${target_bin}"
        chmod +x "${target_bin}"
        echo "    ✓ Installed 'nutrackn' command to: ${target_bin}"
    else
        local appdir_real install_real
        mkdir -p "$(dirname "${install_dir}")"
        appdir_real="$(readlink -f "${APPDIR}" 2>/dev/null || echo "${APPDIR}")"
        install_real="$(readlink -m "${install_dir}" 2>/dev/null || echo "${install_dir}")"
        if [ "${appdir_real}" != "${install_real}" ]; then
            rm -rf "${install_dir}"
            mkdir -p "${install_dir}"
            cp -a "${APPDIR}/." "${install_dir}/"
            chmod +x "${install_dir}/AppRun" "${install_dir}/usr/bin/nutrackn"
        fi
        cat << RUNNER > "${target_bin}"
#!/usr/bin/env bash
exec "${install_dir}/AppRun" "\$@"
RUNNER
        chmod +x "${target_bin}"
        echo "    ✓ Created launcher command: ${target_bin} -> ${install_dir}/AppRun"
    fi

    # Also symlink into ~/bin/nutrackn
    ln -sf "${target_bin}" "${HOME}/bin/nutrackn" 2>/dev/null || true

    # Install multi-resolution icons
    if [ -f "${APPDIR}/nutrackn.png" ]; then
        cp -a "${APPDIR}/nutrackn.png" "${icons_dir}/nutrackn.png"
    fi
    for s in 16 32 48 64 128 256; do
        if [ -d "${APPDIR}/usr/share/icons/hicolor/${s}x${s}/apps" ]; then
            mkdir -p "${icons_base}/${s}x${s}/apps"
            cp -a "${APPDIR}/usr/share/icons/hicolor/${s}x${s}/apps/"* "${icons_base}/${s}x${s}/apps/" 2>/dev/null || true
        fi
    done
    echo "    ✓ Installed application icons"

    # Define desktop entry content with absolute icon path
    local desktop_entry="[Desktop Entry]
Version=1.0
Type=Application
Name=NuTrackN
GenericName=Nuclear Spectroscopy Analysis
Comment=Interactive Nuclear Spectroscopy & Gamma-Ray Analysis
Exec=${target_bin} %F
Icon=${icons_dir}/nutrackn.png
Terminal=false
Categories=Science;Physics;DataVisualization;Qt;
MimeType=application/x-cmat;
StartupNotify=true
StartupWMClass=nutrackn"

    # Install desktop shortcut on Desktop
    local desktop_dir=""
    if command -v xdg-user-dir >/dev/null 2>&1; then
        desktop_dir="$(xdg-user-dir DESKTOP 2>/dev/null)"
    fi
    if [ -z "${desktop_dir}" ] || [ ! -d "${desktop_dir}" ]; then
        desktop_dir="${HOME}/Desktop"
    fi
    mkdir -p "${desktop_dir}"

    if [ -d "${desktop_dir}" ]; then
        echo "${desktop_entry}" > "${desktop_dir}/NuTrackN.desktop"
        chmod +x "${desktop_dir}/NuTrackN.desktop"
        gio set "${desktop_dir}/NuTrackN.desktop" metadata::trusted true 2>/dev/null || true
        gio set "${desktop_dir}/NuTrackN.desktop" metadata::trusted yes 2>/dev/null || true
        echo "    ✓ Created shortcut on your Desktop: ${desktop_dir}/NuTrackN.desktop"
    fi

    # Install desktop entry in Applications menu
    echo "${desktop_entry}" > "${apps_dir}/nutrackn.desktop"
    chmod +x "${apps_dir}/nutrackn.desktop"
    echo "    ✓ Created Desktop menu shortcut: ${apps_dir}/nutrackn.desktop"

    # Install custom MIME type for .cmat files (GASPware Coincidence Matrix)
    local mime_dir="${HOME}/.local/share/mime/packages"
    mkdir -p "${mime_dir}"
    cat << 'EOF_MIME' > "${mime_dir}/nutrackn-cmat.xml"
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
    <mime-type type="application/x-cmat">
        <comment>NuGASP Coincidence Matrix</comment>
        <glob pattern="*.cmat"/>
    </mime-type>
</mime-info>
EOF_MIME
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "${HOME}/.local/share/mime" 2>/dev/null || true
    fi

    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "${apps_dir}" 2>/dev/null || true
    fi

    # Ensure ~/.local/bin and ~/bin are configured across shell profiles
    for profile in "${HOME}/.bashrc" "${HOME}/.profile" "${HOME}/.bash_profile" "${HOME}/.zshrc"; do
        if [ -f "${profile}" ]; then
            if ! grep -q 'export PATH="$HOME/.local/bin:$PATH"' "${profile}" && ! grep -q 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' "${profile}"; then
                echo 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' >> "${profile}"
            fi
        fi
    done
    if [ ! -f "${HOME}/.bashrc" ]; then
        echo 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' >> "${HOME}/.bashrc"
    fi

    echo ""
    echo "======================================================================"
    echo "    🎉 1-Click Installation Complete! All is ready.                   "
    echo "======================================================================"
    echo "  🖥️  Desktop Shortcut:                                              "
    echo "      Double-click 'NuTrackN' on your Desktop!                       "
    echo "      (Also in Applications Menu -> Science -> NuTrackN)             "
    echo ""
    echo "  💻 Terminal Command:                                               "
    echo "      Installed to: ~/.local/bin/nutrackn                            "
    echo ""
    echo "  👉 To use 'nutrackn' in this terminal right now, run:              "
    echo "         source ~/.profile                                           "
    echo "      (or: source ~/.bashrc)                                         "
    echo ""
    echo "      In any new terminal window, simply type:                       "
    echo "         nutrackn                                                    "
    echo "======================================================================"
    echo ""
}

uninstall_shortcut() {
    echo "==> Removing NuTrackN shortcuts from system..."
    local desktop_dir=""
    if command -v xdg-user-dir >/dev/null 2>&1; then
        desktop_dir="$(xdg-user-dir DESKTOP 2>/dev/null)"
    fi
    [ -z "${desktop_dir}" ] && desktop_dir="${HOME}/Desktop"

    rm -f "${HOME}/.local/bin/nutrackn"
    rm -f "${HOME}/bin/nutrackn"
    rm -f "${HOME}/.local/share/applications/nutrackn.desktop"
    rm -f "${desktop_dir}/NuTrackN.desktop"
    rm -f "${desktop_dir}/nutrackn.desktop"
    rm -f "${HOME}/.local/share/icons/hicolor/512x512/apps/nutrackn.png"
    for s in 16 32 48 64 128 256; do
        rm -f "${HOME}/.local/share/icons/hicolor/${s}x${s}/apps/nutrackn.png"
    done
    rm -f "${HOME}/.local/share/mime/packages/nutrackn-cmat.xml"
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "${HOME}/.local/share/mime" 2>/dev/null || true
    fi
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "${HOME}/.local/share/applications" 2>/dev/null || true
    fi
    rm -rf "${HOME}/.local/share/nutrackn"
    echo "    ✓ NuTrackN terminal command and desktop shortcuts removed successfully."
}

# Handle command-line options
case "$1" in
    --install|-i|--integrate)
        install_shortcut
        exit 0
        ;;
    --uninstall|-u|--remove)
        uninstall_shortcut
        exit 0
        ;;
    --help|-h)
        echo "NuTrackN - Interactive Nuclear Spectroscopy"
        echo ""
        echo "Usage: nutrackn [options] [spectrum_files...]"
        echo ""
        echo "Integration Options:"
        echo "  --install, -i    Install 'nutrackn' terminal command (~/.local/bin) & desktop shortcut"
        echo "  --uninstall, -u  Remove 'nutrackn' terminal command & desktop shortcut"
        echo "  --help, -h       Display this help message"
        echo ""
        exit 0
        ;;
esac

# If running directly from terminal and not yet installed in ~/.local/bin/nutrackn, display helpful tip
if [ -t 0 ] && [ -z "${NUTRACKN_FROM_WRAPPER}" ] && [ ! -f "${HOME}/.local/bin/nutrackn" ]; then
    echo "----------------------------------------------------------------------"
    echo " 💡 Tip: Add the 'nutrackn' terminal command (just like xtrackn) with:"
    echo "         $0 --install"
    echo "----------------------------------------------------------------------"
fi

# Detect if host glibc satisfies requirement (GLIBC_2.38)
HOST_LIBC="$(ldconfig -p 2>/dev/null | awk '/libc\.so\.6/ { print $NF; exit }')"
[ -z "$HOST_LIBC" ] && [ -f /lib/x86_64-linux-gnu/libc.so.6 ] && HOST_LIBC="/lib/x86_64-linux-gnu/libc.so.6"
[ -z "$HOST_LIBC" ] && [ -f /lib64/libc.so.6 ] && HOST_LIBC="/lib64/libc.so.6"

USE_COMPAT_LOADER=false
if [ -f "${APPDIR}/usr/lib/compat/ld-linux-x86-64.so.2" ]; then
    if [ -n "$HOST_LIBC" ] && [ -f "$HOST_LIBC" ]; then
        if ! grep -a -q "GLIBC_2.38" "$HOST_LIBC" 2>/dev/null; then
            USE_COMPAT_LOADER=true
        fi
    else
        USE_COMPAT_LOADER=true
    fi
fi

if [ "$USE_COMPAT_LOADER" = true ]; then
    exec "${APPDIR}/usr/lib/compat/ld-linux-x86-64.so.2" \
         --library-path "${APPDIR}/usr/lib:${APPDIR}/usr/lib/compat:/lib/x86_64-linux-gnu:/usr/lib/x86_64-linux-gnu" \
         "${APPDIR}/usr/bin/nutrackn" "$@"
else
    exec "${APPDIR}/usr/bin/nutrackn" "$@"
fi
EOF
chmod +x "${APPDIR}/AppRun"

# ------------------------------------------------------------------------------
# 5. Generate 1-Click Universal Standalone AppImage (Zero-Dependency, FUSE-Free)
# ------------------------------------------------------------------------------
echo "==> [5/6] Generating 1-Click Universal Standalone AppImage..."

GIT_HASH="$(git rev-parse --short HEAD 2>/dev/null || echo "release")"
BUILD_ID="nutrackn-${GIT_HASH}-$(date +%Y%m%d)"

RUNNER_TMP="${BUILD_DIR}/runner_header.sh"
cat << 'RUNNER_EOF' > "${RUNNER_TMP}"
#!/usr/bin/env bash
# ==============================================================================
# NuTrackN - 1-Click Universal Standalone Linux Executable
# Zero External Dependencies • No FUSE Required • No Root Privileges Required
# Works out of the box on Ubuntu 20.04+, 22.04+, 24.04+, Debian, Fedora, Arch, etc.
# ==============================================================================
set -eo pipefail

SELF="$(readlink -f "$0" 2>/dev/null || realpath "$0" 2>/dev/null || echo "$0")"
APP_NAME="NuTrackN"
APP_EXE="nutrackn"
BUILD_ID="@@BUILD_ID@@"

# Locate archive payload separator
PAYLOAD_LINE=$(grep -a -m 1 -n '^__NUTRACKN_PAYLOAD_BELOW__$' "$SELF" 2>/dev/null | cut -d: -f1)
if [ -z "$PAYLOAD_LINE" ]; then
    echo "[-] Error: Embedded application payload could not be located in $SELF" >&2
    exit 1
fi

extract_payload() {
    local target_dir="$1"
    mkdir -p "$target_dir"
    tail -n +"$((PAYLOAD_LINE + 1))" "$SELF" | tar -xz -C "$target_dir"
}

install_system() {
    local install_dir="${HOME}/.local/share/nutrackn"
    local bin_dir="${HOME}/.local/bin"
    local apps_dir="${HOME}/.local/share/applications"
    local icons_base="${HOME}/.local/share/icons/hicolor"

    echo "======================================================================"
    echo "    🚀  Installing NuTrackN to User Environment (~/.local)...         "
    echo "======================================================================"
    
    mkdir -p "${install_dir}" "${bin_dir}" "${apps_dir}" "${icons_base}/512x512/apps"
    mkdir -p "${HOME}/bin"

    echo "==> [1/4] Extracting application payload to ${install_dir}..."
    rm -rf "${install_dir}"/*
    extract_payload "${install_dir}"
    chmod +x "${install_dir}/AppRun" "${install_dir}/usr/bin/${APP_EXE}"
    echo "    ✓ Application runtime and libraries installed"

    echo "==> [2/4] Setting up 'nutrackn' terminal command in ${bin_dir}..."
    rm -f "${bin_dir}/${APP_EXE}" "${HOME}/bin/${APP_EXE}"
    cat << RUNNER > "${bin_dir}/${APP_EXE}"
#!/usr/bin/env bash
exec "${install_dir}/AppRun" "\$@"
RUNNER
    chmod +x "${bin_dir}/${APP_EXE}"
    echo "    ✓ Created launcher command: ${bin_dir}/${APP_EXE}"

    # Also symlink into ~/bin/nutrackn
    ln -sf "${bin_dir}/${APP_EXE}" "${HOME}/bin/${APP_EXE}" 2>/dev/null || true

    # If /usr/local/bin is writable or passwordless sudo is available, install system-wide command
    if [ -w "/usr/local/bin" ]; then
        ln -sf "${install_dir}/AppRun" "/usr/local/bin/${APP_EXE}" 2>/dev/null && echo "    ✓ Added system command: /usr/local/bin/${APP_EXE}" || true
    elif command -v sudo >/dev/null 2>&1 && sudo -n true 2>/dev/null; then
        sudo -n ln -sf "${install_dir}/AppRun" "/usr/local/bin/${APP_EXE}" 2>/dev/null && echo "    ✓ Added system command: /usr/local/bin/${APP_EXE}" || true
    fi

    echo "==> [3/4] Installing application icons..."
    if [ -f "${install_dir}/nutrackn.png" ]; then
        cp -a "${install_dir}/nutrackn.png" "${icons_base}/512x512/apps/${APP_EXE}.png"
    fi
    for s in 16 32 48 64 128 256; do
        if [ -d "${install_dir}/usr/share/icons/hicolor/${s}x${s}/apps" ]; then
            mkdir -p "${icons_base}/${s}x${s}/apps"
            cp -a "${install_dir}/usr/share/icons/hicolor/${s}x${s}/apps/"* "${icons_base}/${s}x${s}/apps/" 2>/dev/null || true
        fi
    done
    echo "    ✓ Application icons installed"

    echo "==> [4/4] Creating Desktop and system menu shortcuts..."
    local desktop_entry="[Desktop Entry]
Version=1.0
Type=Application
Name=NuTrackN
GenericName=Nuclear Spectroscopy Analysis
Comment=Interactive Nuclear Spectroscopy & Gamma-Ray Analysis
Exec=${bin_dir}/${APP_EXE} %F
Icon=${icons_base}/512x512/apps/${APP_EXE}.png
Terminal=false
Categories=Science;Physics;DataVisualization;Qt;
MimeType=application/x-cmat;
StartupNotify=true
StartupWMClass=nutrackn"

    # Install on user's Desktop
    local desktop_dir=""
    if command -v xdg-user-dir >/dev/null 2>&1; then
        desktop_dir="$(xdg-user-dir DESKTOP 2>/dev/null)"
    fi
    if [ -z "${desktop_dir}" ] || [ ! -d "${desktop_dir}" ]; then
        desktop_dir="${HOME}/Desktop"
    fi
    mkdir -p "${desktop_dir}"

    if [ -d "${desktop_dir}" ]; then
        echo "${desktop_entry}" > "${desktop_dir}/NuTrackN.desktop"
        chmod +x "${desktop_dir}/NuTrackN.desktop"
        gio set "${desktop_dir}/NuTrackN.desktop" metadata::trusted true 2>/dev/null || true
        gio set "${desktop_dir}/NuTrackN.desktop" metadata::trusted yes 2>/dev/null || true
        echo "    ✓ Created shortcut on your Desktop: ${desktop_dir}/NuTrackN.desktop"
    fi

    # Install in Applications Menu
    echo "${desktop_entry}" > "${apps_dir}/${APP_EXE}.desktop"
    chmod +x "${apps_dir}/${APP_EXE}.desktop"
    echo "    ✓ Created application menu entry: ${apps_dir}/${APP_EXE}.desktop"

    # Install custom MIME type for .cmat files (GASPware Coincidence Matrix)
    local mime_dir="${HOME}/.local/share/mime/packages"
    mkdir -p "${mime_dir}"
    cat << 'EOF_MIME2' > "${mime_dir}/nutrackn-cmat.xml"
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
    <mime-type type="application/x-cmat">
        <comment>NuGASP Coincidence Matrix</comment>
        <glob pattern="*.cmat"/>
    </mime-type>
</mime-info>
EOF_MIME2
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "${HOME}/.local/share/mime" 2>/dev/null || true
    fi

    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "${apps_dir}" 2>/dev/null || true
    fi

    # Ensure ~/.local/bin and ~/bin are configured in shell profiles
    for profile in "${HOME}/.bashrc" "${HOME}/.profile" "${HOME}/.bash_profile" "${HOME}/.zshrc"; do
        if [ -f "${profile}" ]; then
            if ! grep -q 'export PATH="$HOME/.local/bin:$PATH"' "${profile}" && ! grep -q 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' "${profile}"; then
                echo 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' >> "${profile}"
            fi
        fi
    done
    if [ ! -f "${HOME}/.bashrc" ]; then
        echo 'export PATH="$HOME/.local/bin:$HOME/bin:$PATH"' >> "${HOME}/.bashrc"
    fi

    echo ""
    echo "======================================================================"
    echo "    🎉 1-Click Installation Complete! All is ready.                   "
    echo "======================================================================"
    echo "  🖥️  Desktop Shortcut:                                              "
    echo "      Double-click 'NuTrackN' on your Desktop!                       "
    echo "      (Also in Applications Menu -> Science -> NuTrackN)             "
    echo ""
    echo "  💻 Terminal Command:                                               "
    echo "      Installed to: ~/.local/bin/nutrackn                            "
    echo ""
    echo "  👉 To use 'nutrackn' in this terminal right now, run:              "
    echo "         source ~/.profile                                           "
    echo "      (or: source ~/.bashrc)                                         "
    echo ""
    echo "      In any new terminal window, simply type:                       "
    echo "         nutrackn                                                    "
    echo "======================================================================"
    echo ""
}

uninstall_system() {
    local install_dir="${HOME}/.local/share/nutrackn"
    local bin_dir="${HOME}/.local/bin"
    local apps_dir="${HOME}/.local/share/applications"
    local icons_base="${HOME}/.local/share/icons/hicolor"
    local desktop_dir=""
    if command -v xdg-user-dir >/dev/null 2>&1; then
        desktop_dir="$(xdg-user-dir DESKTOP 2>/dev/null)"
    fi
    [ -z "${desktop_dir}" ] && desktop_dir="${HOME}/Desktop"

    echo "==> Uninstalling NuTrackN from system..."
    rm -rf "${install_dir}"
    rm -f "${bin_dir}/${APP_EXE}"
    rm -f "${HOME}/bin/${APP_EXE}"
    if [ -w "/usr/local/bin/${APP_EXE}" ]; then
        rm -f "/usr/local/bin/${APP_EXE}"
    fi
    rm -f "${apps_dir}/${APP_EXE}.desktop"
    rm -f "${desktop_dir}/NuTrackN.desktop"
    rm -f "${desktop_dir}/${APP_EXE}.desktop"
    rm -f "${icons_base}/512x512/apps/${APP_EXE}.png"
    for s in 16 32 48 64 128 256; do
        rm -f "${icons_base}/${s}x${s}/apps/${APP_EXE}.png"
    done
    rm -f "${HOME}/.local/share/mime/packages/nutrackn-cmat.xml"
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "${HOME}/.local/share/mime" 2>/dev/null || true
    fi
    rm -rf "${HOME}/.cache/nutrackn"
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "${apps_dir}" 2>/dev/null || true
    fi
    echo "    ✓ NuTrackN removed successfully from system."
}

show_help() {
    echo "NuTrackN - Interactive Nuclear Spectroscopy"
    echo ""
    echo "Usage: ./NuTrackN-x86_64.AppImage [options] [spectrum_files...]"
    echo ""
    echo "Options:"
    echo "  --install, -i        Install 'nutrackn' terminal command & desktop shortcut"
    echo "  --uninstall, -u      Remove 'nutrackn' terminal command & desktop shortcut"
    echo "  --extract-to DIR     Extract application files to specified directory"
    echo "  --version, -v        Display version and build information"
    echo "  --help, -h           Display this help message"
    echo ""
    echo "Example:"
    echo "  chmod +x NuTrackN-x86_64.AppImage"
    echo "  ./NuTrackN-x86_64.AppImage --install"
    echo "  nutrackn spectrum.spe"
    echo ""
}

case "$1" in
    --install|-i|--integrate)
        install_system
        exit 0
        ;;
    --uninstall|-u|--remove)
        uninstall_system
        exit 0
        ;;
    --help|-h)
        show_help
        exit 0
        ;;
    --version|-v)
        echo "NuTrackN standalone bundle (Build: ${BUILD_ID})"
        exit 0
        ;;
    --extract-to)
        if [ -z "$2" ]; then
            echo "[-] Error: --extract-to requires a destination directory." >&2
            exit 1
        fi
        echo "==> Extracting NuTrackN to: $2..."
        extract_payload "$2"
        echo "    ✓ Extraction completed."
        exit 0
        ;;
esac

# Direct execution (without --install)
CACHE_DIR="${HOME}/.cache/nutrackn/${BUILD_ID}"
if [ ! -f "${CACHE_DIR}/.extracted_ok" ] || [ ! -x "${CACHE_DIR}/usr/bin/${APP_EXE}" ]; then
    echo "==> [NuTrackN] Preparing standalone environment (one-time setup, ~4s)..."
    mkdir -p "${HOME}/.cache/nutrackn"
    rm -rf "${HOME}/.cache/nutrackn"/nutrackn-*
    extract_payload "${CACHE_DIR}"
    chmod +x "${CACHE_DIR}/AppRun" "${CACHE_DIR}/usr/bin/${APP_EXE}"
    touch "${CACHE_DIR}/.extracted_ok"
fi

if [ -L "${HOME}/.local/bin/${APP_EXE}" ] && [ ! -e "${HOME}/.local/bin/${APP_EXE}" ]; then
    rm -f "${HOME}/.local/bin/${APP_EXE}"
fi

if [ -t 0 ] && [ ! -f "${HOME}/.local/bin/${APP_EXE}" ]; then
    echo "----------------------------------------------------------------------"
    echo " 💡 Tip: Add the 'nutrackn' terminal command (just like xtrackn) with:"
    echo "         $SELF --install"
    echo "----------------------------------------------------------------------"
fi

export NUTRACKN_FROM_WRAPPER=1
exec "${CACHE_DIR}/AppRun" "$@"

__NUTRACKN_PAYLOAD_BELOW__
RUNNER_EOF

sed -i "s/@@BUILD_ID@@/${BUILD_ID}/" "${RUNNER_TMP}"

# Assemble standalone AppImage
echo "    Packaging standalone self-executing bundle..."
cp "${RUNNER_TMP}" "${APPIMAGE_OUTPUT}"
tar -czf - -C "${APPDIR}" . >> "${APPIMAGE_OUTPUT}"
chmod +x "${APPIMAGE_OUTPUT}"
rm -f "${RUNNER_TMP}"

# Also generate a standalone portable tarball
echo "==> Packaging standalone portable tarball..."
TARBALL_OUTPUT="${DIST_DIR}/${APP_NAME}-linux-x86_64-portable.tar.gz"
(
    cd "${BUILD_DIR}"
    rm -rf "${APP_NAME}"
    cp -a "AppDir" "${APP_NAME}"
    tar -czf "${TARBALL_OUTPUT}" "${APP_NAME}"
    rm -rf "${APP_NAME}"
)

# ------------------------------------------------------------------------------
# 6. Summary
# ------------------------------------------------------------------------------
echo ""
echo "======================================================================"
echo "    🎉 Linux Packages Built Successfully!                            "
echo "======================================================================"
echo "    1. Standalone Universal AppImage (100% FUSE-Free, Zero-Dependency):"
echo "       ${APPIMAGE_OUTPUT} ($(du -h "${APPIMAGE_OUTPUT}" | awk '{print $1}'))"
echo ""
echo "    2. Portable Tarball:"
echo "       ${TARBALL_OUTPUT} ($(du -h "${TARBALL_OUTPUT}" | awk '{print $1}'))"
echo ""
echo "----------------------------------------------------------------------"
echo " 💡 Standard 1-Click Workflow on ANY Linux computer:"
echo "    chmod +x $(basename "${APPIMAGE_OUTPUT}")"
echo "    ./$(basename "${APPIMAGE_OUTPUT}") --install"
echo "    nutrackn"
echo "======================================================================"


