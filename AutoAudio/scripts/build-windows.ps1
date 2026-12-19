param(
    [switch]$NativeUI,
    [switch]$IntegrationTests,
    [ValidateSet('Ninja', 'VisualStudio')][string]$Generator = 'Ninja',
    [int]$Jobs = 4,
    [string]$BuildDir = 'build'
)
# Auto Mixer / Auto Master / Auto Compose 3.2.2 Windows build: configures x64 Release, builds the three VST3
# bundles, runs the portable core suite and, with -IntegrationTests, the processor integration suites.
#
#   .\scripts\build-windows.ps1 -IntegrationTests          Ninja, 4 jobs, into .\build
#   .\scripts\build-windows.ps1 -Generator VisualStudio    MSBuild instead (needs more memory)
#
# It can be started from any PowerShell: when the compiler is not on the PATH, the Visual Studio
# environment is loaded first. Dependencies are cached in .\build-deps (the WebView2 SDK, and the
# JUCE source when a copy is there), so the build folder itself can be deleted at any time.
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Set-Location $projectRoot

function Import-VsEnvironment {
    if (Get-Command cl -ErrorAction SilentlyContinue) { return }
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { throw 'Visual Studio 2022 (or its Build Tools) with "Desktop development with C++" is required.' }
    $vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vs) { throw 'No Visual Studio installation with the C++ tools was found.' }
    $vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    cmd /c "`"$vcvars`" >nul 2>&1 && set" | ForEach-Object {
        if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
    }
    if (-not (Get-Command cl -ErrorAction SilentlyContinue)) { throw 'The Visual Studio environment could not be loaded.' }
}
Import-VsEnvironment

$webMode = if ($NativeUI) { 'OFF' } else { 'ON' }
$integration = if ($IntegrationTests) { 'ON' } else { 'OFF' }
$cmakeArgs = @('-S', '.', '-B', $BuildDir, "-DAUTO_WEB_UI=$webMode", "-DAUTO_INTEGRATION_TESTS=$integration")
if ($Generator -eq 'Ninja') {
    if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) { throw 'Ninja is not on the PATH. Install it (it comes with the Visual Studio CMake tools) or use -Generator VisualStudio.' }
    # Named explicitly: another compiler on the PATH (MinGW, clang) must not be picked up.
    $cmakeArgs += @('-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_C_COMPILER=cl', '-DCMAKE_CXX_COMPILER=cl')
} else {
    $cmakeArgs += @('-G', 'Visual Studio 17 2022', '-A', 'x64')
}
# A JUCE source tree in build-deps is used as it is (no download); without one CMake fetches the
# pinned release and checks its SHA-256.
$juce = Join-Path $projectRoot 'build-deps/juce-src'
if (Test-Path (Join-Path $juce 'CMakeLists.txt')) { $cmakeArgs += "-DJUCE_SOURCE_DIR=$($juce.Replace('\', '/'))" }
if (-not $NativeUI) {
    # JUCE's FindWebView2 expects a NuGet-style parent folder that contains a
    # "Microsoft.Web.WebView2.<version>" directory holding build/native/include/WebView2.h.
    $sdkVersion = '1.0.2903.40'
    $nugetRoot = Join-Path $projectRoot 'build-deps/nuget'
    $sdkPath = Join-Path $nugetRoot "Microsoft.Web.WebView2.$sdkVersion"
    if (-not (Test-Path (Join-Path $sdkPath 'build/native/include/WebView2.h'))) {
        New-Item -ItemType Directory -Force -Path $nugetRoot | Out-Null
        $archive = Join-Path $projectRoot 'build-deps/WebView2.zip'
        if (-not (Test-Path $archive)) { Invoke-WebRequest -Uri "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/$sdkVersion" -OutFile $archive }
        Expand-Archive -Path $archive -DestinationPath $sdkPath -Force
    }
    $cmakeArgs += "-DJUCE_WEBVIEW2_PACKAGE_LOCATION=$($nugetRoot.Replace('\', '/'))"
}
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
$targets = @('AutoMixer_VST3', 'AutoMaster_VST3', 'auto_core_tests')
if (-not $NativeUI) { $targets += 'AutoCompose_VST3' } # Auto Compose is its page: there is no native editor for it
if ($IntegrationTests) {
    $targets += @('AutoMixerIntegrationTests', 'AutoMasterIntegrationTests')
    if (-not $NativeUI) { $targets += 'AutoComposeIntegrationTests' }
}
& cmake --build $BuildDir --config Release --target @targets --parallel $Jobs
if ($LASTEXITCODE -ne 0) { throw 'Compilation failed.' }
& ctest --test-dir $BuildDir -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Validation failed.' }
Write-Host "The three VST3 bundles are in $BuildDir/*_artefacts/Release/VST3. Run installer/build-installer.ps1 to pack them into AutoAudio_<version>.exe."
