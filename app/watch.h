/* Watch list: monitor up to four channels in turn.
 *
 * The radio holds two VFOs and dual watch alternates between them.  A watch
 * list is a short list of channel numbers (memory channels or VFO/band
 * channels) that is stepped through in turn, one after another, reusing the
 * VFO the radio is not transmitting on.  Nothing in the list is a frequency:
 * it is a channel number, so the list survives CHIRP edits of the channels
 * themselves and the existing step, power and tone settings apply.
 *
 * The list lives in the same EEPROM block as the fox settings, which is
 * already reserved and blank on a fresh radio.
 *
 * Licence: Apache License, Version 2.0
 */
#ifndef APP_WATCH_H
#define APP_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#define WATCH_MAX        4
#define WATCH_CHAN_NONE  0xFF

// 0x1BF8..0x1BFF: after the fox block (0x1BD0..0x1BF7), before the DTMF
// contacts at 0x1C00.  8 bytes, 5 used.
#define WATCH_EEPROM_ADDR 0x1BF8
#define WATCH_MAGIC       0xF2

typedef struct {
    uint8_t enabled;                            // 0 = off, 1 = on
    uint8_t channels[WATCH_MAX];                // channel numbers, NONE = empty slot
} WATCH_Config_t;

extern WATCH_Config_t gWatch;

void WATCH_Init(void);                          // load from EEPROM, defaults if blank
void WATCH_SaveSettings(void);
void WATCH_SetEnabled(bool on);
bool WATCH_IsActive(void);                      // list in use and has >= 2 slots
void WATCH_Alternate(void);                     // step to the next slot (replaces DualwatchAlternate)

uint8_t WATCH_NextSlot(uint8_t current);        // next slot after current, wrapping
uint8_t WATCH_SlotChannel(uint8_t slot);        // channel number in a slot, or NONE
bool    WATCH_IsSlotEmpty(uint8_t slot);
void    WATCH_SetSlot(uint8_t slot, uint8_t channel);   // WATCH_CHAN_NONE empties it

// The slot's channel as the 1-based number shown on the radio, or 0 if empty
uint8_t WATCH_SlotNumber(uint8_t slot);

#endif
