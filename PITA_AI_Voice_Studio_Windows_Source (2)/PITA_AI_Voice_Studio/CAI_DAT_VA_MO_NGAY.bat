@echo off
chcp 65001 >nul
setlocal enabledelayedexpansion
title PITA AI VOICE STUDIO - Tự Cài Đặt & Mở Ứng Dụng

set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
for %%I in ("%SCRIPT_DIR%") do set "PARENT_DIR=%%~dpI"
set "ROOT_DIR=%SCRIPT_DIR%"
if exist "%PARENT_DIR%CMakeLists.txt" set "ROOT_DIR=%PARENT_DIR:~0,-1%"

set "INSTALL_DIR=%LOCALAPPDATA%\PITA AI Voice Studio"
set "EXE_NAME=PITA AI VOICE STUDIO.exe"

echo ====================================================================
echo   PITA AI VOICE STUDIO - TU DONG CAI DAT ^& KET NOI SOUND CARD
echo ====================================================================
echo.

:: Trường hợp 1: Đã có bộ cài đặt Setup .exe đi kèm
if exist "%SCRIPT_DIR%\Output\PITA_AI_Voice_Studio_Setup_v1.0.0.exe" (
    echo [1/2] Dang tu dong cai dat PITA AI VOICE STUDIO vao may tinh...
    "%SCRIPT_DIR%\Output\PITA_AI_Voice_Studio_Setup_v1.0.0.exe" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
    if exist "%INSTALL_DIR%\%EXE_NAME%" (
        echo [2/2] Dang mo phan mem va tu dong ket noi Sound Card...
        start "" "%INSTALL_DIR%\%EXE_NAME%"
        exit /b 0
    )
)

:: Trường hợp 2: Đã có file chạy .exe đóng gói sẵn trong thư mục giải nén
set "PORTABLE_EXE="
if exist "%SCRIPT_DIR%\%EXE_NAME%" set "PORTABLE_EXE=%SCRIPT_DIR%\%EXE_NAME%"
if exist "%ROOT_DIR%\build\PitaAiVoiceStudio_artefacts\Release\%EXE_NAME%" set "PORTABLE_EXE=%ROOT_DIR%\build\PitaAiVoiceStudio_artefacts\Release\%EXE_NAME%"

if not "%PORTABLE_EXE%"=="" goto :DO_INSTALL_FROM_EXE

:: Trường hợp 3: Mới giải nén mã nguồn -> tự động tìm hoặc cài công cụ biên dịch (MSVC + CMake + Git)
set "GIT_EXE="
where git >nul 2>&1 && set "GIT_EXE=git"
if "%GIT_EXE%"=="" if exist "%ProgramFiles%\Git\cmd\git.exe" set "GIT_EXE=%ProgramFiles%\Git\cmd\git.exe"
if "%GIT_EXE%"=="" (
    echo [1/4] Dang tu dong cai dat Git...
    winget install -e --id Git.Git --accept-package-agreements --accept-source-agreements --silent
    if exist "%ProgramFiles%\Git\cmd\git.exe" set "PATH=%ProgramFiles%\Git\cmd;%PATH%"
)

set "CMAKE_EXE="
where cmake >nul 2>&1 && set "CMAKE_EXE=cmake"
if "%CMAKE_EXE%"=="" if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE_EXE=%ProgramFiles%\CMake\bin\cmake.exe"
if "%CMAKE_EXE%"=="" (
    echo [1/4] Dang tu dong cai dat CMake...
    winget install -e --id Kitware.CMake --accept-package-agreements --accept-source-agreements --silent
)
if exist "%ProgramFiles%\CMake\bin\cmake.exe" set "CMAKE_EXE=%ProgramFiles%\CMake\bin\cmake.exe"
if "%CMAKE_EXE%"=="" set "CMAKE_EXE=cmake"

set "VS_WHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_PATH="
if exist "%VS_WHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VS_WHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        set "VS_PATH=%%i"
    )
)

if "%VS_PATH%"=="" (
    echo [1/4] May chua co Visual Studio C++ Build Tools. Dang tai va cai tu dong...
    echo (Neu Windows hoi quyen Admin / UAC, vui long bam YES / CO de tiep tuc!)
    winget install -e --id Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --norestart --nocache --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended" --accept-package-agreements --accept-source-agreements
    if exist "%VS_WHERE%" (
        for /f "usebackq tokens=*" %%i in (`"%VS_WHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
            set "VS_PATH=%%i"
        )
    )
)

:: Nạp trực tiếp môi trường biên dịch x64 của Visual Studio (vcvars64.bat) nếu có
if not "%VS_PATH%"=="" (
    if exist "%VS_PATH%\VC\Auxiliary\Build\vcvars64.bat" (
        call "%VS_PATH%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    )
)

echo [2/4] Dang tai JUCE 8 va bien dich PITA AI VOICE STUDIO (Release x64)...
pushd "%ROOT_DIR%"
"%CMAKE_EXE%" -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 (
    echo [THU LAI] Dang thu cau hinh bang Ninja / NMake...
    "%CMAKE_EXE%" -B build -DCMAKE_BUILD_TYPE=Release
    if errorlevel 1 (
        popd
        echo.
        echo ====================================================================
        echo [HUONG DAN KHAC PHUC]
        echo Khong the bien dich tu dong do may chua co du Visual Studio C++ Build Tools
        echo hoac mang bi chan khi tai JUCE 8.
        echo Vui long mo file: Docs\HUONG_DAN_SU_DUNG.md de xem 2 cach cai nhanh!
        echo ====================================================================
        pause
        exit /b 1
    )
)

"%CMAKE_EXE%" --build build --config Release --parallel
if errorlevel 1 (
    popd
    echo [LOI] Qua trinh bien dich gap su co. Vui long chup man hinh loi nay de kiem tra!
    pause
    exit /b 1
)
popd

set "PORTABLE_EXE=%ROOT_DIR%\build\PitaAiVoiceStudio_artefacts\Release\%EXE_NAME%"

:DO_INSTALL_FROM_EXE
if not exist "%PORTABLE_EXE%" (
    echo [LOI] Khong tim thay file "%EXE_NAME%".
    pause
    exit /b 1
)

echo [3/4] Dang cai dat phan mem vao "%INSTALL_DIR%"...
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"
if not exist "%INSTALL_DIR%\Presets" mkdir "%INSTALL_DIR%\Presets"
if not exist "%INSTALL_DIR%\Docs" mkdir "%INSTALL_DIR%\Docs"

copy /Y "%PORTABLE_EXE%" "%INSTALL_DIR%\%EXE_NAME%" >nul
if exist "%ROOT_DIR%\Presets\*.pitapreset" copy /Y "%ROOT_DIR%\Presets\*.pitapreset" "%INSTALL_DIR%\Presets\" >nul
if exist "%ROOT_DIR%\Docs\*.md" copy /Y "%ROOT_DIR%\Docs\*.md" "%INSTALL_DIR%\Docs\" >nul

powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$ws = New-Object -ComObject WScript.Shell; " ^
  "$s1 = $ws.CreateShortcut([Environment]::GetFolderPath('Desktop') + '\PITA AI VOICE STUDIO.lnk'); " ^
  "$s1.TargetPath = '%INSTALL_DIR%\%EXE_NAME%'; $s1.WorkingDirectory = '%INSTALL_DIR%'; $s1.Save(); " ^
  "$sm = [Environment]::GetFolderPath('Programs') + '\PITA AI VOICE STUDIO.lnk'; " ^
  "$s2 = $ws.CreateShortcut($sm); $s2.TargetPath = '%INSTALL_DIR%\%EXE_NAME%'; $s2.WorkingDirectory = '%INSTALL_DIR%'; $s2.Save()"

echo [4/4] Hoan tat cai dat! Dang tu dong mo PITA AI VOICE STUDIO va ket noi Sound Card...
start "" "%INSTALL_DIR%\%EXE_NAME%"
exit /b 0
