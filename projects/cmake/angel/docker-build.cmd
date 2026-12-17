@echo off
rem Builds angel for Linux in a docker container. Result: build\linux-out\angel
rem Usage: docker-build.cmd [clean]   (set ANGEL_FULLY_STATIC=ON or BUILD_TYPE=Debug to override)
setlocal
set "HERE=%~dp0"
pushd "%HERE%..\..\.."
set "ROOT=%CD%"
popd
set "IMAGE=sonia-angel-build"
set "VOLUME=sonia-angel-build-cache"
if "%BUILD_TYPE%"=="" set "BUILD_TYPE=Release"
if "%ANGEL_FULLY_STATIC%"=="" set "ANGEL_FULLY_STATIC=OFF"

docker build -t %IMAGE% "%HERE%."
if errorlevel 1 exit /b 1
if /I "%~1"=="clean" docker volume rm -f %VOLUME% >nul
if not exist "%ROOT%\build\linux-out" mkdir "%ROOT%\build\linux-out"

docker run --rm -v "%ROOT%:/src:ro" -v %VOLUME%:/build -v "%ROOT%\build\linux-out:/out" ^
    -e BUILD_DIR=/build -e OUT_DIR=/out -e SOURCE_DIR=/src -e BUILD_TYPE=%BUILD_TYPE% -e ANGEL_FULLY_STATIC=%ANGEL_FULLY_STATIC% ^
    %IMAGE% bash /src/projects/cmake/angel/build.sh
exit /b %ERRORLEVEL%

