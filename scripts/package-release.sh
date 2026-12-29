#!/bin/bash
# Makes a release tarball for the installer (https://borris84.github.io/ampersand/):
#
#   scripts/package-release.sh <version> <arch> <build dir> <out dir>
#
# <out dir>/amp-server-<version>-<arch>.tar.gz holds amp-server-<version>-<arch>/ with:
#   bin/    amp-server, amp-server-rx, amp-server-tgsb and amp-server-kanti (TGSpeechBox
#           and Kanti Tiny, for speech)
#   etc/    amp-server.service, the udev rules for CM108 radio interfaces, tgsb/ (TGSpeechBox's 
#           language packs), kanti/ (Kanti Tiny's licences)
#   VERSION
set -euo pipefail
NAME=amp-server
VERSION=$1
ARCH=$2
BUILD=$(readlink -f "$3")
mkdir -p "$4"
OUT=$(readlink -f "$4")
cd "$(dirname "$0")/.."
DIR="$OUT/$NAME-$VERSION-$ARCH"
rm -rf -- "${DIR:?}"
mkdir -p "$DIR/bin" "$DIR/etc"
install -m 755 "$BUILD/$NAME" "$BUILD/$NAME-rx" "$BUILD/$NAME-tgsb" "$BUILD/$NAME-kanti" "$DIR/bin/"
cp etc/amp-server.service etc/99-cm108-ampersand.rules etc/50-cm108-ampersand.hwdb "$DIR/etc/"
cp -R TGSpeechBox/packs "$DIR/etc/tgsb"
cp TGSpeechBox/LICENSE "$DIR/etc/tgsb/LICENSE"
cp amp-core/src/rnnoise/COPYING "$DIR/LICENSE.rnnoise"
mkdir "$DIR/etc/kanti"
cp kanti-tts/LICENSE kanti-tts/NOTICE kanti-tts/CMUDICT-LICENSE "$DIR/etc/kanti/"
echo "$VERSION" > "$DIR/VERSION"
tar -czf "$OUT/$NAME-$VERSION-$ARCH.tar.gz" -C "$OUT" "$NAME-$VERSION-$ARCH"
rm -rf -- "${DIR:?}"
echo "$OUT/$NAME-$VERSION-$ARCH.tar.gz"
