# Vita DS4 BT

Turns a hacked PS Vita (firmware **3.60**) into a Bluetooth controller that
Windows pairs with as a **DualShock 4**: name "Wireless Controller", VID 054C /
PID 09CC. There's no dongle and no PC program; the Vita's own Bluetooth radio
speaks Bluetooth HID.

![Controller screen](docs/screen-connected.png)

> **Before you install:**
> - **Firmware 3.60 only** (HENkaku/taiHEN). The plugin checks SceBt byte for byte and does nothing on other firmware.
> - **Conflicts with ds3vita, ds4vita, vita-ns-controller** and any other Bluetooth plugin. Disable them first.
> - **No rumble.** The Vita has no vibration motor. Rumble requests from the PC are accepted and ignored.
> - Tested on a real Vita pairing with Windows, playing a PC game and a PS2 emulator. Other hosts (macOS, Linux, Android, PS4) are untested.

## What's in the box

| File | What it is |
|---|---|
| `ds4bt.skprx` | Kernel plugin that turns the Vita's Bluetooth into a DS4 |
| `ds4bt.vpk` | The controller app (title ID `DSBT00001`) |
| `sample-tape.gif` | Optional test loop for the VMU |

Download them from the [Releases](../../releases/latest) page.

## Screenshots

| Connected | Pairing |
|---|---|
| ![Connected to a PC](docs/screen-connected.png) | ![Pairing mode](docs/screen-pairing.png) |
| **GIF on the VMU** | **Picking a GIF** |
| ![Animated GIF playing on the cassette](docs/screen-tape.png) | ![VMU select](docs/screen-select.png) |

**Six display colours.** Tap the display to cycle them; the button lights follow.

![Amber, VFD teal, ice blue, red LED, phosphor green and white](docs/screen-colors.png)

**Sample tape** (`sample-tape.gif`, included in the release):

![Sample tape GIF](docs/sample-tape.gif)

If the plugin isn't loaded, the app tells you:

![Plugin not loaded](docs/screen-noplugin.png)

## Install

1. Remove or comment out any other Bluetooth plugin in your taiHEN config:
   `ds3vita`, `ds4vita`, `vita-ns-controller`, and the like. They cannot run
   alongside this one.
2. Copy `ds4bt.skprx` to `ur0:tai/`.
3. Edit the taiHEN config your Vita actually uses. `ux0:tai/config.txt` wins
   if it exists; otherwise it's `ur0:tai/config.txt`. Add one line under the
   existing `*KERNEL` section:
   ```
   *KERNEL
   ur0:tai/ds4bt.skprx
   ```
4. Install `ds4bt.vpk` with VitaShell. It needs *Enable unsafe homebrew* in
   HENkaku settings.
5. Reboot the Vita.

If the Vita gets stuck at boot, hold **L** while it starts to skip plugins,
then remove the line.

## Pair with Windows

1. Open **DS4 BT Controller** on the Vita. The amber display should say
   `STANDBY`. If it says `PLUGIN NOT LOADED`, step 3 above didn't take.
2. Hold the **● PAIR** key for 1.5 seconds. The display shows `PAIRING`.
3. On the PC, open **Settings → Bluetooth & devices → Add device → Bluetooth**
   and pick **Wireless Controller**.
4. The display shows `LINK ON AIR`, and the reels spin. When `DS4` appears
   after it, the PC has switched to full DualShock 4 reports with touchpad and
   motion.

After that, pressing any button on the Vita while the app is open reconnects
to the same PC, just as a real DS4 does when you press PS. The display says
`PRESS X TO CONNECT` whenever the link is down. Windows won't reconnect by
itself, and adding the device again in Windows doesn't work while it's still
listed there.

Steam and DS4Windows recognise it as a DualShock 4 because they key off the
VID/PID, so XInput games work through either of them. Without them, Windows
sees a generic DirectInput gamepad, which is what a real DS4 looks like too.

## Controls

| Vita | DS4 |
|---|---|
| Face buttons, D-pad, both sticks | Same |
| L / R | L1 / R1 |
| Start / Select | Options / Share |
| Touch keys **L2 / R2** (top corners) | L2 / R2 (full pull) |
| Touch keys **L3 / R3** (side keys) | L3 / R3 |
| Cassette window (VMU) | Touchpad (two fingers). Hold still 2 s to pick a GIF |
| **▶ PS** key | PS button |
| **❚❚ CLICK** key | Touchpad click |
| **∿ GYRO** key | Motion on/off (off by default) |
| **● PAIR** (hold 1.5 s) | Open a new pairing window |
| **⏏ FORGET** (hold 3 s) | Forget the remembered PC |
| Tap the display | Cycle display/LED colour: amber, VFD teal, ice blue, red LED, phosphor green, white (remembered) |

The Vita's physical PS button still goes to LiveArea, and input stops while
the app is not in the foreground. Use the on-screen PS key instead.

## VMU (Vita Media Unit)

The cassette window doubles as the **VMU (Vita Media Unit)**, a nod to the
Dreamcast's VMU: it can play an animated GIF instead of the cassette and its
spinning reels.

1. Copy `.gif` files to `ux0:data/ds4bt/` (the app creates the folder on
   first launch). `sample-tape.gif` from the release is a test loop.
2. In the app, **hold one finger still on the cassette for 2 seconds**. A bar
   fills along the bottom, then the display shows `VMU SELECT`.
3. **Tap** the cassette to cycle through your GIFs. The first choice is always
   `REELS`.
4. **Hold for 1 second** to set the one showing. It's remembered across
   restarts. Leaving it alone for 20 seconds cancels.

While the selector is open, cassette touches are not sent to the PC. In normal
play, swipes, taps, two fingers or a finger that drifts never open it. If no
GIF is found, or the chosen one can't be read, the reels show.

**Best results:** 536 × 268 pixels, a 2:1 shape (or 268 × 134 for chunky pixel art), 15 to
30 frames per second, under 8 MB. Other sizes are scaled to fill the spot and
the overflow is cropped, never stretched. GIFs up to 1024 × 1024 load; larger
ones are skipped. GIF is limited to 256 colours per frame, which suits the
amber look.

## How it works

```
app (DSBT00001, user mode)                 ds4bt.skprx (taiHEN kernel plugin)
  sceCtrl / sceTouch / sceMotion             patches SceBt in memory (3.60 offsets):
  pad_layout + vita_map  ──syscall──▶          name, class 0x002508, PnP 054C:09CC,
  draws the cassette deck                       HID SDP record, NoInputNoOutput pairing
                                              hooks HCI + L2CAP to own PSM 0x11/0x13
                                              protocol/ds4.c builds reports 0x01/0x11,
                                                answers GET_REPORT 0x05, parses rumble
```

The Bluetooth transport comes from
[vita-ns-controller](https://github.com/kyokuheishin/vita-ns-controller) by
kyokuheishin (MIT; licence in `third_party/`). That project proved SceBt can
act as an HID *device* and pairs as a Switch Pro Controller. This project keeps
its transport and replaces the Nintendo protocol with DS4:

- `protocol/ds4.c`: DS4 Bluetooth reports. Starts with simple report 0x01, and
  switches to report 0x11 (with CRC32, IMU and touchpad) once the host reads
  feature 0x05, which is what real DS4s do.
- `protocol/ds4_sdp.c`: builds the HID service record in SceBt's private SDP
  format. That format has one-byte record sizes and a 290-byte patch region,
  so the report descriptor is trimmed to 96 bytes (a real DS4's is about 350).
  It keeps every report Windows, Steam and DS4Windows use.
- `kernel/ds4bt.c`: the plugin. Compared with upstream, the Switch-specific
  handshake is gone. HID control traffic (GET_REPORT, SET_REPORT,
  SET_PROTOCOL) is answered on both channel types. L2CAP configuration accepts
  the PC's MTU and options instead of expecting the Switch's exact values.
- `app/`: the controller screen, drawn in software with no C library, plus
  its own GIF decoder (`gif.c`) and the cassette gestures (`gesture.c`).

## Known risks

1. **Firmware 3.60 only.** The SceBt offsets are for 3.60, and the plugin
   refuses to patch anything if the module doesn't match byte for byte.
2. **Hosts other than Windows are untested.** Each Bluetooth stack asks for
   slightly different things. If pairing stops partway, the trace log shows
   exactly where.
3. **Name.** SceBt's own name buffer only holds 16 characters, so the plugin
   writes "Wireless Controller" over HCI. If SceBt rewrites the name later,
   Windows may briefly show "Wireless Control". The VID/PID is what matters for
   drivers either way.
4. **Motion axes** are mapped from the Vita's sensors by reasoning, not
   measurement. That's why GYRO is off by default.
5. **No rumble.** The Vita has no vibration motor. Rumble and lightbar
   requests are parsed, and the lightbar colour shows as a strip on the
   cassette.

## Input latency (version 2)

The first hardware test showed lag right after connecting that faded over a
minute, plus occasional short hitches. Version 2 fixes this (confirmed on a real Vita):

- **Sampling is no longer tied to drawing.** The app reads buttons, sticks
  and touch on its own thread at 500 Hz instead of once per rendered frame.
- **Sending is no longer tied to the trace log.** The plugin used to send
  reports from the same thread that writes `ds4bt-trace.txt`, one file write
  per event. Right after connecting, the log is busy, so reports waited
  behind file I/O. Reports now go out on their own thread, the log is written
  in batches, and routine traffic (packet completions, PC output reports,
  button changes) is no longer logged.
- **Sniff mode is refused.** Windows can put a Bluetooth HID link into a
  power-saving mode that holds each report until the next time slot. The
  plugin now disables that on the link, and asks to leave it if the PC
  enters it anyway.
- **Two reports can be on air at once** instead of one, and the rate cap
  went from 125 to 250 reports a second.

If lag is still there, the trace log shows sniff mode as an HCI event that
starts `14` and the plugin's reaction as a line containing `4C`.

## FAQ

**The controller disconnects after a while of not touching it.**
That's Steam, not the Vita. Steam turns off idle wireless controllers after
15 minutes by default (Steam → Settings → Controller → *Turn off controller
when idle*). Press any button on the Vita (with the app open) and it
reconnects to the same PC. You don't need to re-pair. Turn the Steam option
off if you'd rather it never disconnects.

**Windows says "Setup incomplete because of a metered connection".**
That message refers to Windows downloading extra driver info, and the
controller still works. If you want it gone, turn on *Download over metered
connections* under Settings → Bluetooth & devices → Devices.

**Do I need to remove and re-pair the Vita after it disconnects?**
No. Press X on the Vita (the display says `PRESS X TO CONNECT`). Remove and re-pair only if you used **⏏ FORGET** on the Vita or removed
the device in Windows.

## Troubleshooting

The plugin logs to `ux0:data/ds4bt-trace.txt`. If pairing or reconnecting
fails, copy that file off the Vita (VitaShell FTP or USB) and share it.

> **Privacy:** the trace log contains your PC's Bluetooth address, buried in
> raw packet dumps where it's hard to mask by hand. Don't post it publicly
> (GitHub issues, Reddit, Discord). Send it privately instead.

Writing these words to `ux0:data/ds4bt-command.txt` triggers an action:
`apply` re-sends the name/class/EIR, `clear` empties the trace, and `forget`
drops the remembered PC.

## Build

The release binaries were built with VitaSDK's toolchain tools and
`arm-none-eabi-gcc`. To build them yourself with a normal
[VitaSDK](https://vitasdk.org) install:

```
cmake -S . -B build && cmake --build build              # build/ds4bt.skprx
cmake -S app -B app/build && cmake --build app/build    # app/build/ds4bt.vpk
make test       # protocol, gesture and GIF decoder tests on your PC
make preview    # re-render docs/screen-*.png
python3 tools/make_livearea.py   # regenerate the LiveArea art
```

## Fallback

If Bluetooth device mode won't cooperate,
[VitaPad-NG](https://github.com/bclarke123/VitaPad-NG) already gives you a DS4
on Windows over Wi-Fi or USB. It needs a small PC client and ViGEmBus.

## Credits and licence

MIT licence, see `LICENSE`. The Bluetooth transport is adapted from
[vita-ns-controller](https://github.com/kyokuheishin/vita-ns-controller) by
kyokuheishin (MIT); see `third_party/`. Thanks to the HENkaku, taiHEN and
VitaSDK teams.

Not affiliated with or endorsed by Sony Interactive Entertainment.
"DualShock" and "PlayStation" are trademarks of Sony Interactive Entertainment.
Not affiliated with Sega; "Dreamcast" is a trademark of Sega Corporation.
