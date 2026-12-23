#!/bin/bash
set -euo pipefail

if [[ $# -lt 1 ]]; then
    echo "Usage: $0 <PKGBUILD path or empty> [assume-installed package ...]" >&2
    exit 2
fi

pkgbuild=$1
shift
assume_installed=("$@")

depends=()
makedepends=()
checkdepends=()
if [[ -n $pkgbuild ]]; then
    # PKGBUILD files only define variables and functions at source time. They
    # may reference unset optional environment variables such as
    # BUILD_BEFORE_TAGGING, so relax nounset while sourcing them.
    set +eu
    source "$pkgbuild"
    source_status=$?
    set -euo pipefail
    if [[ $source_status -ne 0 ]]; then
        echo "Unable to source $pkgbuild" >&2
        exit "$source_status"
    fi
fi

extra_packages=()
if [[ -n ${EXTRA_PACKAGES:-} ]]; then
    read -r -a extra_packages <<< "$EXTRA_PACKAGES"
fi

# These are the generic tools used by the workflow itself, not project-specific
# dependencies. Project-specific dependencies come from the PKGBUILD arrays.
packages=(
    "${depends[@]}"
    "${makedepends[@]}"
    "${extra_packages[@]}"
    base-devel cmake curl git go ninja python unzip zip xz
)

if [[ "${INSTALL_CHECKDEPENDS:-false}" == "true" ]]; then
    packages+=("${checkdepends[@]}")
fi

mapfile -t packages < <(
    printf '%s\n' "${packages[@]}" |
        sed '/^[[:space:]]*$/d' |
        sort -u
)

pacman_args=()
declare -A assumed_packages=()
for package in "${assume_installed[@]}"; do
    pacman_args+=(--assume-installed "$package")
    assumed_packages["${package%%=*}"]=1
done

filtered_packages=()
for package in "${packages[@]}"; do
    if [[ -z ${assumed_packages[$package]+x} ]]; then
        filtered_packages+=("$package")
    fi
done

pacman -S --noconfirm --needed "${pacman_args[@]}" "${filtered_packages[@]}"
