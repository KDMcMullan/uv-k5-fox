/* DTMF remote control for fox mode.
 *
 * A licence condition, not a convenience: if the beacon is left transmitting
 * unattended, the licence holder must be able to shut it down remotely.
 * Every command therefore works with fox mode on or off, and the shutdown
 * command is answered with an immediate Morse "OFF" so the operator hears
 * that it was received.
 *
 * Commands are received from the standard DTMF decoder and must be terminated
 * by '#'. Only the 8 most recent digits are kept, so a command embedded in
 * someone else's ID string is still recognised.
 *
 *   #9990#    fox off          (answers "OFF" in Morse)
 *   #9991#    fox on           (answers "ON" in Morse)
 *   #9992#    send the message now (and the callsign, if set)
 *   #998n#    TX power n, 1-7  (1-5 low, 6 mid, 7 high)
 *   #8nnn#    fox interval nnn seconds
 *   #6mmmkkk# frequency mmm.kkk MHz (kkk is 1 to 6 digits)
 *
 * The frequency command is off until enabled in the hidden menu (DTMF_F).
 * Nothing here transmits unless a command explicitly asks it to.
 *
 * Licence: Apache License, Version 2.0
 */

#ifndef APP_DTMF_REMOTE_H
#define APP_DTMF_REMOTE_H

#include <stdbool.h>
#include <stdint.h>

#define DTMF_REMOTE_HISTORY  8      // digits kept: the longest command payload

void    DTMF_REMOTE_Init(void);                 // once at start-up, after SETTINGS_Load
void    DTMF_REMOTE_Feed(char c);               // one received DTMF character
bool    DTMF_REMOTE_TakeTransmitRequest(void);  // true once per #9992# command

// Shared with fox.c so a remote transmission and a scheduled beacon cannot
// collide, and so "OFF" is sent with the same timing as the beacon.
bool    FOX_RemoteTransmit(const char *text);
bool    FOX_TxInProgress(void);

#endif  // ENABLE_DTMF_REMOTE
