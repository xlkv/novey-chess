@echo off
cd /d "%~dp0"
echo.
echo  Yuklovchini o'chirish: telefon proshivkasini asl holiga qaytaradi (entry = 0x7e1e0).
echo  Telefonni ulang: kabelni uzing, batareyani chiqarib qayta qo'ying, # ni bosib turib ulang
echo.
spd_dump --wait 300 fdl nor_fdl1.bin 0x40004000 write_word fw+0x24 0x7e1e0 read_flash 0x80000003 0 0x1000 verify_hdr.bin
if %ERRORLEVEL% neq 0 goto end
powershell -NoProfile -Command "$h=[IO.File]::ReadAllBytes('verify_hdr.bin'); if([BitConverter]::ToUInt32($h,0x24) -eq 0x7e1e0){ 'TEKSHIRUV: OK - asl holiga qaytdi' } else { 'TEKSHIRUV: XATO' }"
:end
pause
