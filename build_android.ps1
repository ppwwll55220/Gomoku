# Gomoku Android Build Script
# Builds the Gomoku (五子棋) Qt6 C++ project for Android arm64-v8a

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

# ── Paths ──
$ProjectRoot = $PSScriptRoot
$QtAndroidDir = "C:/QT2/6.11.1/android_arm64_v8a"
$QtHostDir = "C:/QT2/6.11.1/mingw_64"
$QtHostBinDir = "$QtHostDir/bin"
$AndroidSdkDir = "D:/Software"
$AndroidNdkDir = "D:/Software/ndk/30.0.14904198"
$JavaHome = "D:/Software/Andriodstudio/jbr"

# ── Environment (critical: must be set BEFORE cmake --build for androiddeployqt) ──
$env:JAVA_HOME = $JavaHome
$env:ANDROID_SDK_ROOT = $AndroidSdkDir
$env:ANDROID_NDK_ROOT = $AndroidNdkDir
$env:ANDROID_HOME = $AndroidSdkDir
$env:PATH = "$JavaHome\bin;$AndroidSdkDir\platform-tools;$env:PATH"

Write-Host "========================================" -ForegroundColor Cyan
Write-Host "  Gomoku Android Build" -ForegroundColor Cyan
Write-Host "========================================" -ForegroundColor Cyan
Write-Host ""
Write-Host "Qt Android: $QtAndroidDir"
Write-Host "Android SDK: $AndroidSdkDir"
Write-Host "Android NDK: $AndroidNdkDir"
Write-Host "Java Home: $JavaHome"
Write-Host ""

# ── Build directories ──
$BuildDir = "$ProjectRoot/build-android-cmake"
$AndroidBuildDir = "$BuildDir/android-build"

if (Test-Path $BuildDir) {
    Write-Host "Cleaning old build directory..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $BuildDir
}
New-Item -ItemType Directory -Force $BuildDir | Out-Null

# ── Step 1: CMake Configure ──
Write-Host ""
Write-Host "=== Step 1: Configuring CMake for Android ===" -ForegroundColor Green

$cmakeArgs = @(
    "-G", "Ninja",
    "-DCMAKE_TOOLCHAIN_FILE=$QtAndroidDir/lib/cmake/Qt6/qt.toolchain.cmake",
    "-DQT_CHAINLOAD_TOOLCHAIN_FILE=$AndroidNdkDir/build/cmake/android.toolchain.cmake",
    "-DANDROID_SDK_ROOT=$AndroidSdkDir",
    "-DANDROID_NDK_ROOT=$AndroidNdkDir",
    "-DANDROID_PLATFORM=android-24",
    "-DANDROID_ABI=arm64-v8a",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_PREFIX_PATH=$QtAndroidDir/lib/cmake",
    "-DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=BOTH",
    "-DQT_HOST_PATH=$QtHostDir",
    "-S", $ProjectRoot,
    "-B", $BuildDir
)

Write-Host "cmake $($cmakeArgs -join ' ')"
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) {
    throw "CMake configuration failed! Exit code: $LASTEXITCODE"
}

# ── Step 2: Build native .so ──
Write-Host ""
Write-Host "=== Step 2: Building native library ===" -ForegroundColor Green
& cmake --build $BuildDir --config Release --target Gomoku 2>&1
# Note: cmake --build will try to run androiddeployqt which may fail.
# We handle APK creation in Step 4 with gradle directly.
Write-Host "Native build done." -ForegroundColor Green

# ── Step 3: Fix androiddeployqt artifacts ──
Write-Host ""
Write-Host "=== Step 3: Fixing gradle configuration ===" -ForegroundColor Green

$GradleProps = "$AndroidBuildDir\gradle.properties"
if (Test-Path $GradleProps) {
    $content = Get-Content $GradleProps -Raw

    # Fix: androiddeployqt sometimes puts wrong compileSdk format (android-36-2 -> android-36)
    $content = $content -replace 'androidCompileSdkVersion=android-\d+-\d+', 'androidCompileSdkVersion=android-36'
    # Fix: remove @EXTRA_PROPERTIES@ placeholder if present
    $content = $content -replace '@EXTRA_PROPERTIES@\r?\n', ''
    # Fix: NDK version (remove -beta1 suffix)
    $content = $content -replace 'androidNdkVersion=30\.0\.\d+-beta\d+', 'androidNdkVersion=30.0.14904198'

    Set-Content $GradleProps $content -NoNewline
    Write-Host "gradle.properties fixed"
}

# Fix: androiddeployqt puts <uses-sdk> in generated AndroidManifest.xml (not allowed in AGP 9.0)
$Manifest = "$AndroidBuildDir\AndroidManifest.xml"
if (Test-Path $Manifest) {
    $content = Get-Content $Manifest -Raw
    $content = $content -replace '\s*<uses-sdk[^>]*/>\s*', "`n    <!-- SDK versions controlled by build.gradle -->`n"
    $content = $content -replace 'package="[^"]*"\s*', ''
    Set-Content $Manifest $content -NoNewline
    Write-Host "AndroidManifest.xml fixed"
}

# ── Step 4: Build APK with Gradle ──
Write-Host ""
Write-Host "=== Step 4: Building APK with Gradle ===" -ForegroundColor Green

$GradlewScript = "$AndroidBuildDir\gradlew.bat"
if (-not (Test-Path $GradlewScript)) {
    throw "gradlew.bat not found at $GradlewScript"
}

Push-Location $AndroidBuildDir
Write-Host "Running gradlew assembleDebug..."
& .\gradlew.bat --no-daemon assembleDebug 2>&1
$gradleResult = $LASTEXITCODE
Pop-Location

if ($gradleResult -ne 0) {
    Write-Host ""
    Write-Host "Gradle build failed with exit code: $gradleResult" -ForegroundColor Red
} else {
    Write-Host ""
    Write-Host "Gradle build successful!" -ForegroundColor Green
    $outputDir = "$AndroidBuildDir\build\outputs\apk"
    $apks = Get-ChildItem -Path $outputDir -Recurse -Filter "*.apk" -ErrorAction SilentlyContinue
    if ($apks) {
        foreach ($apk in $apks) {
            Write-Host ""
            Write-Host "========================================" -ForegroundColor Cyan
            Write-Host "  BUILD SUCCESS!" -ForegroundColor Green
            Write-Host "  APK: $($apk.FullName)" -ForegroundColor Green
            Write-Host "  Size: $([math]::Round($apk.Length / 1MB, 2)) MB" -ForegroundColor Green
            Write-Host "========================================" -ForegroundColor Cyan
        }
    }
}

Write-Host ""
Write-Host "=== Build process complete ===" -ForegroundColor Cyan
