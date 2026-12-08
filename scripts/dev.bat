@echo off
SETLOCAL

:: Run watchexec targeting cmd.exe as the execution shell
watchexec -r --shell=cmd -e cc,h,cpp,hpp,txt,env -i build -i logs -- ^
    "cmake --build build && .\build\where_am_i_server.exe"

ENDLOCAL
