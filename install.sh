#!/bin/sh
# Installs OpenShiina (and optionally OpenShiina Tools) from GitHub Releases on macOS and Linux.
#
# Usage:
#   curl -fsSL https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.sh | sh
#   curl -fsSL https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.sh | sh -s -- --tools
#   curl -fsSL https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.sh | sh -s -- --version v0.9.2
#   curl -fsSL https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.sh | sh -s -- --uninstall
set -eu

REPO="kagaminehaku/OpenShiina"
INSTALL_TOOLS=0
UNINSTALL=0
VERSION=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --tools)
            INSTALL_TOOLS=1
            ;;
        --uninstall)
            UNINSTALL=1
            ;;
        --version)
            shift
            [ "$#" -gt 0 ] || { echo "Missing value for --version" >&2; exit 1; }
            VERSION="$1"
            ;;
        --version=*)
            VERSION="${1#--version=}"
            ;;
        -h|--help)
            cat <<'EOF'
Usage: install.sh [--tools] [--version <tag>] [--uninstall]
  --tools            Also install OpenShiina Tools
  --version <tag>    Install a specific release tag (default: latest)
  --uninstall        Remove OpenShiina (saves in your user data folder are kept)
EOF
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
    shift
done

OS="$(uname -s)"
ARCH_RAW="$(uname -m)"
case "$ARCH_RAW" in
    x86_64|amd64) ARCH="x64" ;;
    arm64|aarch64) ARCH="arm64" ;;
    *)
        echo "Unsupported CPU architecture: $ARCH_RAW" >&2
        exit 1
        ;;
esac

if [ "$UNINSTALL" -eq 1 ]; then
    case "$OS" in
        Darwin)
            for dir in "${OPENSHIINA_INSTALL_DIR:-}" "/Applications" "$HOME/Applications"; do
                [ -n "$dir" ] || continue
                for app in "OpenShiina.app" "OpenShiinaTools.app"; do
                    if [ -d "$dir/$app" ]; then
                        rm -rf "$dir/$app"
                        echo "Removed $dir/$app"
                    fi
                done
            done
            ;;
        Linux)
            if [ "$(id -u)" -eq 0 ]; then
                rm -rf /opt/openshiina /opt/openshiina-tools
                rm -f /usr/local/bin/openshiina /usr/local/bin/openshiina-tools
                rm -f /usr/share/applications/openshiina.desktop /usr/share/applications/openshiina-tools.desktop
                rm -f /usr/share/icons/hicolor/256x256/apps/openshiina.png /usr/share/icons/hicolor/256x256/apps/openshiina-tools.png
            else
                rm -rf "$HOME/.local/share/OpenShiina" "$HOME/.local/share/OpenShiinaTools"
                rm -f "$HOME/.local/bin/openshiina" "$HOME/.local/bin/openshiina-tools"
                rm -f "$HOME/.local/share/applications/openshiina.desktop" "$HOME/.local/share/applications/openshiina-tools.desktop"
                rm -f "$HOME/.local/share/icons/hicolor/256x256/apps/openshiina.png" "$HOME/.local/share/icons/hicolor/256x256/apps/openshiina-tools.png"
            fi
            echo "Removed OpenShiina (saves and settings were kept)."
            ;;
        *)
            echo "Unsupported OS: $OS" >&2
            exit 1
            ;;
    esac
    exit 0
fi

command -v curl >/dev/null 2>&1 || { echo "curl is required." >&2; exit 1; }
command -v tar >/dev/null 2>&1 || { echo "tar is required." >&2; exit 1; }

if [ -z "$VERSION" ]; then
    TAG="$(curl -fsSL "https://api.github.com/repos/$REPO/releases/latest" \
        | sed -n 's/.*"tag_name"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1)"
    [ -n "$TAG" ] || { echo "Could not determine the latest OpenShiina release." >&2; exit 1; }
else
    case "$VERSION" in
        v*) TAG="$VERSION" ;;
        *) TAG="v$VERSION" ;;
    esac
fi
VER="${TAG#v}"

TMPDIR_WORK="$(mktemp -d)"
trap 'rm -rf "$TMPDIR_WORK"' EXIT

install_macos_app() {
    product="$1"
    app_name="$2"
    asset="${product}-${VER}-macos-${ARCH}.tar.gz"
    url="https://github.com/$REPO/releases/download/${TAG}/${asset}"
    if [ -n "${OPENSHIINA_INSTALL_DIR:-}" ]; then
        target_dir="$OPENSHIINA_INSTALL_DIR"
    elif [ -w "/Applications" ]; then
        target_dir="/Applications"
    else
        target_dir="$HOME/Applications"
    fi
    mkdir -p "$target_dir"
    echo "Downloading ${asset}..."
    curl -fsSL -o "$TMPDIR_WORK/$asset" "$url"
    rm -rf "$TMPDIR_WORK/extract"
    mkdir -p "$TMPDIR_WORK/extract"
    tar -xzf "$TMPDIR_WORK/$asset" -C "$TMPDIR_WORK/extract"
    rm -rf "$target_dir/$app_name"
    mv "$TMPDIR_WORK/extract/$app_name" "$target_dir/$app_name"
    xattr -dr com.apple.quarantine "$target_dir/$app_name" 2>/dev/null || true
    echo "Installed $target_dir/$app_name"
}

install_linux_pkg() {
    product="$1"
    bin_name="$2"
    cli_name="$3"
    display_name="$4"
    icon_source="$5"
    asset="${product}-${VER}-linux-x64.tar.gz"
    url="https://github.com/$REPO/releases/download/${TAG}/${asset}"
    if [ "$(id -u)" -eq 0 ]; then
        base_dir="/opt/${cli_name}"
        bin_dir="/usr/local/bin"
        desktop_dir="/usr/share/applications"
        icon_dir="/usr/share/icons/hicolor/256x256/apps"
    else
        base_dir="$HOME/.local/share/${product}"
        bin_dir="$HOME/.local/bin"
        desktop_dir="$HOME/.local/share/applications"
        icon_dir="$HOME/.local/share/icons/hicolor/256x256/apps"
    fi
    mkdir -p "$base_dir" "$bin_dir" "$desktop_dir" "$icon_dir"
    echo "Downloading ${asset}..."
    curl -fsSL -o "$TMPDIR_WORK/$asset" "$url"
    rm -rf "$TMPDIR_WORK/extract"
    mkdir -p "$TMPDIR_WORK/extract"
    tar -xzf "$TMPDIR_WORK/$asset" -C "$TMPDIR_WORK/extract"
    rm -rf "$base_dir"
    mv "$TMPDIR_WORK/extract/$product" "$base_dir"
    chmod +x "$base_dir/$bin_name"
    ln -sf "$base_dir/$bin_name" "$bin_dir/$cli_name"
    # The package has no icon file: the repository's, at the release's tag (without it, the menu's own)
    curl -fsSL -o "$icon_dir/${cli_name}.png" "https://raw.githubusercontent.com/$REPO/$TAG/$icon_source" || rm -f "$icon_dir/${cli_name}.png"
    cat > "$desktop_dir/${cli_name}.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=${display_name}
Exec=${base_dir}/${bin_name} %f
Icon=${cli_name}
Terminal=false
Categories=Game;
EOF
    echo "Installed $base_dir ($bin_dir/$cli_name)"
}

case "$OS" in
    Darwin)
        install_macos_app "OpenShiina" "OpenShiina.app"
        if [ "$INSTALL_TOOLS" -eq 1 ]; then
            install_macos_app "OpenShiinaTools" "OpenShiinaTools.app"
        fi
        echo "Done. Launch with: open -a OpenShiina"
        ;;
    Linux)
        if [ "$ARCH" != "x64" ]; then
            echo "Linux prebuilt releases currently ship for x86_64 only (detected: $ARCH_RAW)." >&2
            exit 1
        fi
        install_linux_pkg "OpenShiina" "OpenShiina" "openshiina" "OpenShiina" src/OpenShiina.App/Resources/icon.png
        if [ "$INSTALL_TOOLS" -eq 1 ]; then
            install_linux_pkg "OpenShiinaTools" "OpenShiinaTools" "openshiina-tools" "OpenShiina Tools" src/OpenShiina.Tools/Resources/icon.png
        fi
        case ":${PATH:-}:" in
            *":$HOME/.local/bin:"*) ;;
            *)
                if [ "$(id -u)" -ne 0 ]; then
                    echo "Note: add \$HOME/.local/bin to your PATH to run 'openshiina' from any terminal."
                fi
                ;;
        esac
        echo "Done. Run: openshiina"
        ;;
    *)
        echo "Unsupported OS: $OS (on Windows, use install.ps1 in PowerShell)." >&2
        exit 1
        ;;
esac
