@echo off
:: ========================================================
:: Nakładka Finansowa - Uruchamianie bez Qt Creatora
:: ========================================================

:: Ustaw sciezke do bibliotek Qt (dostosuj jesli masz inna wersje Qt)
set "QT_BIN=C:\Qt\6.10.2\mingw_64\bin"
set "MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin"

:: Sciezka do skompilowanego pliku .exe (Debug lub Release)
set "EXE_DEBUG=%~dp0build\Desktop_Qt_6_10_2_MinGW_64_bit-Debugowa\NakladkaFinansowa.exe"
set "EXE_RELEASE=%~dp0build\Desktop_Qt_6_10_2_MinGW_64_bit-Profil_wydania\NakladkaFinansowa.exe"

:: Sprawdz czy istnieje wersja Release (priorytet)
if exist "%EXE_RELEASE%" (
    set "EXE=%EXE_RELEASE%"
    goto :run
)

:: Sprawdz czy istnieje wersja Debug
if exist "%EXE_DEBUG%" (
    set "EXE=%EXE_DEBUG%"
    goto :run
)

echo.
echo [BLAD] Nie znaleziono skompilowanego pliku NakladkaFinansowa.exe!
echo.
echo Najpierw skompiluj projekt w Qt Creatorze (Ctrl+B),
echo a nastepnie uruchom ten skrypt ponownie.
echo.
pause
exit /b 1

:run
:: Ustaw PATH tak zeby Windows znalazl biblioteki Qt i MinGW
set "PATH=%QT_BIN%;%MINGW_BIN%;%PATH%"

:: Uruchom aplikacje
start "" "%EXE%"
