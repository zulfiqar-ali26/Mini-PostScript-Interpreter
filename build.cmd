@echo off
setlocal
pushd "%~dp0"
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror main.c window.c -o interpreter.exe -lgdi32 -luser32
if errorlevel 1 (
    echo Build failed. Close any running interpreter and check that GCC is on PATH.
    popd
    exit /b 1
)
echo Build passed. Run: interpreter.exe --graphics
popd
