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

bool gSetting_dtmf_freq = false;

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

    if (frequency < frequencyBandTable[0].lower)
        frequency = frequencyBandTable[0].lower;
    else if (frequency > frequencyBandTable[BAND_N_ELEM - 1].upper)
        frequency = frequencyBandTable[BAND_N_ELEM - 1].upper;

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

// Called with the digits between the leading '#' and the closing '#'.
static void DTMF_Execute(const char *cmd, uint8_t len)
{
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

    if (len == 4 && cmd[0] == '9' && cmd[1] == '9' && cmd[2] == '8') {
        DTMF_SetPower((uint8_t)(cmd[3] - '0'));
        return;
    }

    if (len == 4 && cmd[0] == '8') {
        uint16_t secs = 0;
        for (uint8_t i = 1; i < 4; i++)
            secs = secs * 10 + (uint8_t)(cmd[i] - '0');

        if (secs < FOX_INTERVAL_MIN) secs = FOX_INTERVAL_MIN;
        if (secs > FOX_INTERVAL_MAX) secs = FOX_INTERVAL_MAX;

        gFox.interval = secs;
        FOX_SaveSettings();
        return;
    }

    if (cmd[0] == '6' && gSetting_dtmf_freq) {
        DTMF_SetFrequency(cmd + 1, (uint8_t)(len - 1));
        return;
    }
}

// A '#' opens a command and the next '#' closes it. Anything before the
// opening '#' belongs to whatever the sender was doing (a callsign ID, say)
// and is discarded, so a command embedded in an ID string is still found.
// A command that does not parse is ignored silently: DTMF is received from
// anyone on the channel.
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
