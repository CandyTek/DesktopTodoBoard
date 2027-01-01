# Run on Windows with PowerShell 7. This script never reads a board or WebDAV account.
[CmdletBinding()]
param([switch]$Offline)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$signDir = Join-Path $env:LOCALAPPDATA 'DesktopTodoBoardSigning'
$signKey = Join-Path $signDir 'android.p12'
$signPass = Join-Path $signDir 'password.dpapi'
$sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { $env:ANDROID_SDK_ROOT }
if (!$sdk -or !$env:JAVA_HOME) { throw 'Set ANDROID_HOME and JAVA_HOME before building.' }
$signer = Join-Path $sdk 'build-tools\35.0.0\apksigner.bat'
$keytool = Join-Path $env:JAVA_HOME 'bin\keytool.exe'
if (!(Test-Path -LiteralPath $signer) -or !(Test-Path -LiteralPath $keytool)) {
    throw 'Install Android SDK Build Tools 35.0.0 and a JDK.'
}

$wrapper = Join-Path $PSScriptRoot 'gradle\wrapper\gradle-wrapper.jar'
# https://gradle.org/release-checksums/
if ((Get-FileHash -LiteralPath $wrapper -Algorithm SHA256).Hash -ne '81a82aaea5abcc8ff68b3dfcb58b3c3c429378efd98e7433460610fecd7ae45f') {
    throw 'Unexpected Gradle 8.13 wrapper JAR.'
}
$tasks = @('-p', $PSScriptRoot, ':app:checkPlatformOnly', ':app:lintRelease', ':app:assembleRelease')
if ($Offline) { $tasks += '--offline' }
& "$PSScriptRoot\gradlew.bat" @tasks
if ($LASTEXITCODE) { throw 'Release build failed.' }

$release = Join-Path $PSScriptRoot 'app\build\outputs\apk\release'
$metadata = Get-Content -LiteralPath "$release\output-metadata.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$version = $metadata.elements[0].versionName
if ($metadata.applicationId -ne 'com.candytek.todoboard' -or $version -notmatch '^\d+\.\d+\.\d+$') {
    throw 'Unexpected release metadata.'
}
$dist = Join-Path $root 'dist'
$null = New-Item -Path $dist -ItemType Directory -Force
$apk = Join-Path $dist "DesktopTodoBoard-v$version-android.apk"

$hasKey = Test-Path -LiteralPath $signKey
$hasPassword = Test-Path -LiteralPath $signPass
if ($hasKey -ne $hasPassword) { throw "Incomplete signing material in $signDir. Restore the missing file." }
$prior = $env:DTB_ANDROID_SIGNING
try {
    if (!$hasKey) {
        if (Test-Path -LiteralPath $apk) { throw 'Existing APK without its signing key. Restore your signing files first.' }
        $null = New-Item -ItemType Directory -Path $signDir -Force
        $random = [byte[]]::new(30)
        $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
        try { $rng.GetBytes($random) } finally { $rng.Dispose() }
        $env:DTB_ANDROID_SIGNING = [Convert]::ToBase64String($random)
        $encrypted = [Security.Cryptography.ProtectedData]::Protect(
            [Text.Encoding]::UTF8.GetBytes($env:DTB_ANDROID_SIGNING), $null, 'CurrentUser')
        [IO.File]::WriteAllBytes($signPass, $encrypted)
        & $keytool -genkeypair -keystore $signKey -storetype PKCS12 -storepass:env DTB_ANDROID_SIGNING -alias todoboard -keyalg RSA -keysize 3072 -validity 10950 -dname 'CN=DesktopTodoBoard'
        if ($LASTEXITCODE) { throw 'Could not create the signing key.' }
    } else {
        $env:DTB_ANDROID_SIGNING = [Text.Encoding]::UTF8.GetString(
            [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($signPass), $null, 'CurrentUser'))
    }
    $signed = Join-Path $release 'app-signed.apk'
    & $signer sign --ks $signKey --ks-key-alias todoboard --ks-pass env:DTB_ANDROID_SIGNING --v4-signing-enabled false --out $signed "$release\app-release-unsigned.apk"
    if ($LASTEXITCODE) { throw 'Signing failed.' }
    & $signer verify --verbose $signed
    if ($LASTEXITCODE) { throw 'Signature verification failed.' }
    Copy-Item -LiteralPath $signed -Destination $apk
} finally {
    $env:DTB_ANDROID_SIGNING = $prior
}
$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $apk).Hash.ToLowerInvariant()
"$hash  $(Split-Path -Leaf $apk)" | Set-Content -LiteralPath "$apk.sha256" -Encoding ascii
Write-Output "Signed $apk"
