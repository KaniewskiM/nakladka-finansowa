@echo off
setlocal
set "QT_DIR=C:\Qt\6.10.2\mingw_64"
set "CMAKE_BIN=C:\Qt\Tools\CMake_64\bin"
set "NINJA_BIN=C:\Qt\Tools\Ninja"
set "MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin"

set "PATH=%CMAKE_BIN%;%NINJA_BIN%;%MINGW_BIN%;%QT_DIR%\bin;%PATH%"

echo ========================================================
echo  Kompilacja: Nakładka Finansowa
echo ========================================================

set "BUILD_DIR=%TEMP%\PriceWidget_build"
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

cmake -S "%~dp0." -B "%BUILD_DIR%" -G "Ninja" -DCMAKE_PREFIX_PATH="%QT_DIR%"
if %ERRORLEVEL% neq 0 (
    echo [BLAD] Konfiguracja CMake nie powiodla sie.
    pause
    exit /b %ERRORLEVEL%
)

cmake --build "%BUILD_DIR%"
if %ERRORLEVEL% neq 0 (
    echo [BLAD] Kompilacja nie powiodla sie.
    pause
    exit /b %ERRORLEVEL%
)

set "TARGET_DIR=%~dp0build\Desktop_Qt_6_10_2_MinGW_64_bit-Debugowa"
if not exist "%TARGET_DIR%" mkdir "%TARGET_DIR%"

copy /Y "%BUILD_DIR%\NakladkaFinansowa.exe" "%TARGET_DIR%\NakladkaFinansowa.exe"
"%QT_DIR%\bin\windeployqt.exe" "%TARGET_DIR%\NakladkaFinansowa.exe"

echo.
echo ========================================================
echo  Kompilacja zakonczona sukcesem!
echo ========================================================
pause
