@echo off
:: current working direcotry
set build_root=%CD%

::set default build params
set build_platform=Win32

:: parse arguments
:initial
if "%1"=="" goto done
set aux=%1
if "%aux:~0,1%"=="-" (
   set nome=%aux:~1,250%
) else (
   set "%nome%=%1"
   set nome=
)
shift
goto initial
:done

:: check if we have cmake.exe on path
where /q cmake.exe >nul 2>&1
IF %errorlevel% NEQ 0 (
    echo setting up cmake enviroment ...
    call set_cmake_path.bat
) else (
    echo find cmake.exe in your path settings.
)

:: check if we have msbuild.exe on path
where /q msbuild.exe >nul 2>&1
IF %errorlevel% NEQ 0 (
    echo setting up msbuild enviroment ...
    call set_msbuild_path.bat
) else (
    echo find msbuild.exe in your path settings.
)

:: set Qt5 path
:: check if we have cmake.exe on path
where /q qmake.exe >nul 2>&1
IF %errorlevel% NEQ 0 (
    echo setting up Qt5 enviroment ...
    if /I %build_platform%==win32 (
        call set_qt5_32_path.bat
    ) else if /I %build_platform%==x64 (
        call set_qt5_64_path.bat
    )
) else (
    echo find qmake.exe in your path settings.
)

REM start /B /MIN C:\Qt\Tools\QtCreator\bin\qtcreator.exe
start C:\Qt\Tools\QtCreator\bin\qtcreator.exe