@echo off
cd /d "%~dp0"
echo.
echo  YOZISH 2: yuklovchini o'rnatish. Shundan keyin 9 ni bosib turib yoqsangiz shaxmat ochiladi.
echo  So'ralganda yes deb yozing.
echo  Telefonni ulang: kabelni uzing, batareyani chiqarib qayta qo'ying, # ni bosib turib ulang
echo.
spd_dump --wait 300 fdl nor_fdl1.bin 0x40004000 erase_flash fw+0x38d000 4K write_data fw+0x38d000 0 0 flashboot.bin write_word fw+0x38d004 0x7e1e0 write_word fw+0x24 0x38d000 read_flash 0x80000003 0 0x1000 verify_hdr.bin read_flash 0x80000003 0x38d000 0x1000 verify_loader.bin
if %ERRORLEVEL% neq 0 goto end
powershell -NoProfile -Command "$h=[IO.File]::ReadAllBytes('verify_hdr.bin'); $l=[IO.File]::ReadAllBytes('verify_loader.bin'); $f=[IO.File]::ReadAllBytes('flashboot.bin'); $e=[BitConverter]::ToUInt32($h,0x24); $o=[BitConverter]::ToUInt32($l,4); $ok=($e -eq 0x38d000) -and ($o -eq 0x7e1e0); for($i=8;$i -lt $f.Length;$i++){ if($f[$i] -ne $l[$i]){ $ok=$false; break } }; if($ok){ 'TEKSHIRUV: OK - yuklovchi o`rnatildi' } else { 'TEKSHIRUV: XATO - ochirish.bat ni ishga tushiring' }"
:end
pause
