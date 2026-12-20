# USB keyboard on the original Tracker (experimental, unofficial)

> **Unofficial.** This is a personal hobby experiment in a fork of Tracker CE. It's not
> affiliated with, endorsed by, or supported by Polyend, and it isn't an official port
> or release. Official firmware: [polyend/tracker-ce](https://github.com/polyend/tracker-ce).

Experimental addition to Tracker CE: a USB keyboard on the USB-C port of the
**original Tracker (MK66) only**.

## What it does

The stock firmware runs the USB-C port (MK66 USB0, full-speed OTG) as a USB device
only. With the file `/.usbkeyboard` in the SD card root, this build switches USB0 to
**host** mode 1.5 s after boot. It uses the NXP KHCI host stack with the hub and HID
class drivers, reads a boot-protocol keyboard, and feeds the keys into the Tracker's
own button and pad drivers (`Keys::injectEvent`). So holds, Shift combos and
`isButtonPressed()` work as they do for the real keys.

While host mode runs, the port does not connect to a computer: no USB MIDI, audio
or storage. Without `/.usbkeyboard` the firmware behaves like stock CE.

## Hardware needed

The Tracker cannot power a keyboard itself. Use a **powered USB-C hub**: the Tracker
goes on the hub's upstream (host) USB-C plug, a charger goes in the hub's
power-delivery port, and the keyboard goes in a USB-A port.

## Key map

| Keyboard | Tracker |
|---|---|
| Arrows | Up / Down / Left / Right |
| Space | Play |
| Enter | Rec |
| Shift | Shift |
| Ctrl | Copy |
| Insert | Insert |
| Delete, Backspace | Delete |
| Esc | Pattern |
| Tab | Song |
| F1–F8 | the 8 buttons under the screen |
| F9 / F10 / F11 / F12 | Note / Instr / Vol / Fx |
| Alt+1 … Alt+0 | Params, Performance, File, Config, Master, Sample Load, Sample Play, Sample Edit, Sample Rec, Song |
| Page Up / Page Down | encoder +1 / −1 (repeats while held) |
| `1`…`=` row | top pad row (pads 0–11) |
| `Q`…`]` row | pads 12–23 |
| `A`…`\` row | pads 24–35 |
| `Z`…`/` row | bottom pad row (pads 36–45) |

The table is in `platforms/mk66/source/UsbKeyboardHost.cpp` (`lookup()`).

## Status popups

The Tracker shows: `USB keyboard mode`,
`USB hub ready`, `Keyboard ready VID:PID`, `Keyboard removed`,
`USB device failed`, `USB host error step N status M`. Every device, including the ones it ignores, goes to `/usbkeyboard.log` on the card.

## Tested

2026-12-20: works on an original Tracker. Setup: Apple Magic
Keyboard 05AC:0267 (USB-C cable; it uses its boot-keyboard interface 1) through a
Generic 4-Port USB 2.0 Hub 04E8:A020, powered by a charger. "Keyboard ready" appeared
and the keys work. The hub's USB-C port didn't pass the keyboard through on the Mac
either; another hub port did.

## Known risks

- **USB clock.** At 180 MHz the USB clock is the IRC48M oscillator. In device mode it
  is trimmed against the computer's SOF packets, which a host doesn't have. It runs
  untrimmed here. Keyboards are low-speed and tolerant, but this is the first thing
  to suspect if enumeration fails.
- **USB-C roles.** The port is wired as a power sink/device. A powered hub that
  back-feeds 5 V to its upstream port should still see the Tracker. Some hubs may
  not.
- Boot-protocol keyboards only. One keyboard at a time.

## Build

```
make original        # needs agt/10.3 (GNU Arm 10.3-2021.10)
```

Builds from this fork call themselves **CEkb** (`PolyendTracker_CEkb_<version>.ptf`, and
`<version> CEkb` under Config > Firmware), so they can't be mistaken for official
Polyend CE firmware.

Changes against CE: `platforms/mk66/3rdparty/UsbHost/` (NXP host stack, BSD-3,
`nxp/UPSTREAM` has the commit; `osa_tracker.c` is a non-blocking OSA; `usbkbd_host.c`
is the glue), `source/UsbKeyboardHost.*`, hooks in `usb_dev.c` (ISR routing),
`UsbImpl.cpp`, `PlatformImpl.cpp`, `Keys.*`, `ButtonsBaseImpl.h`, `mtActions.cpp`
(`onUsbHostStatus`), linker script (host .bss in SRAM_U), makefile (includes,
`SDK_DEBUGCONSOLE=2`).

## Recovery

The bootloader runs on a separate MCU. Keep a stock `.ptf` in `/Firmware/`. If a build
won't boot, press the recessed reset pinhole on the bottom and it reflashes from the
card. To leave keyboard mode, delete `/.usbkeyboard` with a card reader and
power-cycle.

## Reuse

Anyone is welcome to build on this. The additions are under the same MIT terms as
the rest of Tracker CE's source (see `LICENSE`, Part 1). The vendored NXP USB host
stack is BSD-3-Clause (`platforms/mk66/3rdparty/UsbHost/nxp/LICENSE`).
