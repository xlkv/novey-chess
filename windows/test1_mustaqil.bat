@echo off
cd /d "%~dp0"
echo.
echo  TEST 1: shaxmat kompyutersiz ishlaydimi? (faqat RAM, telefonga hech narsa YOZILMAYDI)
echo  Telefonni ulang: kabelni uzing, batareyani chiqarib qayta qo'ying, # ni bosib turib ulang
echo.
spd_dump --wait 300 fdl nor_fdl1.bin 0x40004000 fdl chess_sa.bin ram
echo.
echo  "timeout reached" yozuvi chiqsa - bu normal.
echo  Endi kabelni UZING: shaxmat telefonda kompyutersiz ishlab turishi kerak.
pause
