@echo off
setlocal
where py >nul 2>nul
if errorlevel 1 goto python
py -3 "%~dp0tools\house\editor.py" "%~dp0."
goto done
:python
python "%~dp0tools\house\editor.py" "%~dp0."
:done
if errorlevel 1 pause
