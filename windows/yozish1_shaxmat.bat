@echo off
cd /d "%~dp0"
echo.
echo  YOZISH 1: shaxmatni telefon xotirasining BO'SH qismiga yozish (0x3a2000)
echo  Telefonning oddiy ishiga ta'sir qilmaydi. So'ralganda yes deb yozing.
echo  Telefonni ulang: kabelni uzing, batareyani chiqarib qayta qo'ying, # ni bosib turib ulang
echo.
spd_dump --wait 300 fdl nor_fdl1.bin 0x40004000 erase_flash fw+0x3a2000 0x9000 write_data fw+0x3a2000 0 0 chess_flash.img read_flash 0x80000003 0x3a2000 0x9000 verify_chess.bin
if %ERRORLEVEL% neq 0 goto end
powershell -NoProfile -Command "$a=[IO.File]::ReadAllBytes('chess_flash.img'); $b=[IO.File]::ReadAllBytes('verify_chess.bin'); $ok=$true; for($i=0;$i -lt $a.Length;$i++){ if($a[$i] -ne $b[$i]){ $ok=$false; break } }; if($ok){ 'TEKSHIRUV: OK - shaxmat xotiraga to`g`ri yozildi' } else { 'TEKSHIRUV: XATO' }"
:end
pause
