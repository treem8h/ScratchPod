# Bluetooth on NeoPod

Bluetooth audio is available from v1.7.0 on the Fosi Audio DAP Neo. The owner
confirmed playback and the play/pause/skip pop fix with the V170 image on a
physical player. Compatibility with every headphone or sample rate is not
claimed.

## Turn Bluetooth on or off

Open **Settings → Audio → Bluetooth**, select **Bluetooth** and press OK.
Bluetooth defaults to Off on a fresh setup. Your chosen On/Off setting is saved.
Turning it off preserves your saved devices. Back leaves the menu without
turning Bluetooth off.

## Pair new headphones or a speaker

1. Choose **Pair new device**. This enables Bluetooth if necessary and starts
   discovery once the module is ready.
2. Put the headphones or speaker into pairing mode.
3. Select its name with the wheel and press **OK**.
4. Wait for **Connected**. Audio starts automatically once the connection settles.

Finding a device does not pair it. Only selecting its result requests a new
pairing. Leaving Pair new device cancels discovery. Choose Search again if needed.

## Saved devices (no automatic reconnect since 1.9.1)

Up to six device addresses/names are stored in **`.echo/bluetooth.bin`** on the
MicroSD card. Since 1.9.1 NeoPod never connects on its own: no background
retries, no reconnect on play or on wake, and no module restarts the user did
not cause. Connect by choosing a device from the main-menu **Headphones** row
or from **Settings > Bluetooth**. The Headphones row shows the connected device,
"Connecting" only while a connect you started is running, and otherwise the
last device. If a connect you started fails, the module is restarted once and
the same device is tried again. Headphones that connect to the player by
themselves (a saved device) are accepted. The module protocol has no command
for a non-connectable or low-power idle state; with nothing connected NeoPod
only polls the module status.

Under **Saved devices**, choose a device and select:

- **Connect:** connect to that saved device, enabling Bluetooth if necessary.
- **Disconnect:** end the connection; the player also refuses that device
  connecting by itself until you choose Connect or toggle Bluetooth Off/On.
- **Forget device:** confirm removal of the saved NeoPod record and disconnect
  it if active.

Forget does not erase the headphones' own saved pairing record or claim to
erase the module's internal bond-key database. Remove the player from the
headphones' remembered devices as well if you want to clear their record.

## Playback transitions

The module stays connected while paused. NeoPod fades PCM to silence and keeps
feeding zero samples instead of leaving the I2S input without data. Play
resumes from the paused stereo frame with a fade-in. Same-rate track loading
uses the same silent feed. A sample-rate change still requires hardware clock
reconfiguration with module muting around it.

The tested pop fix also holds the external DAC mute/volume controls steady
during Bluetooth pause/resume and settles DAC initialization before module
unmute. Normal wired playback and explicit volume controls remain available.

## Troubleshooting

- **No devices appear:** check headphone pairing mode and select Search again.
- **Cannot add a device:** the list holds six devices; forget one first if full.
- **Device does not reconnect:** choose it from the Headphones row; the player
  no longer reconnects by itself.
- **Could not save settings:** check the MicroSD card is present and writable.
- **Unexpected disconnect:** turn Bluetooth Off before connecting USB. If
  available, `.echo/neo-bt.txt` contains the recent UART commands, replies and
  state changes for a bug report.

When updating, preserve `bluetooth.bin`, settings, library and artwork. Replace
the matching firmware/scanner files listed in the release instructions.

## Connection indication (v1.7.2)

Reconnect-command acknowledgements alone do not indicate a connection. NeoPod queries the module and waits for a complete connected status report before showing Connected or starting Bluetooth audio. While headphones are off it can keep retrying, but the top-bar icon should continue flashing. It becomes solid only after the module reports a connected link.

## Automatic pause and resume (v1.7.3)

Losing the Bluetooth connection pauses music that was playing. Once headphones reconnect and their audio stream is ready, NeoPod resumes that automatically paused session. Music you paused yourself stays paused. Manual play/pause cancels pending automatic resume. Wired headphone unplug/replug uses the same behavior; wired jack changes are ignored during a connected Bluetooth session.

## Headphone controls (ScratchPod 1.1, to be confirmed on the player)

The module sends the headphones' AVRCP keys as two-byte lines: `CC` play, `CP`
pause, `CB` next, `CA` previous; `CU` and `CD` are taken as volume up/down.
`CC` and `CP` both toggle the player (play when paused, pause when playing): with
no play-status notice the headphones guess the player's state, and AirPods send
`CP` for the first tap after connecting to a paused player. A second toggle
within 0.4 s is ignored. Next/previous act like the player keys; each volume
click moves 3 of the 50 steps (about 6 %, like an iPhone's 16 steps). A pause
from the headphones releases the output at once (the player's own pause keeps
the 15 s silent feed). No AVRCP play-status
notice or absolute-volume command is sent to the module: stock V137 has the
C86/C87 notice code for version-5 modules (the Neo reports `CV15`) but never
calls it, and no absolute-volume or codec command is known. The module encodes
the PCM we feed it (the track's own rate, 44.1–96 kHz) by itself; no command
chooses the codec, so it is assumed SBC.

To record what a pair of headphones sends, create an empty `/.echo/bt-log.on` on
the MicroSD. The flag is checked once per power-on, as soon as the player starts
(without taking one of the open-file slots); the player then creates
`/.echo/bt-log2.txt` (16 KB) if needed, zeroes it and writes `BOOT` at its
start straight away, so the file shows whether the writer works at all. Every
raw module line except the `CQ` polls is appended, through every Bluetooth
restart and USB session of that power-on, until the file is full. Pending
bytes are written in 512-byte pages once no new line has come for a second
(at the latest after 10 s), when a page is full, right before a USB Storage
session and before the player turns off; a failed write is retried a second
later. A burst of more than one page in one go loses the rest of that page.
Copy the file off before turning the player on again (a USB copy while it
stays on is fine: it keeps appending).
