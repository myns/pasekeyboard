@echo off
echo Derleniyor...

:: ── MSVC ile derleme (Visual Studio kuruluysa) ─────────────────────────────
where cl >nul 2>&1
if %errorlevel% == 0 (
    cl /utf-8 /EHsc /O2 /W3 PasteKeyboard.cpp ^
       /link user32.lib comctl32.lib gdi32.lib ^
       /subsystem:windows /out:PasteKeyboard.exe
    goto done
)

:: ── MinGW/GCC ile derleme ──────────────────────────────────────────────────
where g++ >nul 2>&1
if %errorlevel% == 0 (
    g++ -finput-charset=utf-8 -O2 PasteKeyboard.cpp ^
        -o PasteKeyboard.exe ^
        -mwindows -lcomctl32
    goto done
)

echo HATA: Derleyici bulunamadi.
echo Visual Studio Build Tools veya MinGW kurulu olmali.
pause
exit /b 1

:done
if %errorlevel% == 0 (
    echo.
    echo === Basarili! PasteKeyboard.exe hazir ===
) else (
    echo.
    echo === Derleme basarisiz ===
    pause
)
