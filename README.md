# Novey Chess ♟

Chess for the **Novey 118 Plus** push-button phone (Spreadtrum SC6531E).
Written in C on top of [fpdoom](https://github.com/ilyakurdyukov/fpdoom).

![screenshots](screenshots/screens.png)

- Play against the phone (3 levels) or with a friend
- All rules: castling, en passant, promotion, check, mate, draws
- Runs over USB from a PC, or from the phone's own memory (experimental)

## Run it (Windows)

1. Download [`libc_server64.zip`](https://github.com/ilyakurdyukov/fpdoom/releases) from fpdoom releases and unzip it.
2. Copy `prebuilt/chess.bin`, `prebuilt/keymap.bin` and `windows/shaxmat.bat` into that folder.
3. Install the USB driver once with [Zadig](https://zadig.akeo.ie): *Device → Create New Device*, USB ID `1782` `4D00`, driver **WinUSB**.
4. Start `shaxmat.bat`. Take the battery out and put it back, hold **#** and plug in the cable.

## Controls

| Key | Action |
|---|---|
| Arrows or 2 4 6 8 | move cursor |
| 5 or center | select / move |
| Left soft key | undo |
| Right soft key | cancel |
| \* | flip board |
| 0 | menu |

## Install into the phone (experimental)

The phone keeps working as a normal phone. Hold **9** while turning it on to open chess.

> ⚠️ This writes to the phone's flash and is **not fully tested yet**.
> Make a full backup first:
> `spd_dump fdl nor_fdl1.bin 0x40004000 read_flash 0x80000003 0 4M flash.bin`
> The addresses below are for this exact firmware only.

Copy everything from `prebuilt/` and `windows/` next to `spd_dump.exe` and run in order:

1. `test1_mustaqil.bat`: test from RAM, writes nothing
2. `yozish1_shaxmat.bat`: writes chess to free flash at `0x3A2000`
3. `test2_yuklovchi.bat`: test the loader from RAM, writes nothing
4. `yozish2_yuklovchi.bat`: writes the loader to `0x38D000` and points the firmware entry (`0x24`) to it

Undo: `ochirish.bat` restores the original entry (`0x7E1E0`).

## Build

```sh
git clone https://github.com/ilyakurdyukov/fpdoom
git clone <this repo> fpdoom/chess
make -C fpdoom/pack_reloc
cd fpdoom/chess
make TOOLCHAIN=arm-none-eabi CHIP=1           # chess.bin (USB)
make -f Makefile.sa TOOLCHAIN=arm-none-eabi   # chess_sa.bin (standalone)
make -C flashboot TOOLCHAIN=arm-none-eabi     # flashboot.bin (loader)
```

Tests on PC: `gcc -O2 -I. pc/perft_test.c chess.c -o perft && ./perft`

## Notes

- The firmware keymap has `0` instead of `0xFFFF` in empty cells, so fpdoom can't find it.
  `tools/extract_keymap.py` makes a working `keymap.bin` from a firmware dump.
- Phone: SC6531E, 128×160 GC9106 screen, 4 MB RAM, 4 MB flash, boot key **#**.

## Credits

[fpdoom](https://github.com/ilyakurdyukov/fpdoom) and [spreadtrum_flash](https://github.com/ilyakurdyukov/spreadtrum_flash) by Ilya Kurdyukov (public domain).
