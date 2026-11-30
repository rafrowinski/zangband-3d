@echo off
rem Uruchamia Zangband 3D: lokalny serwer HTTP na porcie 8000 + przegladarka.
rem Zamknij to okno, zeby wylaczyc serwer.
cd /d "%~dp0game"
set PORT=8000

set PY=py
where py >nul 2>nul && goto run
set PY=python
where python >nul 2>nul && goto run
echo Nie znaleziono Pythona. Zainstaluj go z https://www.python.org/downloads/
pause
exit /b 1

:run
echo Zangband 3D: http://localhost:%PORT%  (zamknij to okno, zeby wylaczyc gre)
start "" cmd /c "timeout /t 2 >nul & start http://localhost:%PORT%"
%PY% -m http.server %PORT% --bind 127.0.0.1
pause
