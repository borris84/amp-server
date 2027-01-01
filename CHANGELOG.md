# Change Log

## Unreleased (borris84 fork)

* App login (your call sign and AllStarLink password instead of a node number) works with ASL3 and other Asterisk nodes. 
They refused the call with "No such context/extension", because it asked for the node in a way that only Ampersand understood.
* **Node check**, as ASL3's asl-node-auth-check: **Check This Node** on the configuration page, or `sudo amp-server --check`. It 
looks for mistakes in the settings, whether the node is registered, the address that others see, DNS, and whether other nodes 
can call this one, and says what to do about what it finds. `amp-server-rx "rpt show registrations"` shows the registration.
* **Hardware sidetone**: with **Sidetone** set to "Enabled (Hardware)", the sound card itself plays your microphone (or 
receiver) while carrier detect is active, and is muted when it ends. There is no delay. It has a gain of its own.
* **Audio processing**, after USBRadioPlus from rpt_advanced: equalizer, expander, AGC, de-esser, compressor, limiters and 
a band-pass filter, set up separately for what the node hears and for what you hear from it (not its speech and tones). 
It is a section of the configuration page that opens part by part, with presets and measurements. Off until you turn it on. 
Changes are heard within a second or two, without a break in the audio.
* For radios with flat audio: de-emphasis, pre-emphasis, and a PL filter (a high-pass filter, or a notch at your tone).
* Speech: one more engine, **Kanti Tiny**, a small neural voice that comes with amp-server. Its speed and pitch can be 
changed as with the others. It starts to speak while the rest is still being made, which matters on a Raspberry Pi Zero 2 W.
* The courtesy tone after you key always plays, over whoever is talking on a linked node. Before, it was left out if
somebody else was talking when you unkeyed.
* The answer to a POKE ("are you there?") is the same as Asterisk's. Transceive (the Mac app) didn't take ours, so its 
connect button stayed off for this node.
* Text, key-up and other messages from nodes are acknowledged right away, and again when they are sent again. Without 
that, a SharkRF M1KE with newer firmware gave up on its call after some seconds and called again, over and over.
* A node that calls again without having hung up replaces its earlier call (from the same address only). The log says 
why a node hung up, when it gives a reason.
* Speech: DECtalk said "comma" after a node number at the end of a sentence (ex: "Command mode") when 
**Say Nodes By** is both the call sign and the number.
* Speech: when a node connects or disconnects here, the announcements about nodes behind the links that still wait
are dropped, only the one being said is finished. On a busy network they went on for minutes after you disconnected.
* Courtesy tones: the one after a linked station plays right away when that station says that it unkeyed. 
**Courtesy Delay** is only for stations that stop without saying so, and for your own transmissions.
* Courtesy tones: there is none after speech, the parrot or a recording any more, only after somebody has talked.
* Speech: **Announce Connections** can include the nodes that come and go behind the ones that you are connected to, 
and which node each one is connected to. It is off until you choose it.
* Speech: if the engine that you chose isn't installed, the radio's announcements use one that is (they were left 
out), and the configuration page says how to install DECtalk.
* DTMF commands for the permanent links, with AllStarLink 3's numbers: `*811` and a node removes one, `*812` makes one 
in monitor mode and `*813` in transceive mode. `*806` is the same as `*71`: it disconnects everything except the 
permanent links.
* What the receiver or microphone hears is never sent on over -2 dBFS: a limiter with a look-ahead of 1 ms, 
which is always on. The level meter shows the audio before it.
* Speech: DECtalk has a field for its own commands on the configuration page, for custom voices 
(ex: `[:np][:dv ap 90 pr 180]`).
* Less delay between the radio and the rest: the audio is processed right after it comes from the sound card 
(it waited for up to 20 ms), and the sound card is kept playing, because it takes about 30 ms to start 
(`AMP_PLAY_DELAY_MS`, `AMP_TICK_ALIGN`). See "Audio Delay (Sound Card)" in docs/user.md.
* All of the program is loaded when it starts, and not from the SD card when a part of it is first used, which 
could hold up the audio.
* Fixed: the second block of each transmission had the same time as the first one.
* Less delay: what comes in from the network was always held for 200 ms, so that late packets could still 
be played. Now it is held for as long as each connection needs, 40 to 200 ms (`AMP_JITTER_MIN_MS` and 
`AMP_JITTER_MAX_MS` in `/etc/amp-server.env`). See "Audio Delay" in docs/user.md.
* The version that AllStarLink's stats show says which program it is: "amp-server-2026.12.28", not only "2026.12.28".
* AllStarLink's new stats system: the links to a node's stats on the web page go to its new address, 
www.allstarlink.org/stats.
* A node that is keyed very often sends fewer key and unkey reports to AllStarLink: a burst of 25, then one 
every 10 seconds, and none for at least a minute if the server says there are too many. It allows 60 in 5 minutes, 
and blocks an address that keeps going over that.
* The parrot (`*76`) judges the level from the average (the loudest second) in place of the peak, 
which follows how loud a voice sounds. There are seven levels: way, way too high (-16 dBFS and up), 
critically high (-19), high (-22), good (-30), low (-39), very low (-59), and below that "Sorry, I didn't 
hear anything." The peak is still said.
* The parrot (`*76`) is ready right away: it no longer says "Parrot connected. Stand by." and 
"Node is unregistered" first, only "Ready to record."
* Courtesy tones: a fourth one, for when you key while you only monitor what is linked and nobody 
hears you. It is high and then low by default, so that it can be told from the others.
* Configuration page: a screen reader reads the EchoLink and Say Nodes By settings as it does the 
others, without the text around them.
* CODEC Priority: G.726 is now directly under 8K linear by default, ahead of mu-law. Many HamVoIP nodes
prefer G.726, and with mu-law ahead of it they can skip over mu-law and not negotiate at all. This is for new 
installs: saved settings keep their order, so on a node that you already have, move G.726 up above 
mu-law on the configuration page. See "CODEC Priority" in docs/user.md.
* The parrot (`*76`) can be left with `#` or `*76` again, and says how loud the recording was ("Level is 
good.") after the peak and the average, before it plays it. Its white noise (DTMF 3) was silent.
* Speech on the radio: nodes that connect and disconnect, connections that fail, and command
mode. Off until it is turned on under Speech on the configuration page, which has the engine, 
accent, voice, speed, pitch and volume, and plays them in the browser. eSpeak NG and TGSpeechBox
come with amp-server; the installer can build DECtalk. Speech is played over the conversation, 9 dB
quieter while someone talks (or it waits until nobody does), says nodes by number, call sign or both,
and can read text messages. See "Speech" in docs/user.md.
* DTMF can be sent to another node: Send DTMF on the main page takes any number of digits at
once, for the node that is connected, one that you choose, or this node, and says what was
sent. The DTMF buttons go there too (they only ever went to this node).
* DTMF commands are carried out with their last digit, not about 3 seconds later: the program 
has AllStarLink's list of nodes now, and knows when a number is complete. `#` ends one that isn't in the list.
* Command mode, as in AllStarLink: `*4` and a node, and the DTMF that follows goes to it until `#`.
`0` is the last node: `*40`, and `*10`, `*20` and `*30` too. See "DTMF" in docs/user.md.
* Stop Sending After DTMF on the configuration page, on by default: once a digit is heard, 
nothing more of that transmission goes to the network.
* DTMF commands need their `*`: 111 was taken as *11 (disconnect node 1).
* DTMF from the radio is recognized much more reliably. The digits 3, B and C were mostly missed
unless their lower tone was the stronger one, others were lost to a short dropout, and tones that 
differ in level by more than 4 dB (or 8 dB, the other way) weren't heard. Voices are taken for a digit less often too.
* Start Trim on the configuration page: silences the first milliseconds of each transmission
that the node receives, for a push-to-talk switch that clicks. Off (0) by default. 

* Opus: the last few milliseconds of a transmission were heard at the start of the next one
(a click, or a bit of a word). Fixed for what is sent and what is received; it is gone 
completely when the other end has this version too.

* Receive Noise Reduction (RNNoise) on the configuration page, off by default: takes 
background noise out of what your receiver or microphone hears. See "Noise Reduction" in docs/user.md.

* Squelch Tail Trim on the configuration page: what was called Receive Audio Delay, and
explained. A tail that was cut can't be heard any more at the start of the next transmission 
when that comes right after it.

* Courtesy tones can have up to four frequencies at the same time, ex: `(500,400,50,2048)`.
The second one was taken but never played. A pause (a frequency of 0) is silent now.

* COS and PTT come back by themselves when a USB interface is unplugged and plugged in 
again, or drops off for a moment (ex: not enough power). Before, they stayed dead until a
restart or a save. COS can't stay stuck on when its device goes away or another one is
picked, a COS device that isn't there doesn't keep PTT from working, the two can't close or
share each other's device, and the log shows which signal is used, not only the device.

* Switching from AllStarLink without unplugging the USB interface: AllStarLink's drivers can
leave its HID interface without a kernel driver (no /dev/hidraw, "Unable to resolve COS HID
... -3"). The service gives it back when it starts.

* Courtesy tones: a check box turns them on, **off by default**, and there are three: after
you key with stations linked, after a linked station keys, and after you key with nothing
linked. All are 440 Hz for 100 ms until you change them. This replaces the one tone there
was ("courtesyTone"), which was always on: its setting isn't used any more.

* The default favorites have 55553 (Parrot) instead of 61057, which is gone. A node that has
saved its favorites keeps them.

* EchoLink on the configuration page: its fields could not be filled in on a node that never
had EchoLink settings. The private node that it uses inside the server is 1999 by itself,
and is explained and moved to the end. Directory Servers left empty means EchoLink's own.

* App login (ASL App Authentication, ASL002): **Connect As** on the configuration page is
a node (the node number and its password, as before) or an app (an allstarlink.org call
sign and password, as the AllStarLink apps use). As an app the server has no node number
and isn't registered: it calls nodes with a one-time token for each call, and they see it
by its call sign. The password isn't shown on the page or written to the log. See "Node
Or App Login" in docs/user.md.

* Permanent links on the main page: a list of them with how each is doing, a form to add
one (transceive or monitor) and a Remove button for each. The page's Disconnect All leaves
them, as `ilink 6` does (it dropped them, and they were dialed again).

* Opus encoding can be set for every Opus call: `AMP_OPUS_COMPLEXITY` (0 fastest to 10
best; the default stays 9, libopus's own) and `AMP_OPUS_BITRATE` (default 64 kbps). A lower
complexity saves some CPU with many Opus callers. The log shows both at startup.

* The udev rules that the installer puts in place cover the same radio interfaces as
ASL3's: C-Media (0d8c) and now the AIOC (1209), the HID interface and the device; the
"volume down" fix (hwdb) is for every C-Media product ID, not only 0012.

* AMI, the same as amp-hub's (allmon3, AllScan, Supermon): `AMP_AMI_USERS_FILE` and
`AMP_AMI_BIND` in `/etc/amp-server.env`. Links from the command socket and AMI (app_rpt's
`ilink` functions), and permanent links kept in `/var/lib/amp-server/links.json`
(`AMP_LINKS_FILE`), dialed again when they drop. See "Links And AMI" in docs/user.md.

* Audio at full scale from 8K and 16K CODECs (ulaw, 8K linear, GSM, G.722, 16K linear):
the filters that take it to and from 48K go over full scale on it (up to about +2 dBFS),
and that came out as cracks (the sample wrapped around to the other sign). It now goes
through a look-ahead limiter at -0.1 dBFS instead; anything under full scale is unchanged
(2 ms later).

* No more pokes to 61057.nodes.allstarlink.org: the node looked it up every 2 minutes
(logging an error whenever it couldn't) and poked it to keep a firewall hole open, and
that node is gone. Pokes from other nodes are still answered.

* CODEC priority: which CODECs the node offers, and in what order, is one setting,
`codecPriority` (ex: `opus,slin16,slin8,ulaw,g726`), and the CODEC Priority list on the
configuration page (check boxes and Move up/down buttons; it works with a keyboard and a
screen reader). Opus is now first, and on, by default; 48K linear is offered only when it
is turned on, and goes where it is put (it was always first). Outgoing calls ask for the
first CODEC of the list (they always asked for 16K linear). A configuration file from
before keeps what its codecG722 and codecSlin48 switches turned on, after Opus.

* The AllStarLink stats count a node's key-up as ending when it unkeys (they
were counting 300 ms past its last audio: the unkey time was read wrongly).

* Link lists include the nodes behind each link, as app_rpt's do: a node connected
here is told of the other links and of everything linked to them (so an app on a node
two hops away sees the whole network), and so is `rpt nodes`. Each node is listed once.
The AllStarLink stats only have the node's direct links (as app_rpt's do), so its stats
page shows the nodes that it is connected to.
* No click at the start of a transmission: the last few ms of a caller's previous
transmission (held by the loss concealment, the resampler and the G.722/G.726/GSM
decoders) were heard at the start of its next one, and the same when sending.
* EchoLink (the EchoLink section of the configuration page): stations connect to a
node of their own, always linked to the node; directory login, stations checked
against the directory and the allow/deny lists, several at once, *3 to connect out,
chat, `amp-server-rx echolink` commands. Needs libgsm (`libgsm1-dev` to build).
* Allow/deny lists (ASL3's `database put allowlist/<node>` ...): the node's for
AllStar callers (`AMP_LISTS_FILE`, default /var/lib/amp-server/lists.json), and
EchoLink's node's own for EchoLink stations (`AMP_ECHOLINK_LISTS_FILE`, default
/var/lib/amp-server/echolink-lists.json). Commands go to the node they name.
* A connected caller or EchoLink station is dropped within a second when its lists stop
letting it in.
* Saving the configuration page keeps the settings that aren't on the page (they
were dropped before).
* Optional CODECs on the configuration page, all off by default: G.722,
Opus (48 kHz, up to 20 kHz audio) and 48K linear (only usable with other
Ampersand nodes that support it; ~800 kbps each way per call). Preference
order is 48K linear, Opus, 16K linear, G.722, 8K linear, mu-law, G.726.
* Packet loss concealment for 48K linear.
* App connections (ASL App Authentication) setting on the configuration page.
* The stats report to ASL now has real values for everything that an ASL node
reports (it sent zeros before): total key-ups, TX time, kerchunks (a transmission
under half a second), time outs, commands run, whether a connection is 
transmitting right now and the time since the last key or unkey. A key-up and 
an unkey are reported right away, as on ASL, and the node list is kept current. 
These are counted per connection, not in real time: two connections talking 
for 10 seconds at once count as 20 seconds. `aslStatIntervalSec` in the 
configuration file sets how often the full report goes (default 180).
* Icecast streaming of the audio of the node: MP3 at a configurable bit rate, 
mono or stereo, at 48, 16 or 8 kHz (16 kbps/8 kHz mono for Broadcastify), several 
streams at once, each kept connected quietly. Stereo places callers by 
connection order, and a -0.1 dBFS limiter protects the stream from clipping. 
Settings are `icecast<n>...` in the configuration file (see docs/user.md) and 
are read at startup. Builds need `libmp3lame-dev` and `libshout3-dev` (without
them streaming is left out).
* Local commands for scripts, like `asterisk -rx` with app_rpt: 
`amp-server-rx "rpt show variables <node>"` (the `RPT_RXKEYED`, `RPT_TXKEYED`,
`RPT_LINKS`, `RPT_NUMLINKS`, `RPT_ALINKS`, `RPT_NUMALINKS`, `RPT_ETXKEYED` and 
`RPT_AUTOPATCHUP` variables) and `amp-server-rx "rpt stats <node>"`, over a 
Unix socket (`--controlsocket`, `AMP_CONTROL_SOCKET`, default 
`/run/amp-server/control.sock`).
* The parrot (DTMF *76) says when a recording has a PL tone (CTCSS) or a DCS code
under the audio, and which one: it is often the loudest thing in the recording and 
makes the levels read high.
* The parrot (DTMF *76): what it says after a recording can be changed with a JSON file 
(`parrotSummaryFile` in the configuration file: the words, the order, phrases picked at 
random, where the recording goes). It no longer says "Playback". `parrotSpeakDelayMs` is how 
long it waits after it starts transmitting before it speaks (default 500). See asl-parrot's 
docs/parrot-summary.md.
* The parrot (DTMF *76) can archive the audio that callers send to it (not what it plays
back): a WAV file for each transmission at the sampling rate of the caller's CODEC, named
`YYYY-MM-DD-HH-MM-SS-NODE.wav` (the node number, or the call sign of an app). Off by 
default: `"parrotArchive": "ON"` and `"parrotArchiveDir"` (default `/var/lib/amp-server/archive`) 
in the configuration file.
* Builds need libopus (`libopus-dev`); installs need `libopus0`.

## 20260626

* Silence compiler warnings on DecTalk library.
* Cleaned up mixer gain enumeration bug that was creating a slow 
configuration page as reported by Tom KJ7T.

## 20260610

* Changed internal timing to use a monotonic clock instead of a real-time clock.
This was done to avoid some strange behavior observed when the NTP-based system
clock adjustments were happening behind the scenes, particularly during initial 
boot.

## 20260608

* Enabled Log tab on web UI.

## 20260608

* Added !!DISCONNECT!! support for HamVOIP compatibility.
* Removed T TALKERID text message.
* Cleared up a defect found by Steve KD3CSK. Startup was crashing
if no USB sound device was attached.

## 20260607

* No longer re-transmitting NEW messages on initial connection.
* Cleaned up a few more IAX protocol issues.

## 20260601

* Addressed some problems with communications on non-USB serial ports 
in order to support SHARI programming cleanly.

## 20260527

* Added authentication file for private nodes.
* Enabled MD5 authentication challenges or private nodes.
* Improved support for explicit URI connection strings.
* Enabled Ed25519 authentication based on ampr.org public keys. This takes
priority over source-IP validation if available.
* Improved favorites system to include support for explicit URI connection strings. This 
is particularly relevant for private node connections.
* Addressed disconnect/reconnect problems pointed out by Patrick N2DYI.
* Added a "Running" indication on the home page per request of David NR9V.
* Now writing basic startup information and error messages into the syslog.
* Made some changes to the home page HTML to improve accessibility for screen readers.

## 20260520

* Fixed 61057 POKE port number.
* Addressed a protocol violation with PING/PONG. PONG timestamp is now 
matching PING.

## 20260516

* Lots of refactoring of USB audio to try to resolve overrun problem
demonstrated by David NR9V on his Arduino Uno Q.
* Improvements to DTMF handling.
* Corrected some bugs that caused calls to be dropped during unrelated
configuration changes.

## 20260512

* Improved recovery from USB plug/unplug situation.
* Added debounce on PTT signal to improve Shari/ANH performance. 
* Cleaned up a logic error with re-transmit, now holding all messages (except ACK)
in the retransmit buffer, regardless of whether ACK is needed.
* Per request of Joe KA9OPL, added audio feedback on DTMF buttons.

## 20260511

* Improved the management of the USB audio buffer on playback.

## 20260510

* Fixed a problem with USB device hierarchy pointed out by Patrick N2DYI. Tested
using AllScan UCI80, UCI90, URI110, and ANH95.

## 20260505

* Addressed a problem with sequence-number wrap-around that would cause disconnects.
* Major change to the way COS/PTT signals are configured. Now fully supporting serial
control for these signals.

## 2026-04-28

* Refactoring to simplify retransmission buffer. Found an issue with handling
of VNAK and fixed it.

## 2026-04-27

* Release for Patrick N2DYI, working on resolving a delay issue that shows
up on the local echo (sidetone) feature after the first transmission.

## 2026-03-05

* Added local echo duplex mode and local echo gain.

## 2026-02-25

* Problems with the 8K linear CODEC have been addressed.
* The accessibility of the user interface has been improved. (Thanks
to Joe KA9OPL for his help on this)
* By popular demand, initial support for SA818/SHARI-style devices has been added.
* Node statistics have been enabled. 

## 2026-02-16

* The --httppwd command-line option was added to allow a password to be set
for the user interface. By default there is no authentication required. Thanks to 
Smitty WB1G for this suggestion.
* Internal changes have been made to improve performance and scalability.
* Problems with CODEC negotiation have been addressed.
* Support for the G.726 AAL2 CODEC has been added.

## 2026-02-07

* Major update to the user interface.  Important points:
  - There are now status/error messages on the bottom of the screen to
    provide feedback when connections fail.
  - The list of connected nodes has been enhanced to include active
    talker (more later) and the list of linked nodes as reported by
    the "L" text message.
  - Any nodes that that are actively talking will be highlighted in blue.
  - Favorites can now be specified on the configuration page in
    comma-separated "nodenumber:text description" format. For example
    "61057:ASL Parrot".
  - A callsign can now be entered on the configuration page. This is
    used as the Talker ID for transmissions originating from the
    hardware connected to your node.
  - The kerchunk filter can be selectively enabled for the comma-separated
    list of nodes entered on the configuration page.
* Added outbound L telemetry text message to allow other nodes to see the linked stations
* An initial implementation of the Talker ID feature has been provided. This
will pass the callsign of the speaker through the network. Obviously,
this only works for Ampersand nodes.
* The coefficients on the various low-pass filters have been refined to improve
audio performance.

## 2026-01-30

- Changed shape of low-pass filters used for decimation/interpolation
to improve audio quality.

## 2026-01-28

- Web UI switched to dark mode per NR9V suggestion.
- Added audio level meters to Web UI.
- Enabled DTMF keypad on Web UI.
- Added high-speed serial audio interface for SDRC integration.
- Addresses a few defects related to connection management.
