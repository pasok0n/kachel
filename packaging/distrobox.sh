#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds Kachel in Distrobox containers, so no build packages end up on the host.
#
#   packaging/distrobox.sh test [fedora|arch|debian|ubuntu ...]   build and test (default: all)
#   packaging/distrobox.sh run DISTRO [FOLDER]                    open a tested build in its container
#   packaging/distrobox.sh install                                build for this system, install to ~/.local
#   packaging/distrobox.sh clean                                  delete the containers and their builds
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
all=(fedora arch debian ubuntu)

die() { echo "error: $*" >&2; exit 1; }

image() { # DISTRO [VERSION]
    case $1 in
        fedora) echo "registry.fedoraproject.org/fedora-toolbox:${2:-45}" ;;
        arch)   echo "quay.io/toolbx/arch-toolbox:latest" ;;
        debian) echo "quay.io/toolbx-images/debian-toolbox:${2:-13}" ;;
        ubuntu) echo "quay.io/toolbx/ubuntu-toolbox:${2:-26.04}" ;;
        *) die "unknown distro '$1', use one of: ${all[*]}" ;;
    esac
}

# Runs inside the container.
build_inside() { # DISTRO BUILD_DIR
    case $1 in
        fedora)
            sudo dnf install -y gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel \
                qt6-qtmultimedia-devel qt6-qtsvg qt6-qtimageformats kf6-kimageformats ;;
        arch)
            sudo pacman -Syu --needed --noconfirm base-devel cmake ninja qt6-base qt6-declarative qt6-svg \
                qt6-multimedia qt6-multimedia-ffmpeg qt6-imageformats kimageformats ;;
        debian|ubuntu)
            sudo apt-get update
            sudo apt-get install -y build-essential cmake ninja-build qt6-base-dev qt6-declarative-dev \
                qt6-multimedia-dev qt6-svg-plugins qt6-image-formats-plugins kimageformat6-plugins \
                qml6-module-qtcore qml6-module-qtmultimedia qml6-module-qtquick-controls qml6-module-qtquick-layouts ;;
    esac
    cmake -S "$root" -B "$2" -G Ninja -DBUILD_TESTING=ON -DCMAKE_INSTALL_PREFIX="$HOME/.local"
    cmake --build "$2"
    ctest --test-dir "$2" --output-on-failure

    # Start it without a window. Still running after 5 seconds (124) means it works.
    local status=0
    QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software timeout 5 "$2/kachel" "$root/packaging" || status=$?
    [ "$status" -eq 124 ] || die "kachel didn't start (exit code $status)"
}

build() { # CONTAINER DISTRO IMAGE
    distrobox create --yes --name "$1" --image "$3"
    distrobox enter "$1" -- "$root/packaging/distrobox.sh" build-inside "$2" "$root/build/$1"
}

test_distros() {
    [ $# -gt 0 ] || set -- "${all[@]}"
    local distro results=() failed=0
    for distro in "$@"; do image "$distro" >/dev/null; done
    for distro in "$@"; do
        echo "=== $distro"
        # In its own process, because set -e has no effect inside a condition.
        if "$root/packaging/distrobox.sh" build-one "$distro"; then
            results+=("ok      $distro")
        else
            results+=("FAILED  $distro")
            failed=1
        fi
    done
    echo
    printf '%s\n' "${results[@]}"
    return $failed
}

install_host() {
    local distro="" version="" word runtime
    # shellcheck disable=SC1091
    . "${OS_RELEASE:-/etc/os-release}"
    for word in ${ID:-} ${ID_LIKE:-}; do
        case $word in fedora|arch|debian|ubuntu) distro=$word; break ;; esac
    done
    [ -n "$distro" ] || die "no matching container for ${PRETTY_NAME:-this system}"
    # Derivatives have version numbers of their own, so only trust the original's.
    if [ "$distro" = "${ID:-}" ]; then
        version=${VERSION_ID:-}
    elif [ "$distro" != arch ]; then
        die "${PRETTY_NAME:-this system} is based on $distro, but the matching version is unknown"
    fi

    build kachel-host "$distro" "$(image "$distro" "$version")"
    distrobox enter kachel-host -- cmake --install "$root/build/kachel-host"

    case $distro in
        fedora) runtime="sudo dnf install qt6-qtbase-gui qt6-qtdeclarative qt6-qtmultimedia qt6-qtsvg qt6-qtimageformats kf6-kimageformats" ;;
        arch)   runtime="sudo pacman -S --needed qt6-base qt6-declarative qt6-svg qt6-multimedia qt6-multimedia-ffmpeg qt6-imageformats kimageformats" ;;
        *)      runtime="sudo apt install libqt6concurrent6 libqt6widgets6 libqt6quickcontrols2-6 qt6-svg-plugins qt6-image-formats-plugins kimageformat6-plugins qml6-module-qtcore qml6-module-qtmultimedia qml6-module-qtquick-controls qml6-module-qtquick-layouts" ;;
    esac
    echo
    echo "Installed ~/.local/bin/kachel. It runs without the container, but needs these"
    echo "packages on this system. Most come with Plasma already:"
    echo
    echo "  $runtime"
}

clean() {
    local name
    for name in kachel-host "${all[@]/#/kachel-}"; do
        distrobox rm --force "$name" || true
        rm -rf "${root:?}/build/$name"
    done
}

command=${1:-}
[ $# -eq 0 ] || shift
if [ "$command" != build-inside ] && [ -n "$command" ]; then
    command -v distrobox >/dev/null || die "distrobox is not installed"
fi
case $command in
    test)    test_distros "$@" ;;
    run)     [ $# -gt 0 ] || die "which distro?"
             distro=$1; shift
             distrobox enter "kachel-$distro" -- "$root/build/kachel-$distro/kachel" "$@" ;;
    install) install_host ;;
    clean)   clean ;;
    build-one)    build "kachel-$1" "$1" "$(image "$1")" ;;
    build-inside) build_inside "$@" ;;
    *) sed -n '4,10s/^# \{0,1\}//p' "${BASH_SOURCE[0]}"; exit 1 ;;
esac
