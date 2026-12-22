copy Makefile.usr Makefile
path .\bin
mingw32-make.exe clean
del advcfg.exe
del advmenu.exe
del advv.exe
mingw32-make.exe
pause