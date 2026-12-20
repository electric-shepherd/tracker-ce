#ifndef SOURCE_USBKEYBOARDHOST_H_
#define SOURCE_USBKEYBOARDHOST_H_

#include <stdint.h>

class PlatformImpl;

// USB keyboard support for the original Tracker (MK66).
//
// The Tracker's USB-C port is wired to the MK66 USB0 (full-speed OTG) controller,
// which the stock firmware runs as a device only. When the SD card holds the file
// /.usbkeyboard at boot, this module takes USB0 away from the Teensy device stack,
// runs it as a host with the NXP KHCI host driver (plus hub and HID class drivers),
// and turns boot-protocol keyboard reports into Tracker button, pad and encoder
// events. While it runs, the port does not connect to a computer.
// Delete /.usbkeyboard and power-cycle to get the normal USB port back.
namespace UsbKeyboardHost
{
    void update(PlatformImpl* platform); // call from the main loop
    bool isActive();
}

#endif /* SOURCE_USBKEYBOARDHOST_H_ */
