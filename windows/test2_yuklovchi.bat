@echo off
cd /d "%~dp0"
echo.
echo  TEST 2: yuklovchi xotiradagi shaxmatni topib ishga tushiradimi? (faqat RAM, hech narsa YOZILMAYDI)
echo  Telefonni ulang: kabelni uzing, batareyani chiqarib qayta qo'ying, # ni bosib turib ulang
echo.
spd_dump --wait 300 fdl flashboot.bin 0x40004000
echo.
echo  "ver expected" yozuvi chiqsa - bu normal. Telefon ekraniga qarang.
pause
