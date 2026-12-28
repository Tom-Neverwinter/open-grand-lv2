@echo off
rem Builds the Windows plugin and app into build-plugin. Needs Visual Studio 2022 with C++, LLVM and Python 3.
rem CPU: x86-64-v2 runs on any PC from about 2010 on.
setlocal
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -version [17^,18^) -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set CLANG=%ProgramFiles:\=/%/LLVM/bin/clang-cl.exe
cmake -S "%~dp0." -B "%~dp0..\build-plugin" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_C_COMPILER=%CLANG%" "-DCMAKE_CXX_COMPILER=%CLANG%" "-DCMAKE_CXX_FLAGS=/EHsc -march=x86-64-v2" || exit /b 1
cmake --build "%~dp0..\build-plugin" || exit /b 1
