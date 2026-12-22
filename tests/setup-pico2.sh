#!/usr/bin/env bash
# Offline setup integration tests. Run only in a disposable project and HOME.
set -euo pipefail
export scenario=$1
unset _PROJECT_NAME PICO_SDK_PATH PICO_TOOLCHAIN_PATH PICO_TINYUSB_PATH
temp=$(mktemp -d)
trap 'rm -rf -- "$temp"' EXIT
export HOME="$temp/test home"
mkdir -p "$HOME" "$temp/scripts" "$temp/build"
cp "$2"/scripts/{setup,install-pico2,clean} "$temp/scripts/"
cd "$temp"
touch build/keep
echo 'exit 0' > .project_env
root="$HOME/.local/opt/cvm-pico2"
arm=arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi
mkdir -p "$arm/bin"
touch "$arm/bin/nosys.specs"
cat > "$arm/bin/arm-none-eabi-gcc" <<'GCC'
#!/bin/bash
if [[ $1 == -dumpfullversion ]]; then echo 14.2.1; else echo "${0%/*}/nosys.specs"; fi
GCC
touch "$arm/bin"/arm-none-eabi-{g++,objdump,objcopy}
chmod +x "$arm/bin"/arm-none-eabi-*
tar -cJf fixture.tar.xz "$arm"
# Pin this tiny archive in the test copy and exercise real SHA-256 verification.
sed -i "s/^digest=.*/digest=$(sha256sum fixture.tar.xz | cut -d' ' -f1)/" scripts/install-pico2

uname() {
    if [[ $1 == -s ]]; then echo Linux
    elif [[ $scenario == host ]]; then echo aarch64
    else echo x86_64; fi
}
cmake() {
    mkdir -p build
    echo CMAKE_BUILD_TYPE:STRING=Release > build/CMakeCache.txt
}
git() {
    if [[ $1 == clone ]]; then
        echo clone >> downloads
        mkdir -p "$7/external"
        touch "$7/external/pico_sdk_import.cmake" "$7/pico_sdk_init.cmake"
    elif [[ $3 == submodule ]]; then
        mkdir -p "$2/lib/tinyusb"/{hw/bsp/rp2040,src/device}
        touch "$2/lib/tinyusb/src/"{tusb.h,device/usbd.c}
    elif [[ $2 == */tinyusb ]]; then
        echo 86ad6e56c1700e85f1c5678607a762cfe3aa2f47
    elif [[ $scenario == revision ]]; then echo wrong
    else echo a1438dff1d38bd9c65dbd693f0e5db4b9ae91779; fi
}
wget() {
    echo archive >> downloads
    if [[ $scenario == checksum ]]; then echo broken > "$4"
    else cp fixture.tar.xz "$4"; fi
}
export -f git wget uname cmake

reject() {
    if scripts/setup --clean release --install-pico2 <<< "$1" > log 2>&1; then exit 1; fi
    grep -F "$2" log || { cat log; exit 1; }
    [[ -f build/keep && ! -e build/CMakeCache.txt ]]
    ! compgen -G "$root/.install.*" || exit 1
}
case $scenario in
    ordinary)
        scripts/setup release </dev/null
        [[ -f build/CMakeCache.txt && ! -e "$root" && ! -e downloads ]] ;;
    cancel)
        reject no Cancelled
        grep -F 'https://developer.arm.com/' log
        grep -F "$root/pico-sdk" log
        [[ ! -e "$root" && ! -e downloads ]] ;;
    host)
        reject yes 'requires x86-64 Linux'
        [[ ! -e "$root" && ! -e downloads ]] ;;
    custom)
        export PICO_SDK_PATH="$HOME/custom"
        reject yes 'PICO_SDK_PATH is set'
        [[ ! -e "$root" && ! -e downloads ]] ;;
    conflict)
        mkdir -p "$root/pico-sdk"
        touch "$root/pico-sdk/keep"
        reject yes 'No replacement attempted'
        [[ -f "$root/pico-sdk/keep" && ! -e downloads ]] ;;
    revision)
        reject yes 'Unexpected SDK revision'
        [[ $(cat downloads) == clone && ! -e "$root/pico-sdk" ]] ;;
    checksum)
        reject yes 'checksum mismatch'
        [[ ! -e "$root/pico-sdk" && ! -e "$root/$arm" ]] ;;
    install)
        scripts/setup --install-pico2 --clean release <<< yes
        [[ ! -e build/keep && -f build/CMakeCache.txt && -x "$root/$arm/bin/arm-none-eabi-gcc" ]]
        [[ -f "$root/pico-sdk/lib/tinyusb/src/tusb.h" ]]
        scripts/setup --clean release --install-pico2 <<< yes
        [[ $(wc -l < downloads) == 2 ]]
        ! compgen -G "$root/.install.*" || exit 1 ;;
    *) exit 2 ;;
esac
