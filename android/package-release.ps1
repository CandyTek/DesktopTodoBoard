# PowerShell 7 on Windows. Pass a keystore path, never a password, on the command line.
[CmdletBinding()]
param(
    [switch]$Offline,
    [string]$KeyStore = $env:DTB_ANDROID_KEYSTORE,
    [string]$KeyAlias,
    [ValidatePattern('^[a-fA-F0-9]{64}$')]
    [string]$CertificateSha256 = '519c8222a8b91508a2c61cbc562ce0ba0515d41422f95512a94ccefcf23a8a61'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sdk = if ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { $env:ANDROID_SDK_ROOT }
if (!$sdk -or !$env:JAVA_HOME) { throw 'Set ANDROID_HOME and JAVA_HOME before building.' }
$tools = Join-Path $sdk 'build-tools\35.0.0'
$signer = Join-Path $tools 'apksigner.bat'
$aapt = Join-Path $tools 'aapt.exe'
if (!(Test-Path -LiteralPath $signer) -or !(Test-Path -LiteralPath $aapt)) {
    throw 'Install Android SDK Build Tools 35.0.0.'
}
if (!$KeyStore -or !(Test-Path -LiteralPath $KeyStore -PathType Leaf)) {
    throw 'Supply an existing -KeyStore or set DTB_ANDROID_KEYSTORE. Do not generate a new key for updates.'
}
$KeyStore = (Resolve-Path -LiteralPath $KeyStore).Path
$wrapper = Join-Path $PSScriptRoot 'gradle\wrapper\gradle-wrapper.jar'
# https://gradle.org/release-checksums/
if ((Get-FileHash -LiteralPath $wrapper -Algorithm SHA256).Hash -ne '81a82aaea5abcc8ff68b3dfcb58b3c3c429378efd98e7433460610fecd7ae45f') {
    throw 'Unexpected Gradle 8.13 wrapper JAR.'
}

# The build and its dependencies do not need signing credentials.
$password = $env:DTB_ANDROID_SIGNING
try {
    $env:DTB_ANDROID_SIGNING = $null
    $tasks = @('-p', $PSScriptRoot, ':app:checkPlatformOnly', ':app:lintRelease',
        ':updater:testDebugUnitTest', ':app:assembleRelease')
    if ($Offline) { $tasks += '--offline' }
    & "$PSScriptRoot\gradlew.bat" @tasks
    if ($LASTEXITCODE) { throw 'Release build failed.' }

    $release = Join-Path $PSScriptRoot 'app\build\outputs\apk\release'
    $metadata = Get-Content -LiteralPath "$release\output-metadata.json" -Raw -Encoding UTF8 | ConvertFrom-Json
    $version = $metadata.elements[0].versionName
    if ($metadata.applicationId -ne 'com.candytek.todoboard' -or $version -notmatch '^\d+\.\d+\.\d+$' -or $metadata.elements.Count -ne 1) {
        throw 'Unexpected release metadata.'
    }
    $unsigned = Join-Path $release $metadata.elements[0].outputFile
    $info = & $aapt dump badging $unsigned
    if ($LASTEXITCODE -or ($info -match 'application-debuggable') -or
            $info[0] -cnotmatch "^package: name='com\.candytek\.todoboard' versionCode='(\d+)' versionName='([^']+)'" -or
            $Matches[2] -cne $version -or [long]$Matches[1] -ne $metadata.elements[0].versionCode) {
        throw 'Unexpected APK package, version or debug flag.'
    }
    $manifest = (& $aapt dump xmltree $unsigned AndroidManifest.xml) -join "`n"
    if ($LASTEXITCODE -or $manifest -cnotmatch 'com\.rc\.updater\.edition".*\n\s*A: android:value[^=]*="lite"' -or
            $manifest -cnotmatch 'com\.rc\.updater\.abi".*\n\s*A: android:value[^=]*="universal"') {
        throw 'Expected the RC lite/universal metadata.'
    }

    $signed = Join-Path $release 'app-signed.apk'
    # The minimum Android version is 8.0. v2/v3 avoid leaking the keystore alias
    # as a legacy META-INF filename and keep the release a single APK.
    $options = @('--ks', $KeyStore, '--v1-signing-enabled', 'false',
        '--v2-signing-enabled', 'true', '--v3-signing-enabled', 'true', '--v4-signing-enabled', 'false')
    if ($KeyAlias) { $options += @('--ks-key-alias', $KeyAlias) }
    if ($password) {
        $env:DTB_ANDROID_SIGNING = $password
        $options += @('--ks-pass', 'env:DTB_ANDROID_SIGNING')
    }
    & $signer sign @options --out $signed $unsigned
    if ($LASTEXITCODE) { throw 'Signing failed.' }
} finally {
    $env:DTB_ANDROID_SIGNING = $password
}
$verification = & $signer verify --print-certs $signed
$digests = @($verification | Where-Object { $_ -match '^Signer #\d+ certificate SHA-256 digest: ' })
if ($LASTEXITCODE -or $digests.Count -ne 1 -or $digests[0] -notmatch "^Signer #1 certificate SHA-256 digest: $CertificateSha256$") {
    throw 'Signature verification failed or unexpected signing certificate. Do not publish.'
}

# RC selects the universal APK by this exact filename and tagged URL.
$tag = "v$version"
$dist = Join-Path $root "dist\$tag"
$null = New-Item -Path $dist -ItemType Directory -Force
$name = 'desktoptodoboard.apk'
$apk = Join-Path $dist $name
Copy-Item -LiteralPath $signed -Destination $apk
$hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $apk).Hash.ToLowerInvariant()
"$hash  $name" | Set-Content -LiteralPath "$apk.sha256" -Encoding ascii
$index = [ordered]@{
    tag_name = $tag
    prerelease = $false
    assets = @([ordered]@{
        name = $name
        browser_download_url = "https://github.com/CandyTek/DesktopTodoBoard/releases/download/$tag/$name"
        state = 'uploaded'
        size = (Get-Item -LiteralPath $apk).Length
        digest = "sha256:$hash"
    })
}
$index | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$dist\updates.json" -Encoding utf8NoBOM
Write-Output "Verified $tag and prepared $apk and updates.json"
