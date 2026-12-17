@echo off
:: ========================================================
:: JEDNORAZOWY SETUP - Kopiuje biblioteki Qt obok .exe
:: Po uruchomieniu tego skryptu mozesz uruchamiac
:: NakladkaFinansowa.exe bezposrednio (dwuklik).
:: ========================================================

set "WINDEPLOYQT=C:\Qt\6.10.2\mingw_64\bin\windeployqt.exe"
set "EXE_DEBUG=%~dp0build\Desktop_Qt_6_10_2_MinGW_64_bit-Debugowa\NakladkaFinansowa.exe"
set "EXE_RELEASE=%~dp0build\Desktop_Qt_6_10_2_MinGW_64_bit-Profil_wydania\NakladkaFinansowa.exe"

echo Szukam skompilowanego pliku exe...

if exist "%EXE_RELEASE%" (
    set "EXE=%EXE_RELEASE%"
    goto :deploy
)
if exist "%EXE_DEBUG%" (
    set "EXE=%EXE_DEBUG%"
    goto :deploy
)

echo.
echo [BLAD] Nie znaleziono NakladkaFinansowa.exe!
echo Najpierw skompiluj projekt w Qt Creatorze (Ctrl+B).
echo.
pause
exit /b 1

:deploy
echo Znaleziono: %EXE%
echo.
echo Kopiuje biblioteki Qt do folderu z programem...
echo (To moze chwile potrwac)
echo.

"%WINDEPLOYQT%" "%EXE%"

if %ERRORLEVEL% neq 0 (
    echo.
    echo [BLAD] windeployqt nie powiodl sie.
    echo Sprawdz czy sciezka do Qt jest poprawna: %WINDEPLOYQT%
    pause
    exit /b 1
)

echo.
echo ========================================================
echo  GOTOWE! Biblioteki zostaly skopiowane.
echo  Mozesz teraz uruchamiac NakladkaFinansowa.exe bezposrednio
echo  (dwukrotne klikniecie na plik .exe).
echo ========================================================
echo.
echo Lokalizacja pliku .exe:
echo %EXE%
echo.
pause
