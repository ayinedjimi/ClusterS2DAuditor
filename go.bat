@echo off
REM Script de compilation pour ClusterS2DAuditor
REM Ayi NEDJIMI Consultants

echo ====================================
echo Compilation de ClusterS2DAuditor
echo ====================================
echo.

where cl.exe >nul 2>&1
if %ERRORLEVEL% NEQ 0 (
    echo Erreur: Compilateur MSVC non trouve.
    echo Veuillez executer ce script depuis "Developer Command Prompt for VS"
    pause
    exit /b 1
)

echo Compilation en cours...
cl.exe /EHsc /W4 /std:c++17 ^
    /D UNICODE /D _UNICODE /D _WIN32_DCOM ^
    /Fe:ClusterS2DAuditor.exe ^
    ClusterS2DAuditor.cpp ^
    comctl32.lib wbemuuid.lib ole32.lib oleaut32.lib user32.lib gdi32.lib shell32.lib

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ====================================
    echo Compilation reussie!
    echo Executable: ClusterS2DAuditor.exe
    echo ====================================
    echo.
    echo IMPORTANT: Necessite privileges administrateur et acces au cluster
    echo.
    if exist ClusterS2DAuditor.obj del ClusterS2DAuditor.obj
) else (
    echo.
    echo ====================================
    echo Echec de la compilation
    echo ====================================
    pause
    exit /b 1
)

pause
