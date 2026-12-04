@echo off
setlocal
chcp 65001 >nul

set "QT_BIN=D:\develop\Qt\6.11.2\mingw_64\bin"
set "MINGW_BIN=D:\develop\Qt\Tools\mingw1310_64\bin"
set "PATH=%QT_BIN%;%MINGW_BIN%;%PATH%"
set "BUILD_DIR=%~dp0build\Desktop_Qt_6_11_2_MinGW_64_bit_Debug"
set "SERVER_EXE=%BUILD_DIR%\server\release\ChatServer.exe"
set "CLIENT_EXE=%BUILD_DIR%\client\release\ChatClient.exe"

if not exist "%SERVER_EXE%" goto missing
if not exist "%CLIENT_EXE%" goto missing

echo Starting chat server on port 5000...
start "ChatServer" "%SERVER_EXE%" --auto-start --port 5000
timeout /t 2 /nobreak >nul

echo Starting three chat clients...
start "ChatClient-Alice" "%CLIENT_EXE%" --auto-connect --host 127.0.0.1 --port 5000 --name Alice
start "ChatClient-Bob" "%CLIENT_EXE%" --auto-connect --host 127.0.0.1 --port 5000 --name Bob
start "ChatClient-Carol" "%CLIENT_EXE%" --auto-connect --host 127.0.0.1 --port 5000 --name Carol

echo Chat room started. Close the four windows to exit.
exit /b 0

:missing
echo Build output not found.
echo Please build ChatRoom.pro in Qt Creator first, then run this script again.
pause
exit /b 1
