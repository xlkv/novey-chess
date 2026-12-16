@echo off
cd /d "%~dp0"
echo.
echo  SHAXMAT: telefonni ulang
echo  1) kabelni uzing, batareyani chiqarib qayta qo'ying
echo  2) # tugmasini bosib turib kabelni ulang
echo.
spd_dump --wait 300 fdl nor_fdl1.bin 0x40004000 fdl chess.bin ram
if %ERRORLEVEL% neq 0 goto end
libc_server -- --bright 50 --keymap keymap.bin chess
:end
pause
