@echo off
setlocal enabledelayedexpansion
echo ============================================================
echo   PITA AI VOICE STUDIO - WINDOWS BUILD & INSTALLER SCRIPT
echo ============================================================

where cmake >nul 2>&1
if errorlevel 1 (
    echo [LOI] Khong tim thay CMake. Hay cai dat CMake 3.22+ hoac Visual Studio Build Tools.
    exit /b 1
)

echo [1/4] Dang cau hinh du an CMake + JUCE 8...
cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
    echo [THU LAI] Dang thu cau hinh bang Ninja/Default generator...
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 exit /b 1
)

echo [2/4] Dang bien dich PITA AI VOICE STUDIO (Release x64)...
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1

echo [3/4] Dang chay kiem thu tu dong PitaDspTests...
ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 exit /b 1

echo [4/4] Dang tao bo cai dat Windows .exe (Inno Setup)...
where iscc >nul 2>&1
if not errorlevel 1 (
    iscc Installer\PitaInstaller.iss
    echo [HOAN TAT] File cai dat da duoc tao trong thu muc Installer\Output\
) else (
    echo [THONG BAO] Da bien dich file chay tai: build\PitaAiVoiceStudio_artefacts\Release\PITA AI VOICE STUDIO.exe
    echo De dong goi bo cai dat .exe, hay cai Inno Setup 6 va chay: iscc Installer\PitaInstaller.iss
)

endlocal
