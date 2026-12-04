@echo off
rem build.bat -- SoapySDRPlay3's module (sdrPlaySupport.dll) for AVM's Windows
rem release: built with MSVC (as conda-forge's SoapySDR.dll, which AVM bundles,
rem was -- the module uses SoapySDR's C++ interface) against that SoapySDR and
rem the SDRplay API's headers / import library.
rem
rem Needs: Visual Studio 2022 (C++), git, cmake, the SDRplay API installed
rem (https://www.sdrplay.com/api/), AVM's conda environment (%LOCALAPPDATA%\AVM\env).
rem Leaves sdrPlaySupport.dll, LICENSE.txt and VERSION here for package_windows.ps1.
setlocal
set HERE=%~dp0
set ENV=%LOCALAPPDATA%\AVM\env
set API=%ProgramFiles%\SDRplay\API
if not exist "%API%\inc\sdrplay_api.h" (echo no SDRplay API in "%API%" -- install it first & exit /b 1)
if not exist "%ENV%\Library\lib\SoapySDR.lib" (echo no SoapySDR in "%ENV%" & exit /b 1)
call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo || exit /b 1
rem cmake: Visual Studio's own when none is on the PATH
where cmake >nul 2>nul || set "PATH=%DevEnvDir%CommonExtensions\Microsoft\CMake\CMake\bin;%DevEnvDir%CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

set SRC=%HERE%src
if not exist "%SRC%" git clone --depth 1 https://github.com/pothosware/SoapySDRPlay3 "%SRC%" || exit /b 1
cmake -S "%SRC%" -B "%SRC%\build" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release ^
  -DSoapySDR_DIR="%ENV%\Library\cmake" ^
  -DLIBSDRPLAY_INCLUDE_DIRS="%API%\inc" -DLIBSDRPLAY_LIBRARIES="%API%\x64\sdrplay_api.lib" || exit /b 1
cmake --build "%SRC%\build" || exit /b 1

copy /y "%SRC%\build\sdrPlaySupport.dll" "%HERE%" >nul || exit /b 1
copy /y "%SRC%\LICENSE.txt" "%HERE%" >nul
git -C "%SRC%" log -1 --format=%%h > "%HERE%VERSION"
echo built %HERE%sdrPlaySupport.dll
