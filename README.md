# Tracker CE: USB keyboard experiment (unofficial)

> **Unofficial personal fork. Not affiliated with, endorsed by, or supported by Polyend.**
> It is not an official port, release or Polyend project. Polyend's official
> Community Edition repository is **[polyend/tracker-ce](https://github.com/polyend/tracker-ce)**,
> and official firmware is only available there and from Polyend. Don't contact
> Polyend about anything in this fork.
>
> "Polyend" and "Tracker" are trademarks of Polyend Sp. z o.o., used here only to say
> which hardware and source code this experiment is for.

## What this is

A hobby experiment on top of Polyend's open-source Tracker CE code. It lets the
**original Tracker (MK66) only** read a **USB keyboard** on its USB-C port, through a
powered USB-C hub. Keys are mapped to the Tracker's buttons, pads and encoder. It's
off by default, and is switched on by a file on the SD card.

* Details, key map, setup, risks and recovery: [`docs/usb_keyboard.md`](docs/usb_keyboard.md)
* The changes are all on branch `usb-keyboard`, one commit on top of upstream `main`.
* There are no builds, releases or support here. Build it yourself, at your own risk.
  Read the disclaimer and the emergency-recovery steps in the upstream README first.

Anyone is welcome to reuse or build on this work, under the same terms as the rest of
the source (see [`LICENSE`](LICENSE): MIT for the source, with Polyend's restrictions on
selling firmware builds or clones). The bundled NXP USB host stack is BSD-3-Clause.

## Upstream

Everything else in this repository is Polyend's Tracker CE, unchanged. Polyend's own
README, including its support and warranty disclaimer, is kept as
[`README.upstream.md`](README.upstream.md).
