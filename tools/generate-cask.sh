#!/usr/bin/env bash
# Generates a Homebrew Cask Ruby file from macOS arm64 and x64 release tarballs:
#   tools/generate-cask.sh <cask-token> <product> <app-bundle> <display-name> <version> <arm64-sha256> <x64-sha256> <desc>
set -euo pipefail

token="$1"
product="$2"
app_bundle="$3"
display_name="$4"
version="$5"
sha_arm64="$6"
sha_x64="$7"
desc="$8"

cat <<EOF
cask "${token}" do
  arch arm: "arm64", intel: "x64"

  version "${version}"
  sha256 arm:   "${sha_arm64}",
         intel: "${sha_x64}"

  url "https://github.com/kagaminehaku/OpenShiina/releases/download/v#{version}/${product}-#{version}-macos-#{arch}.tar.gz"
  name "${display_name}"
  desc "${desc}"
  homepage "https://github.com/kagaminehaku/OpenShiina"

  depends_on macos: ">= :ventura"

  app "${app_bundle}"

  postflight do
    system_command "/usr/bin/xattr",
                   args: ["-dr", "com.apple.quarantine", "#{appdir}/${app_bundle}"],
                   sudo: false
  end

  zap trash: [
    "~/Library/Application Support/OpenShiina",
  ]
end
EOF
