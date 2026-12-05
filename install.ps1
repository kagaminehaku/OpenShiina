# Installs OpenShiina (and optionally OpenShiina Tools) from GitHub Releases on Windows.
#
# Usage (PowerShell):
#   irm https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.ps1 | iex
#   & ([scriptblock]::Create((irm https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.ps1))) -Tools
#   & ([scriptblock]::Create((irm https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.ps1))) -Version v0.9.2
#   & ([scriptblock]::Create((irm https://raw.githubusercontent.com/kagaminehaku/OpenShiina/master/install.ps1))) -Uninstall
param(
    [switch]$Tools,
    [string]$Version = "",
    [switch]$Uninstall
)

$ErrorActionPreference = "Stop"
$Repo = "kagaminehaku/OpenShiina"
$StartMenu = Join-Path ([Environment]::GetFolderPath("Programs")) "OpenShiina"

function Get-Arch {
    try {
        $a = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
        if ($a -eq "Arm64") { return "arm64" }
    } catch { }
    if ($env:PROCESSOR_ARCHITECTURE -eq "ARM64" -or $env:PROCESSOR_ARCHITEW6432 -eq "ARM64") {
        return "arm64"
    }
    return "x64"
}

function Add-UserPath([string]$Dir) {
    $current = [Environment]::GetEnvironmentVariable("Path", "User")
    $parts = @()
    if ($current) { $parts = $current -split ";" | Where-Object { $_ -ne "" } }
    if ($parts -notcontains $Dir) {
        [Environment]::SetEnvironmentVariable("Path", (($parts + $Dir) -join ";"), "User")
        if ($env:Path -notlike "*$Dir*") { $env:Path = "$Dir;$env:Path" }
    }
}

function Remove-UserPath([string]$Dir) {
    $current = [Environment]::GetEnvironmentVariable("Path", "User")
    if (-not $current) { return }
    $kept = ($current -split ";" | Where-Object { $_ -ne "" -and $_ -ne $Dir }) -join ";"
    [Environment]::SetEnvironmentVariable("Path", $kept, "User")
}

function New-Shortcut([string]$ShortcutPath, [string]$TargetPath, [string]$WorkDir) {
    $shell = New-Object -ComObject WScript.Shell
    $sc = $shell.CreateShortcut($ShortcutPath)
    $sc.TargetPath = $TargetPath
    $sc.WorkingDirectory = $WorkDir
    $sc.Save()
}

if ($Uninstall) {
    foreach ($name in "OpenShiina", "OpenShiinaTools") {
        $dir = Join-Path $env:LOCALAPPDATA $name
        if (Test-Path $dir) {
            Remove-Item -Recurse -Force $dir
            Write-Host "Removed $dir"
        }
        Remove-UserPath $dir
    }
    if (Test-Path $StartMenu) { Remove-Item -Recurse -Force $StartMenu }
    Write-Host "OpenShiina uninstalled (saves in %AppData%\OpenShiina were kept)."
    exit 0
}

$arch = Get-Arch
if ([string]::IsNullOrWhiteSpace($Version)) {
    $release = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases/latest" -Headers @{ "User-Agent" = "OpenShiina-Installer" }
    $tag = $release.tag_name
} else {
    $tag = if ($Version.StartsWith("v")) { $Version } else { "v$Version" }
}
$ver = $tag.TrimStart("v")

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("openshiina-install-" + [Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force $tmp | Out-Null
try {
    New-Item -ItemType Directory -Force $StartMenu | Out-Null

    function Install-Product([string]$Product, [string]$ExeName, [string]$DisplayName) {
        $asset = "$Product-$ver-windows-$arch.zip"
        $url = "https://github.com/$Repo/releases/download/$tag/$asset"
        $zip = Join-Path $tmp $asset
        $dest = Join-Path $env:LOCALAPPDATA $Product

        Write-Host "Downloading $asset..."
        Invoke-WebRequest -Uri $url -OutFile $zip
        if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
        New-Item -ItemType Directory -Force $dest | Out-Null
        Expand-Archive -Path $zip -DestinationPath $dest -Force

        Add-UserPath $dest
        New-Shortcut (Join-Path $StartMenu "$DisplayName.lnk") (Join-Path $dest $ExeName) $dest
        Write-Host "Installed $DisplayName to $dest"
    }

    Install-Product "OpenShiina" "OpenShiina.exe" "OpenShiina"
    if ($Tools) {
        Install-Product "OpenShiinaTools" "OpenShiinaTools.exe" "OpenShiina Tools"
    }
    Write-Host "Done. Run 'OpenShiina' from a terminal or open it from the Start Menu."
} finally {
    if (Test-Path $tmp) { Remove-Item -Recurse -Force $tmp }
}
