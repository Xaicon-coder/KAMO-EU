# Starts the packaged KAMO as on a player's PC: the zip unpacked in a new folder, with nothing but
# Windows itself on PATH, so a DLL that only the build PC has is noticed before a release. Runs
# KAMO.exe --check (recomp/src/main.cpp), which opens no window and needs no ROM.
#   tools/kamo_check_package.ps1 -Zip dist/KAMO-EU-1.0.1-Windows-x64.zip
param([Parameter(Mandatory = $true)][string]$Zip, [int]$TimeoutSeconds = 60)

$ErrorActionPreference = "Stop"
$Zip = (Resolve-Path $Zip).Path
$dir = Join-Path ([System.IO.Path]::GetTempPath()) ("KAMO check " + [guid]::NewGuid().ToString("N").Substring(0, 8))
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::ExtractToDirectory($Zip, $dir)
try {
    $exe = Join-Path $dir "KAMO.exe"
    if (-not (Test-Path $exe)) { "FAIL  the zip has no KAMO.exe at its top"; exit 1 }
    $start = New-Object System.Diagnostics.ProcessStartInfo $exe, "--check"
    $start.WorkingDirectory = $dir
    $start.UseShellExecute = $false
    $start.RedirectStandardOutput = $true
    $start.EnvironmentVariables["PATH"] = "$env:SystemRoot\System32;$env:SystemRoot"
    # KAMO.exe inherits this: a missing DLL ends it with an error code, not with a window to click.
    Add-Type -Namespace Kamo -Name ErrorMode -MemberDefinition '[DllImport("kernel32.dll")] public static extern uint SetErrorMode(uint mode);'
    [Kamo.ErrorMode]::SetErrorMode(0x8003) | Out-Null
    $p = [System.Diagnostics.Process]::Start($start)
    $output = $p.StandardOutput.ReadToEndAsync()
    if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
        $p.Kill()
        $p.WaitForExit()
        "FAIL  KAMO.exe --check did not finish in $TimeoutSeconds s"
        exit 1
    }
    $output.Result.TrimEnd()
    $why = switch ($p.ExitCode) {
        0 { "" }
        -1073741515 { "a DLL is missing (0xC0000135)" }
        -1073741502 { "a DLL does not load (0xC0000142): SDL2.dll without SDL3.dll does this" }
        -1073741511 { "a DLL is of another version (0xC0000139)" }
        default { "exit code $($p.ExitCode)" }
    }
    if ($why) { "FAIL  $why"; exit 1 }
    if ($output.Result -notmatch "(?m)^KAMO \d") { "FAIL  KAMO.exe --check printed nothing"; exit 1 }
    "PASS  $(Split-Path $Zip -Leaf) starts without the build tools"
} finally {
    Remove-Item -Recurse -Force $dir -ErrorAction SilentlyContinue
}
exit 0
