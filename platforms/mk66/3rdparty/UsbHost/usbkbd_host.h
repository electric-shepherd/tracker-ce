/* USB keyboard host glue, see usbkbd_host.c. Plain C API so C++ code that uses
 * the Teensy headers never has to include the NXP ones. */
#ifndef USBKBD_HOST_H_
#define USBKBD_HOST_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USBKBD_REPORT_MAX 64

enum
{
    USBKBD_ST_STARTED = 1,      /* host mode on */
    USBKBD_ST_ATTACH,           /* a = VID, b = PID */
    USBKBD_ST_HUB,              /* a = VID, b = PID */
    USBKBD_ST_KEYBOARD_READY,   /* a = VID, b = PID */
    USBKBD_ST_NOT_SUPPORTED,    /* a = VID, b = PID */
    USBKBD_ST_ENUM_FAIL,
    USBKBD_ST_DETACH,
    USBKBD_ST_ERROR,            /* a = step, b = usb_status_t */
};

typedef void (*usbkbd_report_cb)(const uint8_t* report, uint32_t length);
typedef void (*usbkbd_status_cb)(int code, uint32_t a, uint32_t b);
typedef void (*usbkbd_log_cb)(const char* line); /* one line, no newline */

int usbkbd_host_start(usbkbd_report_cb reportCb, usbkbd_status_cb statusCb, usbkbd_log_cb logCb);
void usbkbd_host_task(void);
void usb_host_isr(void);

#ifdef __cplusplus
}
#endif

#endif
