#!/bin/bash
# SPDX-License-Identifier: BSD-2-Clause-Patent
# Build ErhaiStatus.app for the tablet on a Mac with Xcode: the pinned source, the patches of status/, its own tests, an ad-hoc
# signature. usage: build-status-app.sh OUTPUT [a clone to take the source from]
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
COMMIT=ca105278565a7bbdecfa836737e0003fbe9a3614   # v1.2.0
OUT=${1:?usage: build-status-app.sh OUTPUT [SOURCE]}
FROM=${2:-https://github.com/yzddmr6/ErhaiStatus.git}
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
if [ ! -d "$OUT/source/.git" ]; then git clone -q "$FROM" "$OUT/source"; fi
cd "$OUT/source"
git checkout -q --force --detach "$COMMIT"
git apply --index "$ROOT"/status/*.patch
# A commit of its own, so that the app calls itself a development build and does not offer to replace itself with one without the patch.
git -c user.name=liuqin -c user.email=liuqin@localhost commit -q -m 'Read the battery by IOPMPowerSource, show the draw while plugged in'
export SDK=$(xcrun --sdk macosx --show-sdk-path) CC=$(xcrun -f clang) LD=$(xcrun -f ld) LIPO=$(xcrun -f lipo) ARCHS=arm64
# build.py speaks rcodesign's command line; codesign takes the app, its last word.
printf '#!/bin/bash\nexec codesign --force --sign - "${@: -1}"\n' > "$OUT/sign"; chmod 755 "$OUT/sign"
export SIGNER="'$OUT/sign'"
python3 build.py "$OUT/build"
OUT="$OUT/tests" tests/run
codesign --verify --strict "$OUT/build/ErhaiStatus.app"
echo "STATUS APP DONE: $OUT/build/ErhaiStatus.app"
