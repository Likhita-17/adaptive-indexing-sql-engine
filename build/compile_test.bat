@echo off
cd /d "E:\C++ MINI SQL ENGINE"
C:\msys64\mingw64\bin\g++.exe -std=gnu++17 -Iinclude -c src\main.cpp -o build\test_main.obj 2>&1
echo EXIT_CODE=%ERRORLEVEL%
