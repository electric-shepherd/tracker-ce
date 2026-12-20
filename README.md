# UNOFFICIAL: USB keyboard experiment for the original Polyend Tracker

> [!WARNING]
> **This is NOT an official Polyend repository, port, release or product.**
> It's an unofficial personal experiment. Polyend doesn't make, endorse, review or
> support it, and there are no releases, builds or support here.
> **Don't contact Polyend about anything in this repository.**
>
> **It exists only to add USB keyboard support to the original Tracker (MK66).**
> Nothing else is changed. Sometimes, I just want to use a full sized keyboard. I thought
> others may feel the same so I'm sharing here. A usb-c hub that will accept a keyboard and power
> is required. 
>
> For the official Tracker Community Edition, go to
> **[github.com/polyend/tracker-ce](https://github.com/polyend/tracker-ce)**.

## What it adds

On the **original Tracker only** (not Tracker+ or Tracker Mini), a **USB keyboard** can
work through a powered USB-C hub on the Tracker's USB-C port. Keys are mapped to the
Tracker's buttons, pads and encoder. It's off unless a file named `.usbkeyboard` is in
the SD card's root folder.

How it works, the key map, setup, risks and recovery:
[`docs/usb_keyboard.md`](docs/usb_keyboard.md).

## Before you use it

* **Use it at your own risk.** It's experimental, tested on one Tracker with one keyboard and hub.
* **Build it yourself.** No firmware files are provided. Builds are named **CEkb**, not
  CE, so they can't be mistaken for official firmware.
* Read the warranty disclaimer and the emergency-recovery steps in Polyend's own README,
  [`README.upstream.md`](README.upstream.md), before flashing anything.

## Reuse and credit

All the Tracker firmware source is Polyend's Tracker CE, used under its licence
([`LICENSE`](LICENSE)). Anyone may reuse or build on the USB keyboard additions under
the same terms. The bundled NXP USB host stack is BSD-3-Clause.
"Polyend" and "Tracker" are trademarks of Polyend Sp. z o.o., named here only to say
which hardware this is for.
