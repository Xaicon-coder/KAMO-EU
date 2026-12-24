# Signs KAMO's Android app for a release: build the APK first (android/README.md), then run this.
# The player's phone accepts an update only when it is signed with the same key as the copy it has, so
# every public APK needs the same key. The first run creates it. The password is typed in a window:
# it is not shown, logged or written to a file, and Gradle never gets it.
# -OnlyKey creates the key, or checks the password of the one there is, and signs nothing.
param(
    [string]$Apk = "android/app/build/outputs/apk/release/app-release.apk",
    [string]$OutDir = "dist",
    [string]$Key = (Join-Path ([Environment]::GetFolderPath("MyDocuments")) "KAMO-Android-key\kamo-android-key.jks"),
    [string]$Sdk = $env:ANDROID_HOME,
    [switch]$OnlyKey
)
$ErrorActionPreference = "Stop"
Set-Location (Split-Path $PSScriptRoot -Parent)
$alias = "kamo"

$keytool = if ($env:JAVA_HOME) { Join-Path $env:JAVA_HOME "bin\keytool.exe" } else { "keytool.exe" }
if (-not (Get-Command $keytool -ErrorAction SilentlyContinue)) { throw "no keytool: install JDK 17 and set JAVA_HOME" }
if (-not $OnlyKey) {
    if (-not (Test-Path $Apk)) { throw "no ${Apk}: build it first (android/README.md)" }
    $tools = Get-ChildItem "$Sdk\build-tools" -Directory -ErrorAction SilentlyContinue | Sort-Object { [version]($_.Name -replace '-.*') } | Select-Object -Last 1
    if (-not $tools) { throw "no Android build tools in '$Sdk': set ANDROID_HOME or -Sdk" }
}
$new = -not (Test-Path $Key)
$italian = (Get-UICulture).TwoLetterISOLanguageName -eq "it"
function T([string]$en, [string]$it) { if ($italian) { $it } else { $en } }

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
# Asks for the password, twice for a new key. $null when the window is closed.
function Read-KeyPassword([bool]$twice, [string]$problem) {
    $form = [Windows.Forms.Form]@{
        Text = "KAMO"; ClientSize = "460,270"; StartPosition = "CenterScreen"; TopMost = $true
        FormBorderStyle = "FixedDialog"; MaximizeBox = $false; MinimizeBox = $false; Font = [Drawing.Font]::new("Segoe UI", 10)
    }
    $text = if ($twice) {
        T "Choose the password of KAMO's Android key: at least 12 characters, letters without accents, digits and symbols. Nobody can recover it, so write it down." `
          "Scegli la password della chiave Android di KAMO: almeno 12 caratteri, lettere senza accenti, numeri e simboli. Nessuno può recuperarla, quindi annotala."
    } else { T "Type the password of KAMO's Android key." "Scrivi la password della chiave Android di KAMO." }
    $form.Controls.Add([Windows.Forms.Label]@{ Text = $text; Location = "20,15"; Size = "420,80" })
    $first = [Windows.Forms.TextBox]@{ UseSystemPasswordChar = $true; Location = "20,100"; Width = 420 }
    $form.Controls.Add($first)
    $second = [Windows.Forms.TextBox]@{ UseSystemPasswordChar = $true; Location = "20,160"; Width = 420 }
    if ($twice) {
        $form.Controls.Add([Windows.Forms.Label]@{ Text = (T "Once more:" "Ripetila:"); Location = "20,136"; AutoSize = $true })
        $form.Controls.Add($second)
    }
    $error_line = [Windows.Forms.Label]@{ Text = $problem; ForeColor = "Firebrick"; Location = "20,192"; Size = "420,24" }
    $form.Controls.Add($error_line)
    $ok = [Windows.Forms.Button]@{ Text = "OK"; Location = "250,225"; Size = "90,32" }
    $cancel = [Windows.Forms.Button]@{ Text = (T "Cancel" "Annulla"); Location = "350,225"; Size = "90,32"; DialogResult = "Cancel" }
    $form.Controls.AddRange(@($ok, $cancel)); $form.AcceptButton = $ok; $form.CancelButton = $cancel
    $ok.Add_Click({
        # keytool and apksigner read other characters in different ways.
        $error_line.Text = if ($twice -and $first.Text.Length -lt 12) { T "At least 12 characters." "Almeno 12 caratteri." }
            elseif ($first.Text -notmatch '^[ -~]+$') { T "Letters without accents, digits and symbols only." "Solo lettere senza accenti, numeri e simboli." }
            elseif ($twice -and $first.Text -cne $second.Text) { T "The two passwords differ." "Le due password sono diverse." }
            else { "" }
        if (-not $error_line.Text) { $form.DialogResult = "OK" }
    })
    $form.Add_Shown({ $form.Activate(); $first.Focus() })
    try { if ($form.ShowDialog() -eq "OK") { $first.Text } } finally { $form.Dispose() }
}

$file = $null
try {
    $problem = ""
    while ($true) {
        # Only this script and the tools it starts see the variable.
        $env:KAMO_KEY_PASSWORD = Read-KeyPassword $new $problem
        if (-not $env:KAMO_KEY_PASSWORD) { throw "cancelled: nothing was signed" }
        if ($new) {
            New-Item -ItemType Directory -Force (Split-Path $Key) | Out-Null
            & $keytool -genkeypair -keystore $Key -storetype PKCS12 -alias $alias -keyalg RSA -keysize 4096 -validity 18250 `
                -dname "CN=KAMO-EU" -storepass:env KAMO_KEY_PASSWORD -keypass:env KAMO_KEY_PASSWORD 2>&1 | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "keytool could not create $Key" }
            "New key: $Key (keep a copy of it, and its password, somewhere else)"
        }
        $list = & $keytool -J"-Duser.language=en" -list -v -keystore $Key -alias $alias -storepass:env KAMO_KEY_PASSWORD 2>&1
        if ($LASTEXITCODE -eq 0) { break }
        if ("$list" -notmatch "password was incorrect") { throw "keytool cannot read ${Key}: $($list | Select-Object -First 1)" }
        $problem = T "Wrong password." "Password sbagliata."
    }
    $print = ([regex]::Match("$list", 'SHA256: ([0-9A-F:]+)').Groups[1].Value -replace ':').ToLower()
    "Key fingerprint (SHA-256, public): $print"
    if ($OnlyKey) { return }

    $version = (Select-String recomp/CMakeLists.txt -Pattern 'project\(KAMORecomp VERSION ([0-9.]+)').Matches[0].Groups[1].Value
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $file = Join-Path $OutDir "KAMO-EU-$version-Android.apk"
    & "$($tools.FullName)\apksigner.bat" sign --ks $Key --ks-key-alias $alias --ks-pass env:KAMO_KEY_PASSWORD `
        --v4-signing-enabled false --out $file $Apk
    if ($LASTEXITCODE -ne 0) { throw "apksigner could not sign $Apk" }
} finally { Remove-Item Env:KAMO_KEY_PASSWORD -ErrorAction SilentlyContinue }

$check = & "$($tools.FullName)\apksigner.bat" verify --print-certs $file 2>&1
if ($LASTEXITCODE -ne 0 -or "$check" -notmatch $print) { throw "$file is not signed with the key" }
$badging = "$(& "$($tools.FullName)\aapt2.exe" dump badging $file)"
if ($badging -notmatch "versionName='$([regex]::Escape($version))'") { throw "$file is not version ${version}: build it again" }
if ($badging -match "application-debuggable") { throw "$file is a debug build: do not publish it" }
$content = & tar -tf $file
if ($content -match '\.(gba|agb|sav|srm|state)$|gba_bios') { throw "$file holds a ROM, BIOS or save: do not publish it" }
"{0}  {1:n1} MB  {2}" -f $file, ((Get-Item $file).Length / 1MB), (Get-FileHash $file).Hash.ToLower()
