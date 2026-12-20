#include "UsbKeyboardHost.h"

#include "PlatformImpl.h"
#include "core_pins.h"
#include "usbkbd_host.h"

#include <stdio.h>
#include <tuple>
#include <string.h>

// core/source/mtActions.cpp
void onUsbHostStatus(const char* line1, const char* line2);
void onPotChange(uint8_t n, int16_t value);

namespace
{
// Tracker button numbers (core/interface/core/interfaceDefs.h, original Tracker).
enum : uint8_t
{
    kBtnScreen0 = 0, // the 8 buttons under the screen are 0..7, left to right
    kBtnParams = 8,
    kBtnPerformance = 9,
    kBtnFile = 10,
    kBtnConfig = 11,
    kBtnMaster = 12,
    kBtnSampleLoad = 13,
    kBtnSamplePlay = 14,
    kBtnSampleEdit = 15,
    kBtnSampleRec = 16,
    kBtnSong = 17,
    kBtnNote = 18,
    kBtnInstr = 19,
    kBtnVol = 20,
    kBtnFx = 21,
    kBtnPattern = 22,
    kBtnPlay = 23,
    kBtnCopy = 24,
    kBtnInsert = 25,
    kBtnUp = 26,
    kBtnDelete = 27,
    kBtnRec = 28,
    kBtnShift = 29,
    kBtnLeft = 30,
    kBtnDown = 31,
    kBtnRight = 32,
};

enum TargetType : uint8_t
{
    kNone = 0,
    kButton,
    kPad,
    kEncoder, // index 0: -1, 1: +1
};

struct Target
{
    TargetType type;
    uint8_t index;
};

// HID usage IDs (USB HID Usage Tables, keyboard page 0x07).
enum : uint8_t
{
    kUsageA = 0x04,
    kUsage1 = 0x1E,
    kUsage0 = 0x27,
    kUsageEnter = 0x28,
    kUsageEsc = 0x29,
    kUsageBackspace = 0x2A,
    kUsageTab = 0x2B,
    kUsageSpace = 0x2C,
    kUsageMinus = 0x2D,
    kUsageEqual = 0x2E,
    kUsageF1 = 0x3A,
    kUsageF8 = 0x41,
    kUsageF9 = 0x42,
    kUsageF10 = 0x43,
    kUsageF11 = 0x44,
    kUsageF12 = 0x45,
    kUsageInsert = 0x49,
    kUsagePageUp = 0x4B,
    kUsageDelete = 0x4C,
    kUsagePageDown = 0x4E,
    kUsageRight = 0x4F,
    kUsageLeft = 0x50,
    kUsageDown = 0x51,
    kUsageUp = 0x52,
    kUsageLeftCtrl = 0xE0, // modifiers 0xE0..0xE7 = bits 0..7 of report byte 0
    kUsageLeftShift = 0xE1,
    kUsageLeftAlt = 0xE2,
    kUsageRightCtrl = 0xE4,
    kUsageRightShift = 0xE5,
    kUsageRightAlt = 0xE6,
};

// The 4 rows of the QWERTY block play the 4 rows of pads (12 per row).
// Pads 0..11 are the top (highest) row, 36..47 the bottom one.
const uint8_t kPadRows[4][12] = {
    { 0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2D, 0x2E }, // 1..0 - =
    { 0x14, 0x1A, 0x08, 0x15, 0x17, 0x1C, 0x18, 0x0C, 0x12, 0x13, 0x2F, 0x30 }, // q..p [ ]
    { 0x04, 0x16, 0x07, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x33, 0x34, 0x31 }, // a..l ; ' backslash
    { 0x1D, 0x1B, 0x06, 0x19, 0x05, 0x11, 0x10, 0x36, 0x37, 0x38, 0x00, 0x00 }, // z..m , . /
};

// Alt + number row opens the module screens printed above the Tracker's keys.
const uint8_t kAltNumberButtons[12] = {
    kBtnParams,     kBtnPerformance, kBtnFile,       kBtnConfig, kBtnMaster, kBtnSampleLoad,
    kBtnSamplePlay, kBtnSampleEdit,  kBtnSampleRec,  kBtnSong,   0xFF,       0xFF,
};

Target lookup(uint8_t usage, bool alt)
{
    if (alt)
    {
        for (int i = 0; i < 12; i++)
        {
            if (kPadRows[0][i] == usage && kAltNumberButtons[i] != 0xFF)
            {
                return { kButton, kAltNumberButtons[i] };
            }
        }
    }

    if (usage >= kUsageF1 && usage <= kUsageF8)
    {
        return { kButton, (uint8_t)(kBtnScreen0 + (usage - kUsageF1)) };
    }

    switch (usage)
    {
        case kUsageUp: return { kButton, kBtnUp };
        case kUsageDown: return { kButton, kBtnDown };
        case kUsageLeft: return { kButton, kBtnLeft };
        case kUsageRight: return { kButton, kBtnRight };
        case kUsageSpace: return { kButton, kBtnPlay };
        case kUsageEnter: return { kButton, kBtnRec };
        case kUsageLeftShift:
        case kUsageRightShift: return { kButton, kBtnShift };
        case kUsageLeftCtrl:
        case kUsageRightCtrl: return { kButton, kBtnCopy };
        case kUsageInsert: return { kButton, kBtnInsert };
        case kUsageDelete:
        case kUsageBackspace: return { kButton, kBtnDelete };
        case kUsageEsc: return { kButton, kBtnPattern };
        case kUsageTab: return { kButton, kBtnSong };
        case kUsageF9: return { kButton, kBtnNote };
        case kUsageF10: return { kButton, kBtnInstr };
        case kUsageF11: return { kButton, kBtnVol };
        case kUsageF12: return { kButton, kBtnFx };
        case kUsagePageUp: return { kEncoder, 1 };
        case kUsagePageDown: return { kEncoder, 0 };
        case 0x32: return { kPad, 35 }; // non-US # (ISO keyboards), same pad as backslash
        default: break;
    }

    for (uint8_t row = 0; row < 4; row++)
    {
        for (uint8_t col = 0; col < 12; col++)
        {
            if (kPadRows[row][col] != 0 && kPadRows[row][col] == usage)
            {
                return { kPad, (uint8_t)(row * 12 + col) };
            }
        }
    }
    return { kNone, 0 };
}

PlatformImpl* s_platform = nullptr;
bool s_checked = false;
bool s_active = false;
uint32_t s_bootMs = 0;

// What each held usage was sent as, so a release always matches its press
// even if Alt changed in between.
Target s_held[256];
uint8_t s_prevKeys[6];
uint8_t s_prevMods;

// Encoder auto-repeat for Page Up/Down (same timing as the Tracker's button holds).
struct
{
    int8_t dir;
    uint32_t lastMs;
    uint8_t step;
} s_encRepeat;
const uint16_t kRepeatMs[6] = { 333, 233, 143, 98, 78, 63 };

// Event log, appended to /usbkeyboard.log on the SD card about once a second.
char s_log[3072];
size_t s_logLen = 0;
uint32_t s_logFlushMs = 0;

void onLog(const char* line)
{
    char buf[112];
    int n = snprintf(buf, sizeof(buf), "%7lu %s\r\n", (unsigned long)millis(), line);
    if (n <= 0)
    {
        return;
    }
    if ((size_t)n > sizeof(buf) - 1)
    {
        n = sizeof(buf) - 1;
    }
    if (s_logLen + n > sizeof(s_log))
    {
        return; // full until the next flush
    }
    memcpy(&s_log[s_logLen], buf, n);
    s_logLen += n;
}

void flushLog()
{
    if (s_logLen == 0)
    {
        return;
    }
    FileSystem* fs = s_platform->getFileSystem();
    auto opened = fs->openFile("/usbkeyboard.log", FileSystem::FileOpenMode::kWriteAppend);
    if (std::get<0>(opened))
    {
        fs->writeFile(s_log, s_logLen, std::get<1>(opened));
        fs->closeFile(std::get<1>(opened));
    }
    s_logLen = 0;
}

// Status from the C glue: shown as a popup from the main loop.
char s_line1[40];
char s_line2[40];
volatile bool s_statusPending = false;

void send(const Target& t, bool pressed)
{
    switch (t.type)
    {
        case kButton:
            ((ButtonsImpl*)s_platform->getButtons())->injectEvent(t.index, pressed);
            break;
        case kPad:
            ((PadsImpl*)s_platform->getPads())->injectEvent(t.index, pressed);
            break;
        case kEncoder:
        {
            int8_t dir = t.index ? 1 : -1;
            if (pressed)
            {
                onPotChange(0, dir);
                s_encRepeat = { dir, millis(), 0 };
            }
            else if (s_encRepeat.dir == dir)
            {
                s_encRepeat.dir = 0;
            }
            break;
        }
        default:
            break;
    }
}

void keyDown(uint8_t usage)
{
    bool alt = (s_prevMods & 0x44) != 0; // left or right Alt
    Target t = lookup(usage, alt);
    s_held[usage] = t;
    send(t, true);
}

void keyUp(uint8_t usage)
{
    Target t = s_held[usage];
    s_held[usage] = { kNone, 0 };
    send(t, false);
}

void onReport(const uint8_t* r, uint32_t len)
{
    if (len < 8)
    {
        return;
    }
    // Rollover error (too many keys): keep the last state.
    if (r[2] == 0x01)
    {
        return;
    }

    uint8_t mods = r[0];
    uint8_t changed = mods ^ s_prevMods;
    for (uint8_t bit = 0; bit < 8; bit++)
    {
        if (changed & (1 << bit))
        {
            uint8_t usage = 0xE0 + bit;
            if (mods & (1 << bit))
            {
                s_prevMods |= (1 << bit); // Alt state is read in keyDown
                keyDown(usage);
            }
            else
            {
                s_prevMods &= ~(1 << bit);
                keyUp(usage);
            }
        }
    }

    const uint8_t* keys = &r[2];
    for (int i = 0; i < 6; i++) // released
    {
        uint8_t k = s_prevKeys[i];
        if (k >= 4 && memchr(keys, k, 6) == nullptr)
        {
            keyUp(k);
        }
    }
    for (int i = 0; i < 6; i++) // pressed
    {
        uint8_t k = keys[i];
        if (k >= 4 && memchr(s_prevKeys, k, 6) == nullptr)
        {
            keyDown(k);
        }
    }
    memcpy(s_prevKeys, keys, 6);
}

void setStatus(const char* l1, const char* l2)
{
    snprintf(s_line1, sizeof(s_line1), "%s", l1);
    snprintf(s_line2, sizeof(s_line2), "%s", l2);
    s_statusPending = true;
}

void onStatus(int code, uint32_t a, uint32_t b)
{
    char buf[40];
    switch (code)
    {
        case USBKBD_ST_STARTED:
            setStatus("USB keyboard mode", "Waiting for a keyboard");
            break;
        case USBKBD_ST_ATTACH:
            break; // in /usbkeyboard.log only
        case USBKBD_ST_HUB:
            snprintf(buf, sizeof(buf), "Hub %04lX:%04lX", (unsigned long)a, (unsigned long)b);
            setStatus("USB hub ready", buf);
            break;
        case USBKBD_ST_KEYBOARD_READY:
            snprintf(buf, sizeof(buf), "%04lX:%04lX", (unsigned long)a, (unsigned long)b);
            setStatus("Keyboard ready", buf);
            break;
        case USBKBD_ST_NOT_SUPPORTED:
            break; // devices that are neither keyboard nor hub: in /usbkeyboard.log only
        case USBKBD_ST_ENUM_FAIL:
            setStatus("USB device failed", "Enumeration error");
            break;
        case USBKBD_ST_DETACH:
            setStatus("Keyboard removed", "");
            break;
        case USBKBD_ST_ERROR:
        default:
            snprintf(buf, sizeof(buf), "step %lu status %lu", (unsigned long)a, (unsigned long)b);
            setStatus("USB host error", buf);
            break;
    }
}

} // namespace

namespace UsbKeyboardHost
{
bool isActive()
{
    return s_active;
}

void update(PlatformImpl* platform)
{
    if (!s_checked)
    {
        // Wait for the UI and SD card to be up before deciding.
        if (s_bootMs == 0)
        {
            s_bootMs = millis() | 1;
            return;
        }
        if (millis() - s_bootMs < 1500)
        {
            return;
        }
        s_checked = true;
        s_platform = platform;
        if (platform->getFileSystem()->exists("/.usbkeyboard"))
        {
            char header[64];
            snprintf(header, sizeof(header), "---- boot, build %s", platform->getSystemInfo()->buildId);
            onLog(header);
            s_active = (usbkbd_host_start(onReport, onStatus, onLog) == 0);
            flushLog();
        }
    }

    if (!s_active)
    {
        return;
    }

    usbkbd_host_task();

    if (s_encRepeat.dir != 0 &&
        millis() - s_encRepeat.lastMs > kRepeatMs[s_encRepeat.step])
    {
        s_encRepeat.lastMs = millis();
        if (s_encRepeat.step < 5)
        {
            s_encRepeat.step++;
        }
        onPotChange(0, s_encRepeat.dir);
    }

    if (s_logLen != 0 && millis() - s_logFlushMs > 1000)
    {
        s_logFlushMs = millis();
        flushLog();
    }

    if (s_statusPending)
    {
        s_statusPending = false;
        onUsbHostStatus(s_line1, s_line2);
    }
}
} // namespace UsbKeyboardHost
