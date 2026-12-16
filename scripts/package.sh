#!/usr/bin/env bash
# Builds the installer (.pkg) and a .zip from an existing Release build.
#   scripts/package.sh <version> [build dir]
# Optional signing / notarization (all unset = ad-hoc signed, not notarized):
#   SIGN_IDENTITY       Developer ID Application identity (name or SHA-1): signs the app and the AU
#   PKG_SIGN_IDENTITY   Developer ID Installer identity: signs the .pkg
#   APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD   notarize (and staple) the bundles, and the .pkg if signed
set -euo pipefail

VERSION="${1:?usage: package.sh <version> [build dir]}"
BUILD="${2:-build}"
ART="$BUILD/SFMPlayer_artefacts/Release"
APP="$ART/Standalone/SFM Player.app"
AU="$ART/AU/SFM Player.component"
NAME="SFM-Player-$VERSION-macOS"
HERE="$(cd "$(dirname "$0")/.." && pwd)"

[ -d "$APP" ] && [ -d "$AU" ] || { echo "Build first: $APP / $AU missing" >&2; exit 1; }

rm -rf dist pkgroot
mkdir -p dist pkgroot/app pkgroot/au pkgroot/resources
cp -R "$APP" pkgroot/app/
cp -R "$AU" pkgroot/au/

NOTARIZE=false
if [ -n "${SIGN_IDENTITY:-}" ] && [ -n "${APPLE_ID:-}" ] && [ -n "${APPLE_TEAM_ID:-}" ] && [ -n "${APPLE_APP_PASSWORD:-}" ]; then
    NOTARIZE=true
fi

sign() {
    if [ -n "${SIGN_IDENTITY:-}" ]; then
        # hardened runtime + secure timestamp are required for notarization
        codesign --force --options runtime --timestamp --sign "$SIGN_IDENTITY" "$1"
    else
        codesign --force --deep --sign - "$1"   # ad-hoc: consistent bundle signature, no identity
    fi
    codesign --verify --strict --verbose=2 "$1"
}

# notarize <file> : submits to Apple and fails with the log if it isn't accepted
notarize() {
    local out id status
    out=$(xcrun notarytool submit "$1" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" \
                                       --password "$APPLE_APP_PASSWORD" --wait --timeout 30m --output-format json)
    echo "$out"
    id=$(jq -r .id <<<"$out")
    status=$(jq -r .status <<<"$out")
    if [ "$status" != "Accepted" ]; then
        xcrun notarytool log "$id" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" || true
        echo "Notarization failed: $status" >&2
        exit 1
    fi
}

sign "pkgroot/app/SFM Player.app"
sign "pkgroot/au/SFM Player.component"

if $NOTARIZE; then
    echo "Notarizing the app and the Audio Unit..."
    ditto -c -k --keepParent "pkgroot/app/SFM Player.app" pkgroot/notarize-app.zip
    ditto -c -k --keepParent "pkgroot/au/SFM Player.component" pkgroot/notarize-au.zip
    notarize pkgroot/notarize-app.zip
    notarize pkgroot/notarize-au.zip
    rm pkgroot/notarize-*.zip
    # staple the tickets so Gatekeeper accepts them offline, also when copied from the zip
    xcrun stapler staple "pkgroot/app/SFM Player.app"
    xcrun stapler staple "pkgroot/au/SFM Player.component"
    spctl --assess --type execute -vv "pkgroot/app/SFM Player.app"
fi

# component packages; keep the bundles where we put them (not "relocatable")
for part in app au; do
    plist="pkgroot/$part.plist"
    pkgbuild --analyze --root "pkgroot/$part" "$plist" >/dev/null
    plutil -replace 0.BundleIsRelocatable -bool NO "$plist"
    location=/Applications
    [ "$part" = au ] && location=/Library/Audio/Plug-Ins/Components
    pkgbuild --root "pkgroot/$part" --component-plist "$plist" \
             --identifier "com.sfmplayer.drums.$part" --version "$VERSION" \
             --install-location "$location" "pkgroot/$part.pkg" >/dev/null
done

# installer resources: welcome page + licence (AGPLv3 with third-party notices first)
cp "$HERE/packaging/resources/welcome.html" pkgroot/resources/
{ cat "$HERE/THIRD_PARTY_NOTICES.md"; printf '\n\n'; cat "$HERE/LICENSE"; } > pkgroot/resources/license.txt

productsign_args=()
[ -n "${PKG_SIGN_IDENTITY:-}" ] && productsign_args=(--sign "$PKG_SIGN_IDENTITY")
productbuild --distribution "$HERE/packaging/distribution.xml" --package-path pkgroot \
             --resources pkgroot/resources --version "$VERSION" ${productsign_args[@]+"${productsign_args[@]}"} \
             "dist/$NAME.pkg" >/dev/null

if $NOTARIZE && [ -n "${PKG_SIGN_IDENTITY:-}" ]; then
    echo "Notarizing the installer..."
    notarize "dist/$NAME.pkg"
    xcrun stapler staple "dist/$NAME.pkg"
    spctl --assess --type install -vv "dist/$NAME.pkg"
fi

# plain zip for people who prefer to copy the bundles themselves
mkdir -p "pkgroot/zip/$NAME"
cp -R "pkgroot/app/SFM Player.app" "pkgroot/au/SFM Player.component" "pkgroot/zip/$NAME/"
cp "$HERE/README.md" "$HERE/LICENSE" "$HERE/THIRD_PARTY_NOTICES.md" "pkgroot/zip/$NAME/"
(cd pkgroot/zip && ditto -c -k --keepParent "$NAME" "../../dist/$NAME.zip")

(cd dist && shasum -a 256 ./* > SHA256SUMS.txt)
rm -rf pkgroot
ls -lh dist
