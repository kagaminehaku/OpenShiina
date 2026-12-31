#!/usr/bin/env bash
# Packages a published Linux x64 directory into a Debian/Ubuntu .deb package:
#   tools/package-deb.sh <publish-dir> <out-deb> <pkg-name> <executable> <display-name> <version> <icon-png> <summary>
set -euo pipefail

publish_dir="$1"
out_deb="$2"
pkg_name="$3"
executable="$4"
display_name="$5"
version="$6"
icon_png="$7"
summary="$8"

# Debian versions use '~' for prerelease suffixes (e.g. 0.0.0-dev.42 -> 0.0.0~dev.42)
deb_version="${version/-/\~}"

stage="$(mktemp -d)"
chmod 755 "$stage"
trap 'rm -rf "$stage"' EXIT

mkdir -p \
  "$stage/DEBIAN" \
  "$stage/opt/$pkg_name" \
  "$stage/usr/bin" \
  "$stage/usr/share/applications" \
  "$stage/usr/share/icons/hicolor/256x256/apps"

cp -R "$publish_dir"/. "$stage/opt/$pkg_name/"
rm -f "$stage/opt/$pkg_name/"*.pdb
chmod 755 "$stage/opt/$pkg_name/$executable"
ln -s "/opt/$pkg_name/$executable" "$stage/usr/bin/$pkg_name"

if [ -f "$icon_png" ]; then
  install -m 644 "$icon_png" "$stage/usr/share/icons/hicolor/256x256/apps/${pkg_name}.png"
fi

cat > "$stage/usr/share/applications/${pkg_name}.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=${display_name}
Comment=${summary}
Exec=/usr/bin/${pkg_name} %f
Icon=${pkg_name}
Terminal=false
Categories=Game;
EOF
chmod 644 "$stage/usr/share/applications/${pkg_name}.desktop"

installed_kb="$(du -sk "$stage/opt/$pkg_name" | awk '{print $1}')"

cat > "$stage/DEBIAN/control" <<EOF
Package: ${pkg_name}
Version: ${deb_version}
Section: games
Priority: optional
Architecture: amd64
Installed-Size: ${installed_kb}
Maintainer: kagaminehaku <blomaway@gmail.com>
Homepage: https://github.com/kagaminehaku/OpenShiina
Depends: libc6, libfontconfig1, libfreetype6, libgcc-s1, libice6, libsm6, libstdc++6, libx11-6
Recommends: fonts-noto-cjk | fonts-ipafont-gothic, libvulkan1
Description: ${summary}
 Unofficial, open-source player and tools for visual novels made with the
 ShiinaRio engine.
EOF
chmod 644 "$stage/DEBIAN/control"

mkdir -p "$(dirname "$out_deb")"
dpkg-deb --build --root-owner-group "$stage" "$out_deb"
