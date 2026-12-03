# CHIP-8 Emulator
 
A [CHIP-8](https://en.wikipedia.org/wiki/CHIP-8) emulator written in C17, using SDL2 for graphics.
 
> **🚧 Work in progress:** only part of the instruction set is implemented so far, so most ROMs won't run fully yet.
 
## Status
 
**Implemented**
- 64×32 display, scaled 20× in an SDL window
- Built-in hex font, with ROMs loaded at `0x200`
- Opcodes: `00E0` (clear screen), `00EE` (return), `1NNN` (jump), `2NNN` (call),
  `6XNN` (set VX), `7XNN` (add to VX), `ANNN` (set I) and `DXYN` (draw sprite)
 
**Not done yet**
- The remaining opcodes (conditional skips `3XNN`–`5XY0`/`9XY0`, arithmetic and logic `8XY_`, `BNNN`, `CXNN`, `EX__` and `FX__`)
- Keypad input
- Delay and sound timers, and the beep
- Command-line options (colors, scale and so on)
 
## Building
 
You need a C compiler, `make` and the SDL2 development package.
 
| OS | Install SDL2 |
|---|---|
| Debian / Ubuntu | `sudo apt install libsdl2-dev` |
| macOS | `brew install sdl2` |
| Windows | Use [MSYS2](https://www.msys2.org/) (UCRT64): `pacman -S make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2` |
 
Then:
 
```sh
make          # normal build
make debug    # also prints each instruction as it runs
```
 
## Usage
 
```sh
./chip8 path/to/rom.ch8
```
 
| Key | Action |
|---|---|
| `Space` | Pause / resume |
| `Esc` | Quit |
 
## License
 
[MIT](LICENSE)
 
