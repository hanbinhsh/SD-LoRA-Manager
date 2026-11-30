@echo off
setlocal
python "%~dp0package_evb.py" %*
set "EXIT_CODE=%ERRORLEVEL%"
if not "%EXIT_CODE%"=="0" (
    echo.
    echo Packaging failed with exit code %EXIT_CODE%.
)
exit /b %EXIT_CODE%
