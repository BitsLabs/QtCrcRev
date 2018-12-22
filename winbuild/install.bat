@echo off

set build_root=%CD%
set target_project=INSTALL.vcxproj

::set default build params
set build_config=debug
set build_platform=Win32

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

::sanity check for build_platform
if /I %build_platform%==Win32 (
	if not exist "%build_root%\build\Win32" (
		echo cannot find Win32 build directory, please run build.bat command first.
		goto error )
) else if /I %build_platform%==x64 (
	if not exist "%build_root%\build\x64" (
		echo cannot find x64 build directory, please run build.bat command first.
		goto error )
) else (
	echo unsupported build_platform: %build_platform%.
	echo Options are:
	echo       Win32: for 32bit applications, default value.
	echo         x64: for 64bit applications
	goto error
)

:: sanity check for build_config
if /I %build_config%==debug (
	if not exist "%build_root%\build\%build_platform%\debug" (
		echo cannot find debug_%build_platform% build directory, please run build.bat command first.
		goto error )
) else if /I %build_config%==release (
	if not exist "%build_root%\build\%build_platform%\release" (
		echo cannot find release_%build_platform% build directory, please run build.bat command first.
		goto error )
) else if /I %build_config%==RelWithDebInfo (
	if not exist "%build_root%\build\%build_platform%\RelWithDebInfo" (
		echo cannot find release_%build_platform% build directory, please run build.bat command first.
		goto error )
) else if /I %build_config%==MinSizeRel (
	if not exist "%build_root%\build\%build_platform%\MinSizeRel" (
		echo cannot find release_%build_platform% build directory, please run build.bat command first.
		goto error )
) else (
    echo unsupported build_config: %build_config%.
    echo Options are:
    echo            debug: for debug version, default value.
    echo          release: for release version
    echo   RelWithDebInfo: for release version with debug info
    echo       MinSizeRel: for release version with minisize
    goto error
)

:: Configuration summaries
set build_dir=%build_root%\build\%build_platform%\%build_config%
set build_project=%build_dir%\install.vcxproj
echo ================================================================================
echo build_config   = %build_config%
echo build_platform = %build_platform%
echo working_dir    = %working_dir%
echo build_dir      = %build_dir%
echo build_project  = %build_project%
echo ================================================================================

:: sanity check for install.vcxproj
cd "%build_root%\build\%build_platform%\%build_config%"
::if not exist "%build_root%\build\%build_platform%\%build_config%\%target_project%" (
if not exist %build_project% (
	echo cannot find installation config file: %target_project%, please run build.bat command first.
	goto error
)

:: start installation
msbuild /p:Configuration=%build_config% /p:platform=%build_platform% %target_project%
IF %errorlevel% NEQ 0 (
	cd %build_root%
	goto error
)

:success
cd %build_root%
echo installation for build_config: %build_config%, build_platform: %build_platform% done.
EXIT /B 0


:error
echo installation for build_config: %build_config%, build_platform: %build_platform% failed
cd %build_root%
goto halt 2>nul
