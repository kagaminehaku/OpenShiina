#!/usr/bin/env bash
# Packages a published macOS directory into a signed .app bundle:
#   tools/package-macos.sh <publish-dir> <out-app> <app-name> <executable> <bundle-id> <version> <icns>
set -euo pipefail

publish_dir="$1"
app_dir="$2"
app_name="$3"
executable="$4"
bundle_id="$5"
version="$6"
icns_path="$7"

# CFBundleVersion requires dotted numeric components (strip -dev / prerelease suffix)
short_version="${version%%-*}"
[ -n "$short_version" ] || short_version="0.0.0"

rm -rf "$app_dir"
mkdir -p "$app_dir/Contents/MacOS" "$app_dir/Contents/Resources"

cp -R "$publish_dir"/. "$app_dir/Contents/MacOS/"
rm -f "$app_dir/Contents/MacOS/"*.pdb "$app_dir/Contents/MacOS/"*.dsym
chmod +x "$app_dir/Contents/MacOS/$executable"

if [ -f "$icns_path" ]; then
  cp "$icns_path" "$app_dir/Contents/Resources/icon.icns"
fi

cat > "$app_dir/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleDevelopmentRegion</key>
  <string>en</string>
  <key>CFBundleDisplayName</key>
  <string>${app_name}</string>
  <key>CFBundleExecutable</key>
  <string>${executable}</string>
  <key>CFBundleIconFile</key>
  <string>icon.icns</string>
  <key>CFBundleIdentifier</key>
  <string>${bundle_id}</string>
  <key>CFBundleInfoDictionaryVersion</key>
  <string>6.0</string>
  <key>CFBundleName</key>
  <string>${app_name}</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>CFBundleShortVersionString</key>
  <string>${version}</string>
  <key>CFBundleVersion</key>
  <string>${short_version}</string>
  <key>LSMinimumSystemVersion</key>
  <string>13.3</string>
  <key>NSHighResolutionCapable</key>
  <true/>
  <key>NSSupportsAutomaticGraphicsSwitching</key>
  <true/>
</dict>
</plist>
EOF

# Ad-hoc sign every nested dylib/executable and then the bundle itself (required on Apple Silicon)
if command -v codesign >/dev/null 2>&1; then
  # The signatures the dylibs came with taken off first: .NET's libclrgc.dylib carries one that
  # codesign will not replace ("timestamps differ by 182 seconds"); ad-hoc, no secure timestamp
  find "$app_dir/Contents/MacOS" -type f -name '*.dylib' -exec codesign --remove-signature {} \;
  find "$app_dir/Contents/MacOS" -type f -name '*.dylib' -exec codesign --force --timestamp=none --sign - {} +
  codesign --force --deep --timestamp=none --sign - "$app_dir"
fi
