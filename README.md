[![windows](https://github.com/renatus-novus-x/lib_joyport_u/workflows/windows/badge.svg)](https://github.com/renatus-novus-x/lib_joyport_u/actions?query=workflow%3Awindows)
[![macos](https://github.com/renatus-novus-x/lib_joyport_u/workflows/macos/badge.svg)](https://github.com/renatus-novus-x/lib_joyport_u/actions?query=workflow%3Amacos)
[![ubuntu](https://github.com/renatus-novus-x/lib_joyport_u/workflows/ubuntu/badge.svg)](https://github.com/renatus-novus-x/lib_joyport_u/actions?query=workflow%3Aubuntu)

# lib_joyport_u

`lib_joyport_u` is a cross-platform C library for JoyPortUkun serial I/O.

This repository is currently positioned as a sample application for the library.
It includes a small polling example that demonstrates how to:

- open a JoyPortUkun serial device
- run the version handshake by sending `'v'`
- switch to command mode (`0x37` or `0x32`)
- configure the 8255-compatible control word
- read joystick state through `0x3A`, `0x3B`, and `0x3C`

The implementation is based on the protocol observed in the `PPI.java` implementation from the `XEiJ+t11` fork.

## Repository description

Cross-platform C library for JoyPortUkun serial I/O

## Files

- `src/joyportukun.h` - header-only `lib_joyport_u` API and implementation
- `src/main.c` - sample polling application for the library
- `CMakeLists.txt` - CMake build file

## Build with CMake

```sh
cmake -S . -B build
cmake --build build --config Release
```

Typical executable locations:

```text
Windows: build\Release\sample.exe
macOS  : build/sample
Ubuntu : build/sample
```

## Run

```text
Windows: build\Release\sample.exe COM5
macOS  : ./build/sample /dev/cu.usbmodemXXXX
Ubuntu : ./build/sample /dev/ttyACM0
```

Replace the serial port name with the one used by your JoyPortUkun device.

## Notes

- The original Java code requests `480000000` baud.
- On Windows, the sample first tries `480000000` and falls back to `115200` if the driver rejects the requested baud rate.
- On macOS, the sample configures portable raw serial settings and also tries `IOSSIOSPEED` for `480000000`, falling back silently if the driver does not accept it.
- On Ubuntu, the sample uses portable raw serial settings at `115200` for maximum build portability. This can be extended later if you want a Linux-specific high-speed path.
- The current example uses command mode because it is easier to control from a standalone C program.
- Port A and Port B are decoded as active-low joystick inputs.
- The implementation is fully contained in `src/joyportukun.h`.

## Download

- [sample.exe (windows)](https://raw.githubusercontent.com/renatus-novus-x/lib_joyport_u/main/bin/sample.exe)
