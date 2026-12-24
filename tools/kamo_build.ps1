# Builds the recompiled KAMO (KAMO.exe and KAMOViewProbe.exe) with a RAM watchdog.
# The generated game is large: each compile job can take ~2 GB. The build is stopped if free
# physical memory falls below -MinFreeGB, so a build can never exhaust the machine.
# -Rom <file> first builds the recompiler and recompiles your ROM into generated/ (needed once,
# and again after changing recomp/game.toml).
# -Stub is a compile check without a ROM: it links an empty game that cannot play (in build-stub).
# Needs MSYS2's UCRT64 toolchain in C:\msys64 (recomp/README.md).
param([int]$Jobs = 6, [double]$MinFreeGB = 5, [string]$BuildDir = "", [string]$Rom = "", [switch]$Stub)

$ErrorActionPreference = "Stop"
if ($Stub -and $Rom) { "-Rom and -Stub do not go together"; exit 2 }
if (-not $BuildDir) { $BuildDir = if ($Stub) { "build-stub" } else { "build-recomp" } }
if ($Rom) {
    if (-not (Test-Path $Rom -PathType Leaf)) { "ROM not found: $Rom"; exit 2 }
    $Rom = (Resolve-Path $Rom).Path   # relative to the caller's folder, not the repository
}
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$toolchain = "C:\msys64\ucrt64\bin"
if (-not (Test-Path "$toolchain\g++.exe")) {
    "MSYS2's UCRT64 toolchain is not installed: there is no $toolchain\g++.exe."
    "Install MSYS2 (https://www.msys2.org) in C:\msys64, then run in its shell:"
    "  pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,SDL2,zlib}"
    exit 2
}
$env:PATH = "$toolchain;$env:PATH"
# CMake keeps the compiler a build folder was first configured with. If that was another one, start
# the folder again: its objects and DLLs must not be mixed with this toolchain's.
function Get-FreshFlag($dir) {
    if (-not (Test-Path "$dir\CMakeCache.txt")) { return }
    $cached = Select-String "$dir\CMakeCache.txt" -Pattern '^CMAKE_CXX_COMPILER:[A-Z]+=(.+)$'
    if ($cached -and $cached.Matches[0].Groups[1].Value -notlike "$($toolchain.Replace('\', '/'))/*") { "--fresh" }
}
New-Item -ItemType Directory -Force $BuildDir | Out-Null

if ($Rom) {
    $log = "$BuildDir\recompile.log"
    "Building the recompiler (build-gbarecomp) and recompiling the ROM into generated/b8kp..."
    $env:GBARECOMP_CORE = Join-Path $root "build-gbarecomp\gba_recompile.exe"
    $steps = @(
        "cmake $(Get-FreshFlag build-gbarecomp) -S external/gbarecomp -B build-gbarecomp -G Ninja -DCMAKE_BUILD_TYPE=Release",
        "cmake --build build-gbarecomp --target gba_recompile -j $Jobs",
        "python external/gbarecomp/tools/cli.py build --rom `"$Rom`" --output generated/b8kp --config recomp/game.toml --codegen-shards 64 --force"
    )
    Set-Content $log ""
    foreach ($step in $steps) {
        cmd /c "$step >> `"$log`" 2>&1"
        if ($LASTEXITCODE -ne 0) { Get-Content $log -Tail 20; "recompiling failed (log: $log)"; exit 1 }
    }
}

# Always name the game to link, so a stub can never end up in a real build.
if ($Stub) {
    $generated = Join-Path $root "$BuildDir\stub-generated"
    $table = "$generated\dispatch_table.cpp"
    $source = "external\gbarecomp\tools\bios_smoke\dispatch_stub.cpp"   # GBARecomp's empty dispatch table
    New-Item -ItemType Directory -Force $generated | Out-Null
    if (-not (Test-Path $table) -or (Get-FileHash $table).Hash -ne (Get-FileHash $source).Hash) { Copy-Item $source $table }
} else {
    $generated = Join-Path $root "generated\b8kp\generated"
}
$fresh = @(Get-FreshFlag $BuildDir)
if ($fresh) { "$BuildDir was configured with another compiler: building it again from the start" }
cmake @fresh -S recomp -B $BuildDir -G Ninja -DCMAKE_BUILD_TYPE=Release "-DKAMO_GENERATED_DIR=$($generated.Replace('\', '/'))" *> "$BuildDir\configure.log"
if ($LASTEXITCODE -ne 0) { Get-Content "$BuildDir\configure.log" -Tail 20; exit 1 }

$p = Start-Process cmake -ArgumentList "--build $BuildDir --target KAMO KAMOViewProbe -j $Jobs" `
    -NoNewWindow -PassThru -RedirectStandardOutput "$BuildDir\build.log" -RedirectStandardError "$BuildDir\build.err"
$null = $p.Handle   # keep the handle so ExitCode is available after exit
$minSeen = [double]::MaxValue
while (-not $p.HasExited) {
    $free = (Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB
    if ($free -lt $minSeen) { $minSeen = $free }
    if ($free -lt $MinFreeGB) {
        Get-Process cc1plus, ninja, cmake -ErrorAction SilentlyContinue | Stop-Process -Force
        "ABORTED: free RAM {0:N1} GB is below {1} GB" -f $free, $MinFreeGB
        exit 3
    }
    Start-Sleep -Seconds 2
}
$p.WaitForExit()
"build exit={0}, lowest free RAM {1:N1} GB" -f $p.ExitCode, $minSeen
Select-String "$BuildDir\build.log", "$BuildDir\build.err" -Pattern " error|FAILED|undefined reference" |
    Select-Object -First 15 | ForEach-Object Line
if ($Stub -and $p.ExitCode -eq 0) { "(stub build: an empty game for compile checks; it cannot play)" }
exit $p.ExitCode
