#!/usr/bin/env bash
# Stores the secrets the release workflow needs to sign and notarize macOS builds.
# Run it yourself in Terminal; it prompts for everything, and nothing is echoed or written to disk.
#
# Before running:
#   1. Export your certificates from Keychain Access: My Certificates → select
#      "Developer ID Application: …" (and, to sign the .pkg installer, also
#      "Developer ID Installer: …") → right-click → Export → .p12, with a password of your choice.
#   2. Create an app-specific password at https://account.apple.com → Sign-In and Security →
#      App-Specific Passwords (used only for notarization).
#
# Sets these GitHub Actions secrets on the repository (same names as the other projects):
#   MACOS_CERT_P12 (base64), MACOS_CERT_PASSWORD, APPLE_ID, APPLE_APP_PASSWORD, APPLE_TEAM_ID
# and saves the Apple ID credentials in your login keychain as the notarytool profile
# "sfm-player-notary", for notarizing locally.

set -euo pipefail

command -v gh >/dev/null || { echo "gh (GitHub CLI) is required" >&2; exit 1; }
gh auth status >/dev/null 2>&1 || { echo "Run 'gh auth login' first" >&2; exit 1; }
repo=$(gh repo view --json nameWithOwner --jq .nameWithOwner)
echo "Setting signing and notarization secrets for $repo"

read -r -p "Path to the exported .p12 file: " p12
p12=${p12/#\~/$HOME}
p12=${p12%\"}; p12=${p12#\"}; p12=${p12%\'}; p12=${p12#\'}
[ -f "$p12" ] || { echo "Not found: $p12" >&2; exit 1; }
read -r -s -p "Password of the .p12 file: " p12_password; echo

# Check the password and list the certificates before storing anything.
read_certs() {
    openssl pkcs12 "$@" -in "$p12" -nokeys -passin fd:3 3<<<"$p12_password" 2>/dev/null
}
certs=$(read_certs) || certs=$(read_certs -legacy) || { echo "Could not read the .p12 (wrong password?)" >&2; exit 1; }
subjects=$(openssl crl2pkcs7 -nocrl -certfile /dev/stdin <<<"$certs" | openssl pkcs7 -print_certs -noout | grep '^subject')

app_subject=$(grep "Developer ID Application" <<<"$subjects" || true)
[ -n "$app_subject" ] || { echo "The .p12 does not contain a Developer ID Application certificate:" >&2; echo "$subjects" >&2; exit 1; }
if grep -q "Developer ID Installer" <<<"$subjects"; then
    echo "Found Developer ID Application and Developer ID Installer: the app, the plugin and the .pkg will be signed."
else
    echo "Found Developer ID Application only: the app and plugin will be signed and notarized, the .pkg will not."
    echo "(To sign the installer too, create a Developer ID Installer certificate and export both into one .p12.)"
fi

team_id=$(sed -n 's/.*OU *= *\([A-Z0-9]\{10\}\).*/\1/p' <<<"$app_subject" | head -1)
[ -n "$team_id" ] || read -r -p "Team ID (10 characters): " team_id
echo "Team ID $team_id"

read -r -p "Apple ID (email) of the developer account: " apple_id
read -r -s -p "App-specific password: " app_password; echo

base64 -i "$p12" | gh secret set MACOS_CERT_P12 --repo "$repo"
gh secret set MACOS_CERT_PASSWORD --repo "$repo" <<<"$p12_password"
gh secret set APPLE_ID --repo "$repo" <<<"$apple_id"
gh secret set APPLE_APP_PASSWORD --repo "$repo" <<<"$app_password"
gh secret set APPLE_TEAM_ID --repo "$repo" <<<"$team_id"

xcrun notarytool store-credentials sfm-player-notary \
  --apple-id "$apple_id" --team-id "$team_id" --password "$app_password" >/dev/null \
  && echo "Saved notarytool profile 'sfm-player-notary' in your keychain" \
  || echo "Warning: could not validate the Apple ID credentials with notarytool; check the app-specific password" >&2

echo "Done. Secrets set on $repo:"
gh secret list --repo "$repo"
