/* Watch list: monitor up to four channels in turn.  See app/watch.h.
 *
 * Licence: Apache License, Version 2.0
 */

#include <string.h>

#include "app/watch.h"
#include "driver/eeprom.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#ifdef ENABLE_FOX
    #include "app/fox.h"
#endif

WATCH_Config_t gWatch;

static void WATCH_Defaults(void)
{
    gWatch.enabled = 0;

    for (uint8_t i = 0; i < WATCH_MAX; i++)
        gWatch.channels[i] = WATCH_CHAN_NONE;
}

void WATCH_Init(void)
{
    uint8_t b[8];

    WATCH_Defaults();

    EEPROM_ReadBuffer(WATCH_EEPROM_ADDR, b, sizeof(b));

    if (b[0] != WATCH_MAGIC)
        return;                                 // blank or old block: watch list off

    gWatch.enabled = (b[1] == 1) ? 1 : 0;

    for (uint8_t i = 0; i < WATCH_MAX; i++) {
        const uint8_t c = b[2 + i];

        if (c == WATCH_CHAN_NONE || !IS_VALID_CHANNEL(c))
            gWatch.channels[i] = WATCH_CHAN_NONE;
        else
            gWatch.channels[i] = c;
    }
}

void WATCH_SaveSettings(void)
{
    uint8_t b[8];

    b[0] = WATCH_MAGIC;
    b[1] = gWatch.enabled ? 1 : 0;

    for (uint8_t i = 0; i < WATCH_MAX; i++)
        b[2 + i] = gWatch.channels[i];

    b[6] = 0;
    b[7] = 0;

    EEPROM_WriteBuffer(WATCH_EEPROM_ADDR, b);
}

bool WATCH_IsSlotEmpty(const uint8_t slot)
{
    return slot >= WATCH_MAX || gWatch.channels[slot] == WATCH_CHAN_NONE;
}

uint8_t WATCH_SlotChannel(const uint8_t slot)
{
    if (slot >= WATCH_MAX)
        return WATCH_CHAN_NONE;

    return gWatch.channels[slot];
}

uint8_t WATCH_SlotNumber(const uint8_t slot)
{
    const uint8_t channel = WATCH_SlotChannel(slot);

    return (channel == WATCH_CHAN_NONE) ? 0 : (uint8_t)(channel + 1);
}

void WATCH_SetSlot(const uint8_t slot, const uint8_t channel)
{
    if (slot >= WATCH_MAX)
        return;

    if (channel == WATCH_CHAN_NONE || !IS_VALID_CHANNEL(channel))
        gWatch.channels[slot] = WATCH_CHAN_NONE;
    else
        gWatch.channels[slot] = channel;
}

void WATCH_SetEnabled(const bool on)
{
    gWatch.enabled = on ? 1 : 0;
}

bool WATCH_IsActive(void)
{
    if (!gWatch.enabled)
        return false;

#ifdef ENABLE_FOX
    // The fox beacon transmits on the VFO that is not the watch list's, so the
    // list is suspended while fox mode is on: the radio stays on VFO A.
    if (gFox.enabled)
        return false;
#endif

    uint8_t count = 0;

    for (uint8_t i = 0; i < WATCH_MAX; i++) {
        if (gWatch.channels[i] != WATCH_CHAN_NONE)
            count++;
    }

    return count >= 2;                          // one slot is not a watch list
}

// The slot after 'current', skipping empty ones, wrapping round to the first.
uint8_t WATCH_NextSlot(const uint8_t current)
{
    for (uint8_t i = 1; i <= WATCH_MAX; i++) {
        const uint8_t slot = (uint8_t)((current + i) % WATCH_MAX);

        if (gWatch.channels[slot] != WATCH_CHAN_NONE)
            return slot;
    }

    return current;
}
