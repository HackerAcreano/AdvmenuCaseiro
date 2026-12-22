@echo off
copy Makefile.usr Makefile
path c:\Mingw\bin
mingw32-make.exe
pause