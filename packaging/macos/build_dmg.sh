#!/usr/bin/env bash
# ==============================================================================
# NuGASP / NuTrackN - 1-Click macOS App Bundle & DMG Packaging Script
# Automatically detects Apple Silicon (arm64) vs Intel (x86_64) architecture,
# compiles native binary, bundles Qt5 and CERN ROOT runtimes, and generates
# a drag-and-drop .dmg disk image.
# ==============================================================================

set -eo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
NUTRACKN_DIR="${ROOT_DIR}/NuTrackN"
DIST_DIR="${ROOT_DIR}/dist"
BUILD_DIR="${SCRIPT_DIR}/build"
APP_BUNDLE="${BUILD_DIR}/NuTrackN.app"

# Detect hardware architecture
ARCH="$(uname -m)"
echo "======================================================================"
echo "    🍏 Building 1-Click macOS Standalone DMG for NuTrackN             "
echo "    Target Architecture: ${ARCH}                                      "
echo "======================================================================"

# ------------------------------------------------------------------------------
# 1. Detect Prerequisites (Homebrew, Qt5, CERN ROOT)
# ------------------------------------------------------------------------------
echo "==> [1/6] Detecting toolchains and prerequisites..."

if [ -f "/opt/homebrew/bin/brew" ]; then
    eval "$(/opt/homebrew/bin/brew shellenv)"
elif [ -f "/usr/local/bin/brew" ]; then
    eval "$(/usr/local/bin/brew shellenv)"
fi

# Detect Qt5
QT5_PREFIX=""
if [ -n "${QTDIR}" ] && [ -d "${QTDIR}" ]; then
    QT5_PREFIX="${QTDIR}"
elif command -v brew >/dev/null 2>&1; then
    QT5_PREFIX="$(brew --prefix qt@5 2>/dev/null || brew --prefix qt 2>/dev/null || true)"
fi

if [ -z "${QT5_PREFIX}" ] || [ ! -d "${QT5_PREFIX}" ]; then
    echo "[-] Error: Qt5 installation could not be located." >&2
    echo "    Please install it via Homebrew: brew install qt@5" >&2
    exit 1
fi
export PATH="${QT5_PREFIX}/bin:${PATH}"
QMAKE_BIN="$(command -v qmake)"
MACDEPLOYQT_BIN="${QT5_PREFIX}/bin/macdeployqt"

# Detect CERN ROOT
if [ -z "${ROOTSYS}" ]; then
    if command -v root-config >/dev/null 2>&1; then
        ROOTSYS="$(root-config --prefix)"
    elif command -v brew >/dev/null 2>&1; then
        ROOTSYS="$(brew --prefix root 2>/dev/null || true)"
    fi
fi

if [ -z "${ROOTSYS}" ] || [ ! -d "${ROOTSYS}" ]; then
    echo "[-] Error: CERN ROOT (ROOTSYS) could not be located." >&2
    echo "    Please install ROOT or source thisroot.sh before running." >&2
    exit 1
fi
export ROOTSYS
if [ -f "${ROOTSYS}/bin/thisroot.sh" ]; then
    source "${ROOTSYS}/bin/thisroot.sh"
fi
export PATH="${ROOTSYS}/bin:${PATH}"

echo "    ✓ Architecture: ${ARCH}"
echo "    ✓ Found Qt5 at: ${QT5_PREFIX}"
echo "    ✓ Found CERN ROOT at: ${ROOTSYS}"

# ------------------------------------------------------------------------------
# 2. Compile NuTrackN Binary
# ------------------------------------------------------------------------------
echo "==> [2/6] Compiling NuTrackN binary (${ARCH})..."
cd "${NUTRACKN_DIR}"
ROOT_CFLAGS="$(root-config --cflags 2>/dev/null || echo '-std=c++20')"
MACOS_MAJOR="$(sw_vers -productVersion 2>/dev/null | cut -d. -f1 || echo '14')"
"${QMAKE_BIN}" nutrackn.pro -spec macx-clang \
    "CONFIG+=sdk_no_version_check" \
    "CONFIG-=app_bundle" \
    "CONFIG+=c++17" \
    "CONFIG+=c++20" \
    "QMAKE_MACOSX_DEPLOYMENT_TARGET=${MACOS_MAJOR}.0" \
    "QMAKE_CXXFLAGS_CXX17=-std=c++20" \
    "QMAKE_CXXFLAGS_CXX1Z=-std=c++20" \
    "QMAKE_CXXFLAGS+=-std=c++20 ${ROOT_CFLAGS}"

# Enforce -std=c++20 across the generated Makefile, replacing any old C++17/C++14/C++11/C++98 defaults injected by Qt mkspecs
if [ -f Makefile ]; then
    sed -i.bak -E 's/-std=(c\+\+11|gnu\+\+11|c\+\+14|gnu\+\+14|c\+\+1y|gnu\+\+1y|c\+\+17|gnu\+\+17|c\+\+1z|gnu\+\+1z|gnu\+\+98|c\+\+98)/-std=c++20/g' Makefile
    sed -i.bak2 -E "s/-mmacosx-version-min=[0-9.]+/-mmacosx-version-min=${MACOS_MAJOR}.0/g" Makefile
fi

make clean && make -j"$(sysctl -n hw.ncpu || echo 4)"

COMPILED_BIN=""
if [ -f "${NUTRACKN_DIR}/nutrackn" ]; then
    COMPILED_BIN="${NUTRACKN_DIR}/nutrackn"
elif [ -f "${NUTRACKN_DIR}/nutrackn.app/Contents/MacOS/nutrackn" ]; then
    COMPILED_BIN="${NUTRACKN_DIR}/nutrackn.app/Contents/MacOS/nutrackn"
fi

if [ -z "${COMPILED_BIN}" ]; then
    echo "[-] Error: Compilation failed. Binary not found." >&2
    exit 1
fi
echo "    ✓ Native compilation successful (${COMPILED_BIN})."

# ------------------------------------------------------------------------------
# 3. Assemble NuTrackN.app Bundle Structure
# ------------------------------------------------------------------------------
echo "==> [3/6] Assembling native NuTrackN.app bundle..."
rm -rf "${APP_BUNDLE}"
mkdir -p "${APP_BUNDLE}/Contents/MacOS"
mkdir -p "${APP_BUNDLE}/Contents/Resources/root"
mkdir -p "${APP_BUNDLE}/Contents/Frameworks"
mkdir -p "${APP_BUNDLE}/Contents/PlugIns"
mkdir -p "${DIST_DIR}"

# Place compiled Mach-O binary at Contents/MacOS/nutrackn first so macdeployqt can inspect it
cp -a "${COMPILED_BIN}" "${APP_BUNDLE}/Contents/MacOS/nutrackn"
chmod +x "${APP_BUNDLE}/Contents/MacOS/nutrackn"

# Copy Info.plist
cp -a "${SCRIPT_DIR}/Info.plist" "${APP_BUNDLE}/Contents/Info.plist"

# Copy / Generate Apple ICNS
if [ ! -f "${SCRIPT_DIR}/NuTrackN.icns" ]; then
    python3 "${SCRIPT_DIR}/generate_icns.py" || true
fi
if [ -f "${SCRIPT_DIR}/NuTrackN.icns" ]; then
    cp -a "${SCRIPT_DIR}/NuTrackN.icns" "${APP_BUNDLE}/Contents/Resources/NuTrackN.icns"
fi

# ROOT is relocatable: it locates its headers, etc/ and .pcm modules RELATIVE to libCore's directory,
# using the same layout it was installed with (Homebrew: lib/root, include/root, etc/root, share/root/fonts).
# ROOTSYS / ROOT_INCLUDE_PATH do not override this, so the bundle must reproduce that layout exactly.
# Everything ROOT-related therefore lives under Contents/Resources/root/<same relative paths as the install>.
realdir() { (cd "$1" 2>/dev/null && pwd -P) || true; }
relpath() { python3 -c 'import os,sys; print(os.path.relpath(sys.argv[1], sys.argv[2]))' "$1" "$2"; }
ROOT_PREFIX_REAL="$(realdir "$(root-config --prefix 2>/dev/null || echo "${ROOTSYS}")")"
ROOT_LIBDIR="$(root-config --libdir 2>/dev/null || echo "${ROOTSYS}/lib")"
[ ! -d "${ROOT_LIBDIR}" ] && [ -d "${ROOTSYS}/lib/root" ] && ROOT_LIBDIR="${ROOTSYS}/lib/root"
ROOT_ETCDIR="$(root-config --etcdir 2>/dev/null || echo "${ROOTSYS}/etc")"
[ ! -d "${ROOT_ETCDIR}" ] && [ -d "${ROOTSYS}/etc/root" ] && ROOT_ETCDIR="${ROOTSYS}/etc/root"
ROOT_INCDIR="$(root-config --incdir 2>/dev/null || echo "${ROOTSYS}/include")"
[ ! -d "${ROOT_INCDIR}" ] && [ -d "${ROOTSYS}/include/root" ] && ROOT_INCDIR="${ROOTSYS}/include/root"
ROOT_FONTSDIR="${ROOTSYS}/fonts"
[ ! -d "${ROOT_FONTSDIR}" ] && [ -d "${ROOTSYS}/share/root/fonts" ] && ROOT_FONTSDIR="${ROOTSYS}/share/root/fonts"
ROOT_ICONSDIR="${ROOTSYS}/icons"
[ ! -d "${ROOT_ICONSDIR}" ] && [ -d "${ROOTSYS}/share/root/icons" ] && ROOT_ICONSDIR="${ROOTSYS}/share/root/icons"

BUNDLE_ROOT="${APP_BUNDLE}/Contents/Resources/root"
# Map an installed ROOT directory to its place in the bundle (fallback: <default> when outside the prefix)
bundle_root_dir() {
    local real rel
    real="$(realdir "$1")"
    if [ -n "${real}" ] && [ -n "${ROOT_PREFIX_REAL}" ]; then
        rel="$(relpath "${real}" "${ROOT_PREFIX_REAL}")"
        case "${rel}" in ..*|/*) rel="$2" ;; esac
    else
        rel="$2"
    fi
    echo "${BUNDLE_ROOT}/${rel}"
}
B_LIB="$(bundle_root_dir "${ROOT_LIBDIR}" lib)"
B_ETC="$(bundle_root_dir "${ROOT_ETCDIR}" etc)"
B_INC="$(bundle_root_dir "${ROOT_INCDIR}" include)"
B_FONTS="$(bundle_root_dir "${ROOT_FONTSDIR}" fonts)"
B_ICONS="$(bundle_root_dir "${ROOT_ICONSDIR}" icons)"
echo "    ROOT layout in bundle: lib=${B_LIB#${APP_BUNDLE}/} include=${B_INC#${APP_BUNDLE}/} etc=${B_ETC#${APP_BUNDLE}/}"
mkdir -p "${B_LIB}"

# Copy ROOT runtime data (etc/, fonts/, icons/, include/) and prune unused subsystems
if [ -d "${ROOT_ETCDIR}" ]; then
    mkdir -p "${B_ETC}"
    cp -a "${ROOT_ETCDIR}/"* "${B_ETC}/" 2>/dev/null || true
    rm -rf "${B_ETC}/notebook" "${B_ETC}/proof" "${B_ETC}/html" "${B_ETC}/http" \
           "${B_ETC}/daemons" "${B_ETC}/vmc" "${B_ETC}/pdg_table.txt" "${B_ETC}/RadioNuclides.txt" 2>/dev/null || true
fi
if [ -d "${ROOT_FONTSDIR}" ]; then
    mkdir -p "${B_FONTS}"
    cp -a "${ROOT_FONTSDIR}/"* "${B_FONTS}/" 2>/dev/null || true
    rm -f "${B_FONTS}/DroidSansFallback.ttf" "${B_FONTS}/FreeSerif"*.otf "${B_FONTS}/FreeMono"*.otf \
          "${B_FONTS}/BlackChancery.ttf" "${B_FONTS}/comic"*.ttf "${B_FONTS}/impact.ttf" \
          "${B_FONTS}/webdings.ttf" "${B_FONTS}/wingding.ttf" 2>/dev/null || true
fi
if [ -d "${ROOT_ICONSDIR}" ]; then
    mkdir -p "${B_ICONS}"
    cp -a "${ROOT_ICONSDIR}/"* "${B_ICONS}/" 2>/dev/null || true
fi
# Headers are copied in full (as in the Linux AppImage): ROOT.modulemap and the headers behind every
# module that Cling may import must be present, or Cling aborts with "module map file ... not found".
if [ -d "${ROOT_INCDIR}" ]; then
    mkdir -p "${B_INC}"
    cp -a "${ROOT_INCDIR}/"* "${B_INC}/" 2>/dev/null || true
fi

# ------------------------------------------------------------------------------
# 4. Deploy Qt Frameworks & ROOT Dynamic Libraries
# ------------------------------------------------------------------------------
echo "==> [4/6] Deploying Qt5 frameworks & slimmed CERN ROOT dynamic libraries..."

# Run macdeployqt while Contents/MacOS/nutrackn is the real Mach-O binary
if [ -x "${MACDEPLOYQT_BIN}" ]; then
    echo "    Running macdeployqt..."
    "${MACDEPLOYQT_BIN}" "${APP_BUNDLE}" -always-overwrite 2>&1 || true
fi

# Move deployed Mach-O binary to nutrackn_bin and install wrapper launcher at nutrackn
mv -f "${APP_BUNDLE}/Contents/MacOS/nutrackn" "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin"
cp -a "${SCRIPT_DIR}/nutrackn_launcher" "${APP_BUNDLE}/Contents/MacOS/nutrackn"
chmod +x "${APP_BUNDLE}/Contents/MacOS/nutrackn" "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin"

# Copy essential CERN ROOT libraries next to ALL of ROOT's Cling modules (.pcm, modules.idx), exactly
# as in the ROOT install (and the Linux AppImage): modules import each other, and _rdict.pcm files are
# looked up next to their library. Non-ROOT dependencies (Homebrew dylibs) go to Contents/Frameworks.
if [ -d "${ROOT_LIBDIR}" ]; then
    echo "    Bundling essential ROOT libraries and all Cling modules from ${ROOT_LIBDIR}..."
    ROOT_ESSENTIAL_MODULES=(
        Core Cling RIO Thread Imt Rint
        MathCore Matrix Minuit Minuit2 Fumili Physics
        Hist HistPainter Spectrum SpectrumPainter
        Graf Graf3d Gpad Postscript ASImage ASImageGui
        GQuartz GCocoa GX11 GX11TTF Gui Ged FitPanel Tree Net
    )
    for mod in "${ROOT_ESSENTIAL_MODULES[@]}"; do
        cp -a "${ROOT_LIBDIR}/lib${mod}.dylib"* "${B_LIB}/" 2>/dev/null || true
        cp -a "${ROOT_LIBDIR}/lib${mod}.so"* "${B_LIB}/" 2>/dev/null || true
    done
    find "${ROOT_LIBDIR}" -maxdepth 1 \( -name "*.pcm" -o -name "*.idx" -o -name "*.modulemap" \) \
        -exec cp -a {} "${B_LIB}/" \;
    echo "    ✓ $(find "${B_LIB}" -maxdepth 1 -name '*.pcm' | wc -l | tr -d ' ') Cling module files bundled"

    # macdeployqt may have copied ROOT libraries into Contents/Frameworks. A ROOT library loaded from
    # there would make ROOT look for its headers/modules relative to Frameworks, so keep only one copy,
    # in the ROOT lib dir.
    while IFS= read -r -d '' f; do
        name="$(basename "${f}")"
        if [ -e "${ROOT_LIBDIR}/${name}" ]; then
            if [ -e "${B_LIB}/${name}" ]; then rm -f "${f}"; else mv -f "${f}" "${B_LIB}/${name}"; fi
            echo "      moved ROOT library ${name} out of Frameworks"
        fi
    done < <(find "${APP_BUNDLE}/Contents/Frameworks" -maxdepth 1 \( -name "*.so" -o -name "*.dylib" \) -print0)
fi

# Ensure libssh2 is bundled in Frameworks if not already copied by macdeployqt
LIBSSH2_PREFIX="$(brew --prefix libssh2 2>/dev/null || echo '/opt/homebrew/opt/libssh2')"
if [ -d "${LIBSSH2_PREFIX}/lib" ]; then
    cp -a "${LIBSSH2_PREFIX}/lib/libssh2"*.dylib "${APP_BUNDLE}/Contents/Frameworks/" 2>/dev/null || true
fi

# Pull in every library the bundled binaries still need (dependency closure via otool -L):
# ROOT libraries the module list above missed (e.g. libImt -> libMultiProc) go next to the other ROOT
# libraries; Homebrew libraries (tbb, lz4, brotli, ...), which end users do not have, go to Frameworks.
# Qt frameworks are left to macdeployqt.
FW_DIR="${APP_BUNDLE}/Contents/Frameworks"
BREW_PREFIX="$(brew --prefix 2>/dev/null || echo /opt/homebrew)"
list_bundle_binaries() {
    find "${FW_DIR}" "${B_LIB}" -maxdepth 1 -type f \( -name "*.dylib" -o -name "*.so" \) -print0
    printf '%s\0' "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin"
}
is_bundled() { [ -e "${FW_DIR}/$1" ] || [ -e "${B_LIB}/$1" ]; }
echo "    Resolving remaining library dependencies..."
added=1
while [ "${added}" -eq 1 ]; do
    added=0
    while IFS= read -r -d '' bin; do
        while IFS= read -r dep; do
            case "${dep}" in *.framework/*) continue ;; esac
            name="$(basename "${dep}")"
            if is_bundled "${name}"; then continue; fi
            src=""; dest=""
            if [ -e "${ROOT_LIBDIR}/${name}" ]; then
                case "${dep}" in @rpath/*|@loader_path/*|@executable_path/*|/opt/homebrew/*|/usr/local/*)
                    src="${ROOT_LIBDIR}/${name}"; dest="${B_LIB}" ;; esac
            else
                case "${dep}" in
                    @rpath/*|@loader_path/*|@executable_path/*)
                        if [ -e "${BREW_PREFIX}/lib/${name}" ]; then src="${BREW_PREFIX}/lib/${name}"; dest="${FW_DIR}"; fi ;;
                    /opt/homebrew/*|/usr/local/*)
                        if [ -e "${dep}" ]; then src="${dep}"; dest="${FW_DIR}"; fi ;;
                esac
            fi
            if [ -z "${src}" ]; then continue; fi
            echo "      + ${name} (needed by $(basename "${bin}"))"
            cp -L "${src}" "${dest}/${name}"
            chmod u+w "${dest}/${name}"
            added=1
        done < <(otool -L "${bin}" | tail -n +2 | awk '{print $1}')
    done < <(list_bundle_binaries)
done

# Ensure all copied binaries/frameworks are user-writable before install_name_tool / strip / codesign
find "${APP_BUNDLE}/Contents/MacOS" "${FW_DIR}" "${APP_BUNDLE}/Contents/PlugIns" "${B_LIB}" -type f -exec chmod u+w {} + 2>/dev/null || true

# Rewrite load paths so the bundle never reaches back into Homebrew or the build machine:
#  - absolute Homebrew references -> @rpath/<name>
#  - LC_RPATH entries pointing into Homebrew / the ROOT install are removed
#  - every binary gets rpaths to Contents/Frameworks and to the bundled ROOT lib dir
echo "    Configuring Mach-O @rpath library references..."
REL_LIB_FROM_MACOS="$(relpath "${B_LIB}" "${APP_BUNDLE}/Contents/MacOS")"
REL_FW_FROM_LIB="$(relpath "${FW_DIR}" "${B_LIB}")"
REL_LIB_FROM_FW="$(relpath "${B_LIB}" "${FW_DIR}")"
list_rpaths() { otool -l "$1" | awk '$1=="cmd" && $2=="LC_RPATH" {getline; getline; print $2}'; }
while IFS= read -r -d '' bin; do
    codesign --remove-signature "${bin}" 2>/dev/null || true
    while IFS= read -r dep; do
        case "${dep}" in *.framework/*) continue ;; /opt/homebrew/*|/usr/local/*) ;; *) continue ;; esac
        name="$(basename "${dep}")"
        if is_bundled "${name}"; then
            install_name_tool -change "${dep}" "@rpath/${name}" "${bin}" 2>/dev/null || true
        fi
    done < <(otool -L "${bin}" | tail -n +2 | awk '{print $1}')
    while IFS= read -r rp; do
        case "${rp}" in /opt/homebrew/*|/usr/local/*|"${ROOTSYS}"*|"${ROOT_PREFIX_REAL}"*)
            install_name_tool -delete_rpath "${rp}" "${bin}" 2>/dev/null || true ;; esac
    done < <(list_rpaths "${bin}")
    case "${bin}" in
        */Contents/MacOS/*)
            install_name_tool -add_rpath "@executable_path/../Frameworks" "${bin}" 2>/dev/null || true
            install_name_tool -add_rpath "@executable_path/${REL_LIB_FROM_MACOS}" "${bin}" 2>/dev/null || true ;;
        "${B_LIB}"/*)
            install_name_tool -id "@rpath/$(basename "${bin}")" "${bin}" 2>/dev/null || true
            install_name_tool -add_rpath "@loader_path" "${bin}" 2>/dev/null || true
            install_name_tool -add_rpath "@loader_path/${REL_FW_FROM_LIB}" "${bin}" 2>/dev/null || true ;;
        *)
            install_name_tool -id "@rpath/$(basename "${bin}")" "${bin}" 2>/dev/null || true
            install_name_tool -add_rpath "@loader_path" "${bin}" 2>/dev/null || true
            install_name_tool -add_rpath "@loader_path/${REL_LIB_FROM_FW}" "${bin}" 2>/dev/null || true ;;
    esac
done < <(list_bundle_binaries)

# Strip local debug symbols to reduce bundle size
if command -v strip >/dev/null 2>&1; then
    echo "    Stripping local debug symbols from Mach-O binaries..."
    strip -x "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin" 2>/dev/null || true
    find "${FW_DIR}" "${B_LIB}" -maxdepth 1 -type f \( -name "*.dylib" -o -name "*.so" \) -exec strip -x {} + 2>/dev/null || true
fi

# Re-sign the application bundle inside-out (mandatory on Apple Silicon arm64 after install_name_tool / strip)
if command -v codesign >/dev/null 2>&1; then
    echo "    Applying ad-hoc code signatures inside-out to NuTrackN.app..."
    # 1. Loose dylibs/so in PlugIns, Frameworks and Resources/root (regular files only)
    while IFS= read -r -d '' bin; do
        codesign --force --sign - "$bin"
    done < <(find "${APP_BUNDLE}/Contents/PlugIns" "${APP_BUNDLE}/Contents/Frameworks" "${BUNDLE_ROOT}" -type f \( -name "*.dylib" -o -name "*.so" \) -print0)

    # 2. Qt frameworks
    while IFS= read -r -d '' fw; do
        codesign --force --deep --sign - "$fw"
    done < <(find "${APP_BUNDLE}/Contents/Frameworks" -maxdepth 1 -name "*.framework" -print0)

    # 3. Real Mach-O executable (CFBundleExecutable is the shell wrapper nutrackn)
    codesign --force --sign - "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin"

    # 4. Outer .app bundle
    codesign --force --sign - "${APP_BUNDLE}"

    echo "    Verifying ad-hoc code signatures..."
    codesign --verify --deep --strict --verbose=2 "${APP_BUNDLE}"
    codesign --verify --strict --verbose=2 "${APP_BUNDLE}/Contents/MacOS/nutrackn_bin"
fi

# ------------------------------------------------------------------------------
# 5. Create Drag-and-Drop DMG Disk Image
# ------------------------------------------------------------------------------
echo "==> [5/6] Generating drag-and-drop .dmg disk image..."

DMG_NAME="NuTrackN-macOS-${ARCH}.dmg"
OUTPUT_DMG="${DIST_DIR}/${DMG_NAME}"
DMG_STAGE="${BUILD_DIR}/dmg_stage"

rm -rf "${DMG_STAGE}" "${OUTPUT_DMG}"
mkdir -p "${DMG_STAGE}"

# Copy App bundle (preserving symlinks & code signatures) and create /Applications shortcut
ditto "${APP_BUNDLE}" "${DMG_STAGE}/NuTrackN.app"
ln -s "/Applications" "${DMG_STAGE}/Applications"

# Create disk image
hdiutil create \
    -volname "NuTrackN" \
    -srcfolder "${DMG_STAGE}" \
    -ov \
    -format UDZO \
    "${OUTPUT_DMG}"

# ------------------------------------------------------------------------------
# 6. Summary
# ------------------------------------------------------------------------------
echo ""
echo "======================================================================"
echo "    🎉 macOS DMG Built Successfully!                                  "
echo "======================================================================"
echo "    Output File: ${OUTPUT_DMG}"
echo "    Architecture: ${ARCH}"
echo ""
echo "    Users can double-click the DMG and drag NuTrackN.app into Applications!"
echo "======================================================================"
