@echo off
rem Build and run the C++ unit tests for the game rules (casino, submarine, crew).
rem Usage: SourceArt\Tools\run_unit_tests.bat   (needs Visual Studio 2026 with the C++ tools)
set PATH=%PATH%;C:\Program Files (x86)\Microsoft Visual Studio\Installer
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set SRC=%~dp0..\..\Source\MyProject
set FAIL=0
call :one phase19\tests test_casino_math
call :one phase20\tests test_submarine_math
call :one phase21\tests test_crew_math
call :one phase16\tests test_sea_path
call :one phase22\tests test_jet_math
call :one phase22\tests test_jet_stovl
if %FAIL%==0 (echo ALL UNIT TESTS PASSED) else (echo SOME UNIT TESTS FAILED)
exit /b %FAIL%

:one
pushd "%~dp0%1"
cl /nologo /EHsc /std:c++17 /utf-8 /I "%SRC%" %2.cpp >nul || (echo BUILD FAILED: %2 & set FAIL=1 & popd & exit /b 0)
.\%2.exe || (echo TEST FAILED: %2 & set FAIL=1)
popd
exit /b 0
