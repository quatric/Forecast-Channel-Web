# Wii Forecast Channel — native PC port source

This tree contains the Forecast Channel game code from
[doldecomp/forecast](https://github.com/doldecomp/forecast) on top of the
native PC backend of the Wii News Channel port
([hotlandsoftware/wii-news-channel](https://github.com/hotlandsoftware/wii-news-channel),
`pc-port` branch).

The game code under `src/channel/` and the NW4R code under `src/nw4r/` are
compiled for the PC. The Wii SDK (`src/revolution`), MSL, the runtime, MetroTRK
and the Operations Guide viewer are not: `src/pc/` provides the SDK API and the
host libc replaces MSL, exactly as in the News port.

## Build

Requirements: a 32-bit x86 toolchain with C++17 (i686 MinGW-w64 on Windows,
32-bit gcc on Linux), CMake 3.24+, Ninja, and the 32-bit development packages of
SDL3, libcurl and OpenGL.

```sh
cmake -S pc -B build-win32 -G Ninja
ninja -C build-win32
build-win32/forecastchannel.exe --help
```

For the shipping build:

```sh
cmake -S pc -B build-win32 -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build-win32
```

## Game data

The program reads the channel's WAD contents at run time. Copy them from the
runnable package at the top of the repository:

```sh
cp -r ../weather/orig ./orig
```

`orig/HAFP/contents` is the default `--contents` directory.

## Run

```sh
FORECASTCHANNEL_AREA=eur FORECASTCHANNEL_COUNTRY=0x6E000000 FORECASTCHANNEL_LANG=en \
  ./build-win32/forecastchannel.exe --contents orig/HAFP/contents
```

Use `--offline --news-dir news-local` to run from the bundled PAL/UK files. The
offline clock starts on the date of the newest `forecast.bin`, because the
channel rejects data it considers out of date; `--date YYYY-MM-DDTHH:MM`
overrides it.

`forecastchannel.exe --help` lists every option (window size, aspect ratio,
language, TV mode, screenshots, scripted input, render scale, MSAA, and the
`--purist` switch that disables the PC enhancements).

## Credits and licensing

Game code: the [doldecomp/forecast](https://github.com/doldecomp/forecast)
decompilation (CC0 1.0). PC backend: the
[wii-news-channel](https://github.com/hotlandsoftware/wii-news-channel)
`pc-port` branch (CC0 1.0). WiiLink provided the PAL WAD and the revived
forecast server. The extracted channel assets are Nintendo's and are not
covered by CC0; see the top-level `README.md`.
