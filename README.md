# Overheat(2d platformer)

## How to run it?
go to bin -> release -> overheat-pf-proj.exe

## How to make changes and then compile it:
### Clone or download this repository
```  
git clone https://github.com/ahad-rs/overheat-pf-proj.git 
```
### Generate Solution Files

Run this build script to generate your Visual Studio solution:
```
build-VisualStudio2026.bat
```
### Build the Project
Compile your project using msbuild with the target solution file:
```
msbuild .\overheat-pf-proj.slnx /p:Configuration=Release /p:Platform=x64
```
Note: Your source code files are located in the src/ directory (e.g., src/main.c or src/main.cpp). Add or edit your code there before building. Refer to https://www.raylib.com/cheatsheet/cheatsheet.html to learn about raylib
