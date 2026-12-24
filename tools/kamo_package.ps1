# Packages a standalone release build of KAMO for players: the KAMO folder, the portable zip, the installer
# (Inno Setup 6) and SHA256SUMS.txt, all in -OutDir. No ROM, BIOS or save is ever included.
# -AllowStub also packages a build made with kamo_build.ps1 -Stub, to try this script (its files are
# named *-stub; it cannot play).
param(
    [string]$BuildDir = "build-recomp",
    [string]$OutDir = "dist",
    [switch]$AllowStub
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root

$version = (Select-String recomp/CMakeLists.txt -Pattern 'project\(KAMORecomp VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$out = Join-Path $root $OutDir
$pkg = Join-Path $out "KAMO"
$build = Join-Path $root $BuildDir
if (-not (Test-Path "$build\KAMO.exe")) { throw "no KAMO.exe in ${build}: build it first (tools/kamo_build.ps1)" }
if (-not (Select-String "$build\CMakeCache.txt" -Pattern '^CMAKE_CXX_COMPILER:[A-Z]+=C:/msys64/ucrt64/' -Quiet)) {
    throw "$build was not built with MSYS2's UCRT64 toolchain: build it again with tools/kamo_build.ps1"
}
$game = Select-String "$build\CMakeCache.txt" -Pattern '^KAMO_GENERATED_DIR:[A-Z]+=(.+)$' | Select-Object -First 1
$stub = -not $game -or -not (Test-Path (Join-Path $game.Matches[0].Groups[1].Value "recompiled_*.cpp"))
if ($stub -and -not $AllowStub) { throw "$build has no recompiled game: build it with your ROM (tools/kamo_build.ps1 -Rom <file>)" }
$suffix = if ($stub) { "-stub" } else { "" }
if ($stub) { "Packaging a stub build, which cannot play (-AllowStub)." }
if (Test-Path $pkg) { Remove-Item -Recurse -Force $pkg }
New-Item -ItemType Directory -Force "$pkg\assets\fonts", "$pkg\assets\kamo", "$pkg\licenses", "$pkg\third-party" | Out-Null

Copy-Item "$build\KAMO.exe" $pkg
# The build lists the DLLs KAMO.exe needs (recomp/cmake/stage_windows_dlls.cmake). Each one shipped
# needs its license in THIRD_PARTY_NOTICES.md: add it there before adding a DLL here.
$known = "gbarecomp-hqx.dll", "SDL2.dll", "SDL3.dll", "libgcc_s_seh-1.dll", "libiconv-2.dll", "libstdc++-6.dll", "libwinpthread-1.dll"
if (-not (Test-Path "$build\kamo-dlls.txt")) { throw "kamo-dlls.txt is missing from ${build}: build KAMO again with tools/kamo_build.ps1" }
$dlls = @(Get-Content "$build\kamo-dlls.txt" | Where-Object { $_ })
foreach ($needed in "gbarecomp-hqx.dll", "SDL2.dll") {
    if ($dlls -notcontains $needed) { throw "$needed is missing from $build" }
}
$unknown = @($dlls | Where-Object { $known -notcontains $_ })
if ($unknown) { throw "KAMO.exe needs DLLs with no entry in THIRD_PARTY_NOTICES.md yet: $($unknown -join ', ')" }
foreach ($dll in $dlls) { Copy-Item (Join-Path $build $dll) $pkg }
# libiconv (LGPL): its license texts, and where to get the source of exactly this version.
if ($dlls -contains "libiconv-2.dll") {
    $pacman = "C:\msys64\usr\bin\pacman.exe"
    $iconv = if (Test-Path $pacman) { & $pacman -Q mingw-w64-ucrt-x86_64-libiconv }
    if ("$iconv" -notmatch '^mingw-w64-ucrt-x86_64-libiconv (\S+)$') { throw "cannot read the version of libiconv from MSYS2's pacman" }
    $iconvVersion = $Matches[1]
    Copy-Item tools/licenses/LGPL-3.0.txt "$pkg\licenses\libiconv-LGPL-3.0.txt"
    Copy-Item tools/licenses/GPL-3.0.txt "$pkg\licenses\libiconv-GPL-3.0.txt"
    Set-Content "$pkg\licenses\libiconv-SOURCE.txt" @(
        "libiconv-2.dll is GNU libiconv, unmodified, from the MSYS2 package mingw-w64-ucrt-x86_64-libiconv $iconvVersion."
        "SDL3.dll uses it. You may replace it with your own build of the library."
        "Its source, with MSYS2's build files, is mingw-w64-libiconv-$iconvVersion.src.tar.* in"
        "https://repo.msys2.org/mingw/sources/ ; the original source is in https://ftp.gnu.org/gnu/libiconv/")
}
# The HQ2x-HQ4x filters' library (LGPL-2.1-or-later) ships with its complete source: the folder
# gbarecomp-hqx.dll is built from, with its build file, authors and license.
Copy-Item -Recurse external/gbarecomp/third_party/hqx "$pkg\third-party\hqx"
if (-not (Test-Path "$pkg\third-party\hqx\COPYING")) { throw "the hqx source and license are missing from the package" }
Copy-Item "$build\assets\fonts\LatoLatin-Bold.ttf", "$build\assets\fonts\LatoLatin-Regular.ttf" "$pkg\assets\fonts"
Copy-Item assets/logo/kamo-logo.png "$pkg\assets\kamo\logo.png"
Copy-Item assets/icon/kamo-icon.png "$pkg\assets\kamo\icon.png"
Copy-Item -Recurse assets/menu "$pkg\assets\kamo\menu"
Copy-Item recomp/package/README.txt $pkg
Copy-Item recomp/package/recomplauncher.json $pkg

$licenses = @{
    "KAMO-LICENSE.txt"            = "LICENSE"
    "THIRD_PARTY_NOTICES.md"      = "THIRD_PARTY_NOTICES.md"
    "GBARecomp-LICENSE.md"        = "external/gbarecomp/LICENSE"
    "hqx-LICENSE.txt"             = "external/gbarecomp/third_party/hqx/COPYING"
    "arm-recomp-core-LICENSE.txt" = "external/gbarecomp/external/arm-recomp-core/LICENSE"
    "rbengine-LICENSE.txt"        = "external/gbarecomp/external/rbengine/LICENSE"
    "recomp-net-LICENSE.txt"      = "external/gbarecomp/external/recomp-net/LICENSE"
    "recomp-ui-LICENSE.txt"       = "external/recomp-ui/LICENSE"
    "recomp-ui-fonts-NOTICE.md"   = "external/recomp-ui/assets/common/fonts/NOTICE.md"
}
foreach ($name in $licenses.Keys) { Copy-Item $licenses[$name] "$pkg\licenses\$name" }
# libjuice (MPL-2.0) is built into recomp-net for the ICE links; the build fetched its source.
$juice = Join-Path $build "_deps\libjuice-src\LICENSE"
if (-not (Test-Path $juice)) { throw "libjuice's license is missing: build KAMO with RNET_ENABLE_ICE=ON first" }
Copy-Item $juice "$pkg\licenses\libjuice-LICENSE.txt"

# Never ship game content.
$bad = Get-ChildItem $pkg -Recurse -File | Where-Object { $_.Extension -in ".gba", ".bin", ".sav", ".state", ".paired", ".cfg" }
if ($bad) { throw "game or player files in the package: $($bad.FullName -join ', ')" }

$zip = Join-Path $out "KAMO-EU-$version-Windows-x64$suffix.zip"
if (Test-Path $zip) { Remove-Item $zip }
# Files at the top of the zip: RecompLauncher reads recomplauncher.json next to KAMO.exe there.
# Not Compress-Archive: in Windows PowerShell 5.1 it writes "assets\kamo\...", and unzippers that
# follow the zip format then create files with a backslash in their name instead of folders.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::Open($zip, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    $top = (Get-Item $pkg).FullName
    foreach ($file in Get-ChildItem $top -Recurse -File) {
        $entry = $file.FullName.Substring($top.Length + 1).Replace("\", "/")
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $archive, $file.FullName, $entry, [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally { $archive.Dispose() }

$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw "Inno Setup 6 is not installed (winget install JRSoftware.InnoSetup)" }
& $iscc /Q "/DAppVersion=$version" "/DSourceDir=$pkg" "/DOutputDir=$out" "/FKAMO-EU-Setup-$version$suffix" recomp/package/kamo-setup.iss
if ($LASTEXITCODE -ne 0) { throw "installer build failed" }

$files = Get-ChildItem $out -File | Where-Object { $_.Name -like "KAMO-EU-*$version*" -and ($_.Name -like "*-stub.*") -eq $stub }
$files | ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name } |
    Set-Content (Join-Path $out "SHA256SUMS$suffix.txt")
"KAMO $version packaged in $out"
$files | ForEach-Object { "  {0}  {1:N1} MB" -f $_.Name, ($_.Length / 1MB) }
