/*
 * USB keyboard host glue for the original Tracker (MK66 USB0, NXP KHCI host stack).
 *
 * Kept in C and apart from the Teensy core because the NXP device headers
 * (MK66F18.h) and the Teensy ones (kinetis.h) define the same register names.
 * The C++ side (source/UsbKeyboardHost.cpp) gets keyboard reports and status
 * events through the two callbacks given to usbkbd_host_start().
 *
 * Flow per keyboard: attach (pick the boot-protocol keyboard interface) ->
 * enumeration done -> HID init -> set interface -> set idle 0 -> set protocol
 * boot -> keep one 8-byte interrupt IN transfer queued. Hubs are handled by the
 * NXP hub driver (USB_HostHubDeviceEvent).
 */
#include "usbkbd_host.h"

#include "usb_host_config.h"
#include "usb_host.h"
#include "usb_host_hci.h"
#include "usb_host_hid.h"
#include "usb_host_hub.h"
#include "usb_host_hub_app.h"
#include "fsl_device_registers.h"

#include <stdarg.h>
#include <stdio.h>

extern volatile uint8_t usb_host_mode;       /* teensy_core/usb_dev.c */
extern volatile uint8_t usb_configuration;  /* teensy_core/usb_dev.c */

enum kbd_state
{
    KBD_IDLE = 0,
    KBD_ATTACHED,      /* enumeration done, class not opened yet */
    KBD_SET_INTERFACE, /* waiting for the set-interface callback */
    KBD_SET_IDLE,
    KBD_WAIT_IDLE,
    KBD_SET_PROTOCOL,
    KBD_WAIT_PROTOCOL,
    KBD_RECV,          /* queue the next report read */
    KBD_WAIT_RECV,
    KBD_ERROR,
};

static usb_host_handle s_host;
static usbkbd_report_cb s_reportCb;
static usbkbd_status_cb s_statusCb;
static usbkbd_log_cb s_logCb;
static uint32_t s_reportCount;

static void logf(const char* fmt, ...)
{
    char line[96];
    va_list ap;
    if (s_logCb == NULL)
    {
        return;
    }
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    s_logCb(line);
}

static void logDevice(const char* what, usb_device_handle device)
{
    uint32_t vid = 0, pid = 0, addr = 0, level = 0, speed = 0, hub = 0, port = 0;
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceVID, &vid);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDevicePID, &pid);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceAddress, &addr);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceLevel, &level);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceSpeed, &speed);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceHubNumber, &hub);
    USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDevicePortNumber, &port);
    logf("%s %04lX:%04lX addr=%lu level=%lu speed=%s hub=%lu port=%lu", what, (unsigned long)vid,
         (unsigned long)pid, (unsigned long)addr, (unsigned long)level,
         speed == USB_SPEED_LOW ? "low" : (speed == USB_SPEED_FULL ? "full" : "high"), (unsigned long)hub,
         (unsigned long)port);
}

static void logInterfaces(usb_host_configuration_handle config)
{
    usb_host_configuration_t* cfg = (usb_host_configuration_t*)config;
    if (cfg == NULL)
    {
        return;
    }
    for (uint8_t i = 0; i < cfg->interfaceCount; i++)
    {
        usb_descriptor_interface_t* d = cfg->interfaceList[i].interfaceDesc;
        logf("  interface %u: class=%02X sub=%02X proto=%02X endpoints=%u", d->bInterfaceNumber,
             d->bInterfaceClass, d->bInterfaceSubClass, d->bInterfaceProtocol, cfg->interfaceList[i].epCount);
    }
}

static struct
{
    usb_device_handle device;
    usb_host_interface_handle interface;
    usb_host_class_handle classHandle;
    volatile uint8_t state;
    volatile uint8_t lastStatus;
    uint32_t vid, pid;
} s_kbd;

/* Interrupt IN data must not sit in a cached/odd region; SRAM is fine on the M4. */
static uint8_t s_report[USBKBD_REPORT_MAX] __attribute__((aligned(4)));

static void status(int code, uint32_t a, uint32_t b)
{
    if (s_statusCb)
    {
        s_statusCb(code, a, b);
    }
}

void usb_host_isr(void)
{
    if (s_host != NULL)
    {
        USB_HostKhciIsrFunction(s_host);
    }
}

/* ---- transfer callbacks: run from USB_HostKhciTaskFunction (main loop) ---- */

static void cbSetInterface(void* param, uint8_t* data, uint32_t len, usb_status_t st)
{
    (void)param; (void)data; (void)len;
    s_kbd.lastStatus = (uint8_t)st;
    logf("keyboard: set interface status=%d", (int)st);
    s_kbd.state = (st == kStatus_USB_Success) ? KBD_SET_IDLE : KBD_ERROR;
}

static void cbSetIdle(void* param, uint8_t* data, uint32_t len, usb_status_t st)
{
    (void)param; (void)data; (void)len;
    /* Many keyboards stall SET_IDLE; that is allowed by the HID spec. */
    logf("keyboard: set idle status=%d", (int)st);
    s_kbd.state = KBD_SET_PROTOCOL;
}

static void cbSetProtocol(void* param, uint8_t* data, uint32_t len, usb_status_t st)
{
    (void)param; (void)data; (void)len;
    s_kbd.lastStatus = (uint8_t)st;
    logf("keyboard: set boot protocol status=%d", (int)st);
    if (st == kStatus_USB_Success)
    {
        status(USBKBD_ST_KEYBOARD_READY, s_kbd.vid, s_kbd.pid);
    }
    else
    {
        /* Report protocol fallback: most keyboards still send boot-format reports. */
        status(USBKBD_ST_ERROR, 3, st);
    }
    s_kbd.state = KBD_RECV;
}

static void cbRecv(void* param, uint8_t* data, uint32_t len, usb_status_t st)
{
    (void)param;
    if (s_reportCount < 8)
    {
        s_reportCount++;
        if (len >= 8)
        {
            logf("report status=%d len=%lu: %02X %02X %02X %02X %02X %02X %02X %02X", (int)st,
                 (unsigned long)len, data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7]);
        }
        else
        {
            logf("report status=%d len=%lu", (int)st, (unsigned long)len);
        }
    }
    if (st == kStatus_USB_Success && len >= 3 && s_reportCb)
    {
        s_reportCb(data, len);
    }
    if (s_kbd.state == KBD_WAIT_RECV)
    {
        s_kbd.state = KBD_RECV;
    }
}

/* ---- device events ---- */

static int findKeyboardInterface(usb_host_configuration_handle config)
{
    usb_host_configuration_t* cfg = (usb_host_configuration_t*)config;
    for (uint8_t i = 0; i < cfg->interfaceCount; i++)
    {
        usb_descriptor_interface_t* d = cfg->interfaceList[i].interfaceDesc;
        if (d->bInterfaceClass == USB_HOST_HID_CLASS_CODE &&
            d->bInterfaceSubClass == USB_HOST_HID_SUBCLASS_CODE_BOOT &&
            d->bInterfaceProtocol == USB_HOST_HID_PROTOCOL_KEYBOARD)
        {
            return i;
        }
    }
    return -1;
}

static usb_status_t keyboardEvent(usb_device_handle device,
                                  usb_host_configuration_handle config,
                                  uint32_t eventCode)
{
    switch (eventCode)
    {
        case kUSB_HostEventAttach:
        {
            if (s_kbd.device != NULL)
            {
                return kStatus_USB_NotSupported; /* one keyboard at a time */
            }
            int idx = findKeyboardInterface(config);
            if (idx < 0)
            {
                return kStatus_USB_NotSupported;
            }
            s_kbd.device = device;
            s_kbd.interface = (usb_host_interface_handle)&((usb_host_configuration_t*)config)->interfaceList[idx];
            return kStatus_USB_Success;
        }
        case kUSB_HostEventEnumerationDone:
            if (device == s_kbd.device)
            {
                USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceVID, &s_kbd.vid);
                USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDevicePID, &s_kbd.pid);
                s_kbd.state = KBD_ATTACHED;
                return kStatus_USB_Success;
            }
            return kStatus_USB_NotSupported;
        case kUSB_HostEventDetach:
            if (device == s_kbd.device)
            {
                if (s_kbd.classHandle != NULL)
                {
                    USB_HostHidDeinit(device, s_kbd.classHandle);
                }
                s_kbd.device = NULL;
                s_kbd.classHandle = NULL;
                s_kbd.state = KBD_IDLE;
                if (s_reportCb)
                {
                    static const uint8_t none[8] = { 0 };
                    s_reportCb(none, 8); /* release everything still held */
                }
                status(USBKBD_ST_DETACH, 0, 0);
                return kStatus_USB_Success;
            }
            return kStatus_USB_NotSupported;
        default:
            return kStatus_USB_NotSupported;
    }
}

static usb_status_t hostCallback(usb_device_handle device,
                                 usb_host_configuration_handle config,
                                 uint32_t eventCode)
{
    usb_status_t kbd, hub;
    uint32_t vid = 0, pid = 0;
    eventCode &= 0x0000FFFFU;

    switch (eventCode)
    {
        case kUSB_HostEventAttach:
            USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceVID, &vid);
            USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDevicePID, &pid);
            logDevice("attach", device);
            logInterfaces(config);
            status(USBKBD_ST_ATTACH, vid, pid);
            kbd = keyboardEvent(device, config, eventCode);
            hub = USB_HostHubDeviceEvent(s_host, device, config, eventCode);
            logf("  -> %s", kbd == kStatus_USB_Success ? "keyboard"
                                : (hub == kStatus_USB_Success ? "hub" : "not used"));
            if (hub == kStatus_USB_Success)
            {
                status(USBKBD_ST_HUB, vid, pid);
            }
            return (kbd == kStatus_USB_Success || hub == kStatus_USB_Success) ? kStatus_USB_Success
                                                                               : kStatus_USB_NotSupported;
        case kUSB_HostEventNotSupported:
            USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDeviceVID, &vid);
            USB_HostHelperGetPeripheralInformation(device, kUSB_HostGetDevicePID, &pid);
            logDevice("not supported", device);
            status(USBKBD_ST_NOT_SUPPORTED, vid, pid);
            return kStatus_USB_Success;
        case kUSB_HostEventEnumerationDone:
        case kUSB_HostEventDetach:
            logDevice(eventCode == kUSB_HostEventDetach ? "detach" : "enumeration done", device);
            (void)keyboardEvent(device, config, eventCode);
            (void)USB_HostHubDeviceEvent(s_host, device, config, eventCode);
            return kStatus_USB_Success;
        case kUSB_HostEventEnumerationFail:
            logf("enumeration failed");
            status(USBKBD_ST_ENUM_FAIL, 0, 0);
            return kStatus_USB_Success;
        default:
            logf("host event %lu", (unsigned long)eventCode);
            return kStatus_USB_Success;
    }
}

/* ---- public API ---- */

int usbkbd_host_start(usbkbd_report_cb reportCb, usbkbd_status_cb statusCb, usbkbd_log_cb logCb)
{
    s_reportCb = reportCb;
    s_statusCb = statusCb;
    s_logCb = logCb;

    /* Take USB0 away from the Teensy device stack. */
    NVIC_DisableIRQ(USB0_IRQn);
    USB0->INTEN = 0U;
    USB0->CONTROL = 0U; /* D+ pull-up off: a connected computer sees a disconnect */
    USB0->CTL = 0U;
    USB0->ADDR = 0U;
    for (int i = 0; i < 16; i++)
    {
        USB0->ENDPOINT[i].ENDPT = 0U;
    }
    usb_configuration = 0; /* device-side MIDI/audio/serial writers become no-ops */
    usb_host_mode = 1;

    USB0->USBTRC0 |= USB_USBTRC0_USBRESET_MASK;
    while (USB0->USBTRC0 & USB_USBTRC0_USBRESET_MASK)
    {
    }
    USB0->USBTRC0 |= 0x40U; /* reserved bit, the reference manual says write 1 */

    /* 180 MHz core: the USB clock is IRC48M. Clock recovery needs SOFs from a
     * host, so it cannot run here; keep the IRC on and free-running. */
    USB0->CLK_RECOVER_CTRL = 0U;
    USB0->CLK_RECOVER_IRC_EN = USB_CLK_RECOVER_IRC_EN_IRC_EN_MASK | USB_CLK_RECOVER_IRC_EN_REG_EN_MASK;

    usb_status_t st = USB_HostInit(kUSB_ControllerKhci0, &s_host, hostCallback);
    if (st != kStatus_USB_Success)
    {
        s_host = NULL;
        logf("USB_HostInit failed status=%d", (int)st);
        status(USBKBD_ST_ERROR, 0, st);
        return -1;
    }
    logf("host started (KHCI, USB0)");

    NVIC_ClearPendingIRQ(USB0_IRQn);
    NVIC_EnableIRQ(USB0_IRQn);
    status(USBKBD_ST_STARTED, 0, 0);
    return 0;
}

void usbkbd_host_task(void)
{
    usb_status_t st;

    if (s_host == NULL)
    {
        return;
    }

    USB_HostKhciTaskFunction(s_host);

    switch (s_kbd.state)
    {
        case KBD_ATTACHED:
            st = USB_HostHidInit(s_kbd.device, &s_kbd.classHandle);
            if (st != kStatus_USB_Success)
            {
                logf("keyboard: HID init failed status=%d", (int)st);
                status(USBKBD_ST_ERROR, 1, st);
                s_kbd.state = KBD_ERROR;
                break;
            }
            s_kbd.state = KBD_SET_INTERFACE;
            st = USB_HostHidSetInterface(s_kbd.classHandle, s_kbd.interface, 0, cbSetInterface, NULL);
            if (st != kStatus_USB_Success)
            {
                logf("keyboard: set interface request failed status=%d", (int)st);
                status(USBKBD_ST_ERROR, 2, st);
                s_kbd.state = KBD_ERROR;
            }
            break;
        case KBD_SET_IDLE:
            s_kbd.state = KBD_WAIT_IDLE;
            if (USB_HostHidSetIdle(s_kbd.classHandle, 0, 0, cbSetIdle, NULL) != kStatus_USB_Success)
            {
                s_kbd.state = KBD_SET_PROTOCOL;
            }
            break;
        case KBD_SET_PROTOCOL:
            s_kbd.state = KBD_WAIT_PROTOCOL;
            if (USB_HostHidSetProtocol(s_kbd.classHandle, USB_HOST_HID_REQUEST_PROTOCOL_BOOT, cbSetProtocol,
                                       NULL) != kStatus_USB_Success)
            {
                status(USBKBD_ST_ERROR, 3, 0);
                s_kbd.state = KBD_RECV;
            }
            break;
        case KBD_RECV:
        {
            uint16_t size = USB_HostHidGetPacketsize(s_kbd.classHandle, USB_ENDPOINT_INTERRUPT, USB_IN);
            if (size == 0U || size > USBKBD_REPORT_MAX)
            {
                size = USBKBD_REPORT_MAX;
            }
            s_kbd.state = KBD_WAIT_RECV;
            st = USB_HostHidRecv(s_kbd.classHandle, s_report, size, cbRecv, NULL);
            if (st != kStatus_USB_Success)
            {
                s_kbd.state = KBD_RECV; /* try again on the next loop */
            }
            break;
        }
        default:
            break;
    }
}
