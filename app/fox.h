/* Fox mode: periodic Morse beacon (callsign + message).
 * December 2026, K D McMullan, 2E0UMK   
 * Licence: Apache License, Version 2.0
 */
#ifndef APP_FOX_H
#define APP_FOX_H

#include <stdbool.h>
#include <stdint.h>

#define FOX_CALL_MAX      8
#define FOX_MSG_MAX       20
#define FOX_INTERVAL_MIN  5
#define FOX_INTERVAL_MAX  999
#define FOX_RANDOM_MAX    199
#define FOX_WPM_MIN       5
#define FOX_WPM_MAX       30
#define FOX_TONE_MIN      300
#define FOX_TONE_MAX      1500

// 0x1BD0..0x1BFF is unused: channel names end at 0x1BCF, DTMF contacts start at 0x1C00
#define FOX_EEPROM_ADDR   0x1BD0
#define FOX_MAGIC         0xF1

typedef struct {
    bool     enabled;
    uint16_t interval;      // seconds
    uint8_t  random;        // extra 0..random seconds, 0 = off
    uint8_t  wpm;
    uint16_t tone;          // Hz
    char     callsign[FOX_CALL_MAX + 1];
    char     message[FOX_MSG_MAX + 1];
} FOX_Config_t;

extern FOX_Config_t      gFox;
extern volatile uint32_t gFoxTick;     // 10 ms ticks, incremented by the systick ISR only

void     FOX_Init(void);               // load from EEPROM, defaults if blank
void     FOX_SaveSettings(void);
void     FOX_SetEnabled(bool on);
void     FOX_Poll(void);               // main loop, from APP_TimeSlice10ms
uint16_t FOX_SecondsToGo(void);

#endif
