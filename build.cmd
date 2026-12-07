@echo off
setlocal
pushd "%~dp0"
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror unified_interpreter.c -o interpreter.exe -lgdi32 -luser32
if errorlevel 1 (
    echo Build failed.
    popd
    exit /b 1
)
echo Build passed. Run: interpreter.exe [--test ^| tests\demo.ps]
popd
