# Fox Mode — User Guide

Fox mode turns the radio into a self-contained Morse beacon: it transmits a
message and your callsign at a set interval, then goes quiet and listens until
the next one is due. It is built for radio direction finding ("fox hunting"),
where several beacons on one frequency take turns so a hunter can find each
one in turn.

Fox mode is a compile-time feature. It is switched on by default in this
firmware (`ENABLE_FOX ?= 1` in the `Makefile`). If it is compiled out, none of
the menu items described here exist.

---

## Contents

- [Before you transmit](#before-you-transmit)
- [Turning fox mode on](#turning-fox-mode-on)
- [The menu items](#the-menu-items)
- [Editing the callsign and message](#editing-the-callsign-and-message)
- [What you see and hear](#what-you-see-and-hear)
- [Stopping a transmission](#stopping-a-transmission)
- [Remote control by DTMF](#remote-control-by-dtmf)
- [How the timing works](#how-the-timing-works)
- [Where the settings are stored](#where-the-settings-are-stored)
- [Troubleshooting](#troubleshooting)

---

## Before you transmit

A beacon transmits unattended, which is what the licence conditions are about.
Before switching fox mode on, check:

- **You are licensed for the frequency you are on**, and the beacon is
  identified as the licence requires — that is what the callsign field is for.
- **The power is appropriate.** A beacon does not need much. Use the `Power`
  menu item; low settings are plenty for a local fox hunt.
- **You can shut it down remotely.** See
  [Remote control by DTMF](#remote-control-by-dtmf). If the radio is somewhere
  you cannot reach, you need a way to stop it transmitting. This is a licence
  requirement, not a convenience.

---

## Turning fox mode on

Fox mode lives at the end of the menu, as a single on/off item:

```
Fox    Off / On
```

Set it to `On` and the radio arms itself: the first transmission goes out
**5 seconds later**, then it repeats at the interval you have set.

Set it to `Off` and no further transmissions are made. The radio returns to
normal receive.

---

## The menu items

| Menu item | What it does | Range | Default |
|---|---|---|---|
| `Fox` | Fox mode on or off | Off / On | Off |
| `fTime` | Interval between transmissions | 5–999 seconds | 60 |
| `fRand` | Random extra delay added to each interval | 0–199 seconds | 0 |
| `foxWPM` | Morse speed | 5–30 WPM | 15 |
| `fTone` | Sidetone frequency | 300–1500 Hz | 800 |
| `fCall` | Your callsign, sent after the message | up to 8 characters | *(empty)* |
| `foxMsg` | The message | up to 20 characters | `CATCH ME IF YOU CAN` |

### `fTime` — the interval

How long to wait between transmissions. The clock starts when a transmission
*ends*, not when it begins, so a long message at a slow speed pushes the next
one out accordingly.

Five seconds is the minimum. It exists so a beacon cannot be set to transmit
almost continuously.

### `fRand` — random interval

Adds a random delay of `0` to `fRand` seconds to each interval. With `fTime`
at 60 and `fRand` at 30, transmissions go out every 60 to 90 seconds.

Use it when several beacons share a frequency and you do not want them to
settle into a rhythm that collides. Leave it at 0 for predictable timing.

### `foxWPM` — speed

Words per minute, 5 to 30. A typical beacon runs 12–18 WPM: fast enough not to
waste airtime, slow enough for a tired hunter to copy by ear.

The timing unit is derived from this — one Morse dot is `1200 / WPM`
milliseconds — so 15 WPM gives an 80 ms dot.

### `fTone` — sidetone

The audio tone the beacon is keyed with, 300–1500 Hz. It goes into the
modulator with the microphone muted, the same way the 1750 Hz burst works.
800 Hz is a good default; a lower tone cuts through better on a noisy
receiver.

### `fCall` — callsign

Up to 8 characters, sent **after** the message with a gap before it. Leave it
empty and only the message is sent.

Type it in capitals using the standard channel-name editor. Digits are fine.

### `foxMsg` — message

Up to 20 characters, sent first. Defaults to `CATCH ME IF YOU CAN`.

A 20 character message at 15 WPM takes about 15 seconds to send, so keep the
interval comfortably longer than the message or the beacon will be almost
continuous.

---

## Editing the callsign and message

`fCall` and `foxMsg` use the radio's normal text editor — the same one used
for channel names. Select the item, press the key that starts editing, type,
then confirm.

Characters are stored as typed. The beacon transmits them in Morse, so stick
to letters, digits and spaces.

---

## What you see and hear

During a transmission the bottom line of the display shows the text being
sent, newest character on the right, in capitals. This is a live view of the
Morse going out — if the display shows `...YOU CAN` the beacon is near the end
of its message.

While waiting between transmissions the display shows the countdown to the
next one.

The beacon does not open the squelch on your own radio: the sidetone goes to
the modulator, not the speaker.

---

## Stopping a transmission

**Press any key.** A transmission in progress stops at once and the radio
returns to receive.

This is the local abort, and it always works — even if the beacon is half way
through a long message. Fox mode itself stays on, so the next transmission
will go out on schedule unless you also set `Fox` to `Off`.

---

## Remote control by DTMF

Fox mode can be controlled over the air with DTMF tones. This is how you shut
a beacon down when you are not next to it.

Commands are entered as `#` *digits* `#`. The radio must be receiving them —
they are decoded from the standard DTMF decoder, so the sending radio needs to
be audible and readable.

| Command | Action |
|---|---|
| `#9990#` | Fox mode **off** — then transmits Morse `OFF` immediately |
| `#9991#` | Fox mode **on** — then transmits Morse `ON` immediately |
| `#9992#` | Transmit the message **now**, without waiting for the interval |

The `OFF` and `ON` replies are sent so you can hear that the command was
received, rather than guessing from silence.

### Administrator commands

Three further commands change settings remotely. They are locked behind a
hidden menu item, `fAdmin`, which is **off by default**:

| Command | Action |
|---|---|
| `#998n#` | Set TX power to `n` (1–7: 1–5 low, 6 mid, 7 high), replies Morse `PWR n` |
| `#8nnn#` | Set the interval to `n` seconds (leading zeros ignored), replies Morse `INT n` |

`fAdmin` is reached the same way as the other hidden menu items — hold PTT
and the upper side button while switching the radio on. Set it to `On` to
accept these commands, `Off` to reject them. The setting survives a power
cycle.

**What `fAdmin` does and does not do.** It only decides whether `#998n#` and
`#8nnn#` are *accepted*. With it off, those commands are ignored and no
setting is changed. It has no effect on fox on/off, and no effect on any
stored value.

`#9990#`, `#9991#` and `#9992#` work whether `fAdmin` is on or off. A remote
shutdown must never depend on a menu setting.

### Notes on the commands

- **Commands are only recognised inside `#...#`.** Anything before the opening
  `#` is discarded, so a command embedded in someone else's ID string is still
  found.
- **An unterminated command does nothing.** `#9990` with no closing `#` is
  ignored.
- **A command that does not parse is ignored silently.** DTMF is received from
  anyone on the channel; the radio does not announce that it rejected
  something.
- **The interval is clamped to 5–999 seconds.** `#8003#` asks for 3 and gets 5,
  and the reply says `INT 5` — the value actually stored.

---

## How the timing works

A transmission is sent in one blocking sequence:

1. The radio is prepared for transmit.
2. **300 ms of carrier** with no tone, so receivers have time to open their
   squelch and hunters hear the start.
3. The **message**, in Morse.
4. A **7 dot gap**, then the **callsign**, if one is set.
5. The transmitter is released, exactly as if you had let go of PTT.

The next transmission is then armed for `fTime` plus a random `0..fRand`
seconds.

If the radio cannot transmit when the timer expires — it is receiving,
the battery is low, or TX is locked — it retries shortly afterwards rather
than dropping the transmission. It will also not start while you are in the
middle of editing a menu item.

---

## Where the settings are stored

All seven settings live in a single block of EEPROM at `0x1BD0`, in a region
the stock firmware does not use (channel names end at `0x1BCF`, DTMF contacts
start at `0x1C00`). They are written whenever you change one, and survive a
power cycle and a battery change.

The block is inside the area CHIRP reads and writes, so a saved codeplug
carries your fox settings with it.

---

## Troubleshooting

**Nothing is transmitted.**
Check `Fox` is `On`. Check the interval has not been set long. Check the radio
is not sitting on a memory channel with TX locked.

**It transmits but nothing is heard.**
Check `fTone` — a tone below about 300 Hz may be filtered out by the receiving
radio. Check `foxWPM` is not so slow that the message runs past the interval.

**The transmission is cut short.**
A key press aborts it. If the beacon is near a key you might be brushing, that
is the cause.

**The countdown restarts instead of transmitting.**
The radio was busy at the moment the timer expired — receiving, low battery,
or TX locked. It retried and re-armed.

**The callsign is not sent.**
`fCall` is empty. It is not sent when blank.

**DTMF commands are not accepted.**
Check you are sending the closing `#`. Check the command's digits. For
`#998n#` and `#8nnn#`, check `fAdmin` is `On`.

---

## Licence

Fox mode is part of this firmware and is released under the Apache License,
Version 2.0.
