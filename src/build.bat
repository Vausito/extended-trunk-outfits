@echo off
rem Builds trunk_outfits.asi with Visual Studio 2022 (x64 tools).
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /O2 /EHa /LD /MT trunk_outfits.cpp /Fe:trunk_outfits.asi kernel32.lib /link /NOIMPLIB || exit /b 1
del trunk_outfits.exp
