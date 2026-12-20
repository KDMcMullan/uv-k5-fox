/* Fox mode: periodic Morse beacon (callsign + message).
 *
 * Everything here runs in the main loop. The systick ISR only increments
 * gFoxTick. A transmission is sent in one blocking call with SYSTEM_DelayMs
 * timing (a 20 character message at 15 wpm is about 15 s); any key press aborts it.
 *
 * Licence: Apache License, Version 2.0
 */

#include <string.h>

#include "app/fox.h"
#include "app/app.h"
#include "driver/bk4819.h"
#include "driver/bk4819-regs.h"
#include "driver/eeprom.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "driver/system.h"
#include "functions.h"
#include "misc.h"
#include "radio.h"
#include "ui/ui.h"
#include "ui/menu.h"
#include "ui/helper.h"
#ifdef ENABLE_WATCH
    #include "app/watch.h"
    #include "settings.h"
#endif

FOX_Config_t      gFox;
volatile uint32_t gFoxTick;

static uint32_t gFoxDue;        // gFoxTick value of the next transmission
static uint32_t gFoxSeed = 12345;

// Morse: leading 1 is a sentinel, then elements LSB first, 1 = dash, 0 = dot.
// Index = character - 32 (' ' .. '_').
static const uint8_t FOX_Morse[64] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  //  !"#$%&'
    0x00, 0x00, 0x00, 0x00, 0x73, 0x61, 0x6A, 0x29,  // ()*+,-./
    0x3F, 0x3E, 0x3C, 0x38, 0x30, 0x20, 0x21, 0x23,  // 01234567
    0x27, 0x2F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x4C,  // 89:;<=>?
    0x00, 0x06, 0x11, 0x15, 0x09, 0x02, 0x14, 0x0B,  // @ABCDEFG
    0x10, 0x04, 0x1E, 0x0D, 0x12, 0x07, 0x05, 0x0F,  // HIJKLMNO
    0x16, 0x1B, 0x0A, 0x08, 0x03, 0x0C, 0x18, 0x0E,  // PQRSTUVW
    0x19, 0x1D, 0x13, 0x00, 0x00, 0x00, 0x00, 0x00,  // XYZ[\]^_
};

static uint8_t FOX_Code(char c)
{
    if (c >= 'a' && c <= 'z')
        c -= 'a' - 'A';
    if (c < 32 || c > 95)
        return 0;
    return FOX_Morse[c - 32];
}

static void FOX_Defaults(void)
{
    memset(&gFox, 0, sizeof(gFox));
    gFox.interval = 60;
    gFox.random   = 0;
    gFox.wpm      = 15;
    gFox.tone     = 800;
    strcpy(gFox.message, "CATCH ME IF YOU CAN");
}

// copy printable characters, stop at the first other byte, trim trailing spaces
static void FOX_CopyText(char *dst, const uint8_t *src, uint8_t max)
{
    uint8_t n = 0;
    while (n < max && src[n] >= 32 && src[n] < 127) {
        dst[n] = (char)src[n];
        n++;
    }
    dst[n] = 0;
    while (n > 0 && dst[n - 1] == ' ')
        dst[--n] = 0;
}

static void FOX_Arm(uint16_t seconds)
{
    gFoxDue = gFoxTick + (uint32_t)seconds * 100u;
}

static uint16_t FOX_NextInterval(void)
{
    uint16_t s = gFox.interval;
    if (gFox.random) {
        gFoxSeed = gFoxSeed * 1103515245u + 12345u + gFoxTick;
        s += (uint16_t)((gFoxSeed >> 16) % (gFox.random + 1u));
    }
    return s;
}

void FOX_Init(void)
{
    uint8_t b[40];

    EEPROM_ReadBuffer(FOX_EEPROM_ADDR, b, sizeof(b));

    FOX_Defaults();

    if (b[0] == FOX_MAGIC) {
        const uint16_t interval = b[2] | (b[3] << 8);
        const uint16_t tone     = b[6] | (b[7] << 8);

        gFox.enabled = (b[1] == 1);
        if (interval >= FOX_INTERVAL_MIN && interval <= FOX_INTERVAL_MAX)
            gFox.interval = interval;
        if (b[4] <= FOX_RANDOM_MAX)
            gFox.random = b[4];
        if (b[5] >= FOX_WPM_MIN && b[5] <= FOX_WPM_MAX)
            gFox.wpm = b[5];
        if (tone >= FOX_TONE_MIN && tone <= FOX_TONE_MAX)
            gFox.tone = tone;
        FOX_CopyText(gFox.callsign, &b[8],  FOX_CALL_MAX);
        FOX_CopyText(gFox.message,  &b[16], FOX_MSG_MAX);
    }

    FOX_Arm(gFox.interval);
}

void FOX_SaveSettings(void)
{
    uint8_t b[40];

    memset(b, 0, sizeof(b));
    b[0] = FOX_MAGIC;
    b[1] = gFox.enabled ? 1 : 0;
    b[2] = gFox.interval & 0xFF;
    b[3] = gFox.interval >> 8;
    b[4] = gFox.random;
    b[5] = gFox.wpm;
    b[6] = gFox.tone & 0xFF;
    b[7] = gFox.tone >> 8;
    memcpy(&b[8],  gFox.callsign, strlen(gFox.callsign));
    memcpy(&b[16], gFox.message,  strlen(gFox.message));

    // EEPROM_WriteBuffer always writes exactly 8 bytes
    for (uint8_t i = 0; i < sizeof(b); i += 8)
        EEPROM_WriteBuffer(FOX_EEPROM_ADDR + i, &b[i]);
}

void FOX_SetEnabled(bool on)
{
    gFox.enabled = on;
    FOX_Arm(FOX_INTERVAL_MIN);      // first ID 5 s after switching on

#ifdef ENABLE_WATCH
    // The beacon must go out on VFO A, and the watch list would keep moving
    // the receiver to another channel, so the list is suspended while fox
    // mode is on (WATCH_IsActive returns false).  Switching fox off again
    // puts the list back exactly as it was.
    if (gWatch.enabled) {
        // the radio returns to the TX VFO when the list is suspended, and
        // re-reads the list when fox mode is switched off again
        gFlagReconfigureVfos = true;
        gUpdateStatus        = true;
    }
#endif
}

uint16_t FOX_SecondsToGo(void)
{
    const int32_t t = (int32_t)(gFoxDue - gFoxTick);
    return (t <= 0) ? 0 : (uint16_t)((t + 99) / 100);
}

// wait, return true if a key was pressed (abort)
static bool FOX_Wait(uint16_t ms)
{
    while (ms > 0) {
        const uint16_t d = (ms > 10) ? 10 : ms;
        SYSTEM_DelayMs(d);
        ms -= d;
        if (KEYBOARD_Poll() != KEY_INVALID)
            return true;
    }
    return false;
}

// bottom line during TX: the text sent so far, newest character on the right
#define FOX_SHOW_LEN 21                     // 128 px / 6 px small font
static char gFoxShow[FOX_SHOW_LEN + 1];

static void FOX_ShowChar(char c)
{
    memmove(gFoxShow, gFoxShow + 1, FOX_SHOW_LEN - 1);
    gFoxShow[FOX_SHOW_LEN - 1] = (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c;
    gFoxShow[FOX_SHOW_LEN] = 0;
    memset(gFrameBuffer[6], 0, LCD_WIDTH);
    UI_PrintStringSmallNormal(gFoxShow, 0, 0, 6);
    ST7565_BlitLine(6);
}

static void FOX_SendText(const char *text, uint16_t unit)
{
    for (; *text; text++) {
        FOX_ShowChar(*text);
        uint8_t code = FOX_Code(*text);

        if (code == 0) {                    // space or unknown: word gap (7 = 3 + 4)
            if (FOX_Wait(unit * 4))
                return;
            continue;
        }

        while (code > 1) {
            BK4819_ExitTxMute();            // tone on
            if (FOX_Wait((code & 1) ? unit * 3 : unit))
                return;
            BK4819_EnterTxMute();           // tone off
            if (FOX_Wait(unit))
                return;
            code >>= 1;
        }

        if (FOX_Wait(unit * 2))             // character gap (3 = 1 + 2)
            return;
    }
}

static bool gFoxTxBusy;

// One transmission: prepare, send the text, release. Returns false if TX was
// refused (busy, battery, TX lock). The beacon and the DTMF remote both come
// through here so their timing and the release sequence cannot drift apart.
static bool FOX_Send(const char *text, const char *callsign, uint16_t unit)
{
    if (gFoxTxBusy)
        return false;

    gFoxTxBusy = true;

    if (gCurrentFunction == FUNCTION_POWER_SAVE)
        FUNCTION_Select(FUNCTION_FOREGROUND);

    RADIO_PrepareTX();

    if (gCurrentFunction != FUNCTION_TRANSMIT) {
        gFoxTxBusy = false;
        return false;                       // TX refused
    }

    gTxTimerCountdown_500ms = 0;            // we end the transmission ourselves

    // tone 1 into the modulator, microphone off (same as the 1750 Hz burst)
    BK4819_EnterTxMute();
    BK4819_WriteRegister(BK4819_REG_70, BK4819_REG_70_MASK_ENABLE_TONE1 | (66u << BK4819_REG_70_SHIFT_TONE1_TUNING_GAIN));
    BK4819_SetScrambleFrequencyControlWord(gFox.tone);   // writes REG_71 = scaled tone frequency
    BK4819_SetAF(BK4819_AF_MUTE);
    BK4819_EnableTXLink();

    memset(gFoxShow, ' ', FOX_SHOW_LEN);
    memset(gFrameBuffer[6], 0, LCD_WIDTH);
    ST7565_BlitLine(6);

    if (!FOX_Wait(300)) {                   // carrier first, lets receivers open squelch
        FOX_SendText(text, unit);
        if (callsign && callsign[0]) {
            FOX_ShowChar(' ');
            FOX_Wait(unit * 7);
            FOX_SendText(callsign, unit);
        }
    }

    BK4819_EnterTxMute();
    BK4819_WriteRegister(BK4819_REG_70, 0);

    // same as releasing PTT
    APP_EndTransmission();
    FUNCTION_Select(FUNCTION_FOREGROUND);
    gFlagEndTransmission = false;
    gTxTimeoutReached    = false;
    RADIO_SetVfoState(VFO_STATE_NORMAL);
    gUpdateDisplay = true;

    gFoxTxBusy = false;
    return true;
}

static void FOX_Transmit(void)
{
    if (FOX_Send(gFox.message, gFox.callsign, 1200 / gFox.wpm))
        FOX_Arm(FOX_NextInterval());
    else
        FOX_Arm(10);                        // TX refused (busy, battery, TX lock): retry soon
}

// DTMF remote: send an arbitrary string with the beacon's own timing.
bool FOX_RemoteTransmit(const char *text)
{
    return FOX_Send(text, NULL, 1200 / gFox.wpm);
}

bool FOX_TxInProgress(void)
{
    return gFoxTxBusy;
}

void FOX_Poll(void)
{
    static uint16_t lastShown;

    if (!gFox.enabled)
        return;

    const uint16_t s = FOX_SecondsToGo();

    if (s != lastShown) {                   // redraw the countdown once a second
        lastShown = s;
        if (gScreenToDisplay == DISPLAY_MAIN)
            gUpdateDisplay = true;
    }

    if (s > 0)
        return;

    // not while receiving, transmitting, or editing a menu item
    if (gCurrentFunction == FUNCTION_TRANSMIT || FUNCTION_IsRx() ||
        (gScreenToDisplay == DISPLAY_MENU && gIsInSubMenu)) {
        FOX_Arm(2);
        return;
    }

    FOX_Transmit();
}
