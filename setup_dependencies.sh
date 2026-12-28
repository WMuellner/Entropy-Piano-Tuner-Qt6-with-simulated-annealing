#!/bin/sh
# Fetches the libraries that are not part of this repository (Linux, macOS).
# Existing folders are left untouched; delete a folder to fetch it again.
set -e
cd "$(dirname "$0")"

fetch() {
    if [ -e "$2" ] && [ -n "$(ls -A "$2")" ]; then
        echo "$2 already exists, skipped"
    else
        git clone "$1" "$2"
        git -C "$2" checkout --quiet "$3"
    fi
}

fetch https://github.com/libuv/libuv.git  thirdparty/libuv/libuv c8a373c729b4c9392e0e14fc53cd6b67b3051ab9
fetch https://github.com/opencor/qwt.git  thirdparty/qwt-lib     61afb7317ee3283f22dee78143cc6b3f2593f8e3
fetch https://gitlab.com/tp3/tp3log.git   thirdparty/tp3log      ed43ccfa4dde6136dbd4d48a554ead4953d25585
fetch https://gitlab.com/tp3/qtmidi.git   qtmidi                 3ac5ac2416dadc8de0d6197972562732118dc2e8

# project file for building Qwt as part of this project
cp thirdparty/qwt-lib-pro/qwt-lib.pro thirdparty/qwt-lib/qwt-lib.pro
