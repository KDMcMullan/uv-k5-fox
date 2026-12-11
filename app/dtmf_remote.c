/* DTMF remote control for fox mode. See app/dtmf_remote.h for the commands.
 *
 * Licence: Apache License, Version 2.0
 */

#include <string.h>

#include "app/dtmf_remote.h"
#include "app/fox.h"
#include "frequencies.h"
#include "functions.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/menu.h"

#ifdef ENABLE_FEAT_F4HWN

bool gSetting_fadmin = false;

static char     gHist[DTMF_REMOTE_HISTORY];
static uint8_t  gHistLen;
static bool     gHistOpen;          // an opening '#' has been seen
static bool     gWantTransmit;

void DTMF_REMOTE_Init(void)
{
    gHistLen      = 0;
    gHistOpen     = false;
    gWantTransmit = false;
    memset(gHist, 0, sizeof(gHist));
}

static void DTMF_Reset(void)
{
    gHistLen  = 0;
    gHistOpen = false;
    memset(gHist, 0, sizeof(gHist));
}

// Power 1-7 from the menu's own table: 1-5 low, 6 mid, 7 high. Index 0 is
// "USER" and is never selected remotely.
static void DTMF_SetPower(uint8_t n)
{
    if (n < 1 || n > 7)
        return;

    gTxVfo->OUTPUT_POWER = n;
    gRequestSaveChannel  = 1;
    gUpdateDisplay       = true;
}

// "mmm.kkk" MHz -> Hz. mmm is three digits, kkk one to six. Fractions beyond
// 1 Hz are dropped, then the result is rounded to the channel step so it lands
// on a usable frequency rather than 1 Hz off.
static void DTMF_SetFrequency(const char *digits, uint8_t count)
{
    if (count < 4 || count > 9)
        return;

    uint32_t whole = 0;
    for (uint8_t i = 0; i < 3; i++)
        whole = whole * 10 + (uint8_t)(digits[i] - '0');

    uint32_t frac = 0;
    uint32_t scale = 1;
    for (uint8_t i = 3; i < count; i++) {
        frac = frac * 10 + (uint8_t)(digits[i] - '0');
        scale *= 10;
    }

    uint32_t frequency = whole * 1000000u + (frac * 1000000u) / scale;

    // frequencyBandTable is in kHz, the working value here is in Hz.
    const uint32_t lowest  = frequencyBandTable[0].lower * 1000u;
    const uint32_t highest = frequencyBandTable[BAND_N_ELEM - 1].upper * 1000u;

    if (frequency < lowest)
        frequency = lowest;
    else if (frequency > highest)
        frequency = highest;

    const FREQUENCY_Band_t band = FREQUENCY_GetBand(frequency);

    if (gTxVfo->Band != band) {
        gTxVfo->Band               = band;
        gEeprom.ScreenChannel[gEeprom.TX_VFO] = band + FREQ_CHANNEL_FIRST;
        gEeprom.FreqChannel[gEeprom.TX_VFO]   = band + FREQ_CHANNEL_FIRST;
        SETTINGS_SaveVfoIndices();
        RADIO_ConfigureChannel(gEeprom.TX_VFO, VFO_CONFIGURE_RELOAD);
    }

    gTxVfo->freq_config_RX.Frequency =
        FREQUENCY_RoundToStep(frequency, gTxVfo->StepFrequency);

    gRequestSaveChannel = 1;
    gUpdateDisplay      = true;
}

// Digits to a number. Returns false if there is a non-digit or no digits.
static bool DTMF_Number(const char *digits, uint8_t count, uint16_t *out)
{
    uint32_t value = 0;

    if (count == 0)
        return false;

    for (uint8_t i = 0; i < count; i++) {
        if (digits[i] < '0' || digits[i] > '9')
            return false;

        value = value * 10 + (uint8_t)(digits[i] - '0');

        if (value > 65535)
            return false;
    }

    *out = (uint16_t)value;
    return true;
}

// "<prefix> <number>" into reply (8 bytes), no leading zeros: 3, not 003.
static void DTMF_FormatReply(char *reply, const char *prefix, uint16_t value)
{
    uint8_t i = 0;

    while (*prefix)
        reply[i++] = *prefix++;

    reply[i++] = ' ';

    if (value >= 100) reply[i++] = (char)('0' + (value / 100) % 10);
    if (value >= 10)  reply[i++] = (char)('0' + (value / 10) % 10);
    reply[i++] = (char)('0' + value % 10);
    reply[i]   = 0;
}

// Called with the digits between the opening '#' and the closing '#'.
static void DTMF_Execute(const char *cmd, uint8_t len)
{
    char reply[8];

    // #999x#: fox on / off / send now. fAdmin is deliberately not consulted
    // here: whether the beacon is running must not depend on it, and the
    // licence's remote shutdown must always work.
    if (len == 4 && cmd[0] == '9' && cmd[1] == '9' && cmd[2] == '9') {
        switch (cmd[3]) {
        case '0':
            FOX_SetEnabled(false);
            FOX_SaveSettings();
            FOX_RemoteTransmit("OFF");
            break;

        case '1':
            FOX_SetEnabled(true);
            FOX_SaveSettings();
            FOX_RemoteTransmit("ON");
            break;

        case '2':
            gWantTransmit = true;               // sent from the main loop
            break;

        default:
            break;
        }
        return;
    }

    // fAdmin gates whether these commands are accepted at all. It never
    // changes a value by itself: nothing is written when it is off.
    if (!gSetting_fadmin)
        return;

    // #998n#: TX power. Rejected if the radio's power was locked by the user,
    // since the menu item could not be changed either.
    if (len == 4 && cmd[0] == '9' && cmd[1] == '9' && cmd[2] == '8') {
        if (cmd[3] >= '1' && cmd[3] <= '7') {
            DTMF_SetPower((uint8_t)(cmd[3] - '0'));

            DTMF_FormatReply(reply, "PWR", (uint8_t)(cmd[3] - '0'));
            FOX_RemoteTransmit(reply);
        }
        return;
    }

    // #8nnn#: fox interval. #8003# means 3 seconds: there is no padding, and
    // the reply is the value actually stored.
    if (len == 4 && cmd[0] == '8') {
        uint16_t secs;

        if (!DTMF_Number(cmd + 1, 3, &secs))
            return;

        if (secs < FOX_INTERVAL_MIN) secs = FOX_INTERVAL_MIN;
        if (secs > FOX_INTERVAL_MAX) secs = FOX_INTERVAL_MAX;

        gFox.interval = secs;
        FOX_SaveSettings();

        DTMF_FormatReply(reply, "INT", secs);
        FOX_RemoteTransmit(reply);
        return;
    }

    // #6mmmkkk#: frequency mmm.kkk MHz
    if (cmd[0] == '6') {
        DTMF_SetFrequency(cmd + 1, (uint8_t)(len - 1));
        return;
    }
}

// A '#' opens a command and the next '#' closes it. Anything before the
// opening '#' belongs to whatever the sender was doing (a callsign ID, say)
// and is discarded, so a command embedded in an ID string is still found.
void DTMF_REMOTE_Feed(char c)
{
    if (c == '#') {
        if (gHistOpen && gHistLen > 0)
            DTMF_Execute(gHist, gHistLen);

        DTMF_Reset();
        gHistOpen = true;
        return;
    }

    if (!gHistOpen)                     // outside a command: not ours
        return;

    if (gHistLen >= DTMF_REMOTE_HISTORY)
        return;                         // too long to be a command

    gHist[gHistLen++] = c;
    gHist[gHistLen]   = 0;
}

bool DTMF_REMOTE_TakeTransmitRequest(void)
{
    if (!gWantTransmit)
        return false;

    gWantTransmit = false;
    return true;
}

#endif  // ENABLE_DTMF_REMOTE
