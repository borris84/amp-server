# Ampersand Server User/Install Documentation

At the moment the Ampersand Server (amp-server) provides a basic [All Star Link](https://www.allstarlink.org/) node for desktop radio-less and simple hot-spot use. Future releases will enable more functionality. Send
comments/questions to Bruce MacKinnon (KC1FSZ) using the e-mail address in [QRZ](https://www.qrz.com/db/KC1FSZ).

This is experimental work that explores the potential of ASL linking 
without the use of the Asterisk PBX system. [Project documentation is here](https://mackinnon.info/ampersand/). 

> [!IMPORTANT]
> **To install this fork** (with the features in its CHANGELOG), on Debian 13 (amd64 or
> arm64) run:
>
>     curl -fsSL https://borris84.github.io/ampersand/install.sh | sudo bash
>
> It asks what to install and the few settings needed, and installs it as a service.
> Run it again to upgrade. See <https://borris84.github.io/ampersand/>.
>
> The packages linked below (and the steps that use them) are upstream Ampersand's,
> without this fork's changes. After installing, set the node up on its web page
> (http://<the machine>:8080/).

All of the testing of this system is happening on either:
* A Raspberry Pi 5 running Debian 12 Bookworm. This is an ARM-64 platform.
* A Dell Wyse 3040 mini-PC running Debian 13 Trixie. This is an x86-64 platform.

A separate build for ARM Cortex-M33 microcontroller boards has also been tested.
This will be documented separately.

All of my Linux testing has been done using an [AllScan](https://allscan.info/) UCI90 audio interface or the [Repeater Builder](https://www.repeater-builder.com/products/stm32-dvm.html) RB-USB RIM Lite module. Both are based on the C-Media C1xx audio 
chip. 

If you are looking for a cloud-based "virtual or "hub" server, the [Ampersand Hub Project](https://github.com/Ampersand-ASL/amp-hub) is a 
better choice for you.

The [change log is located here](../CHANGELOG.md). I try to keep it up to date.

> [!IMPORTANT]
> If you are using the AllStarLink system please [make a dontation](https://www.allstarlink.org/about/donate.php) to support the network. 

Network Setup (IPv4)
====================

There are other detailed sources of information about ASL network configuration so 
I won't repeat everything here. Bottom line:

* Make sure you are clear on what IAX (UDP) port your node is using. This assignment
happens on the [ASL Portal](https://www.allstarlink.org/portal/servers.php). UDP port 4569 is the common default.
* Make sure that your IAX port is properly configured on the Ampersand Configuration 
tab (see below).
* If you expect to receive inbound calls make sure that your IAX port is opened/forwarded through your firewall/NAT system.
* If you expect to receive inbound calls make sure that your IAX port is opened on any Linux/Windows firewall tools that are 
running on your machine (if applicable).
* You can test your network connection using the 55553 parrot. If the 55553 parrot
tells you that your "network test succeeded" that means that your firewall is open
and that you can accept inbound calls.

Network Setup (IPv6)
====================

(To follow shortly)

Installation Instructions (Linux)
=================================

Install required packages:

    sudo apt install wget net-tools libcurl4-gnutls-dev libopus0

An adjustment needs to be made to allow non-root users to access the HID interfaces. This is relevant to the COS/PTT signals. Create /etc/udev/rules.d/99-mydevice.rules with this contents:

    # The C-Media vendor ID
    SUBSYSTEM=="hidraw", ATTRS{idVendor}=="0d8c", MODE="0666", TAG+="uaccess"

(And include any other devices you plan to use. I've noticed that the ASL3 installer
also includes vendor ID 1209 in their configuration.)

The installer (https://borris84.github.io/ampersand/) does this for you: it installs
/etc/udev/rules.d/99-cm108-ampersand.rules for C-Media (0d8c) and AIOC (1209)
interfaces, the same devices as ASL3's rules, and /etc/udev/hwdb.d/50-cm108-ampersand.hwdb
(the "volume down" fix below, for every C-Media product ID), and puts the amp-server
user in the audio, plugdev and dialout groups.

Reboot, or just force reload of rules:

    sudo udevadm control --reload-rules
    sudo udevadm trigger

If you are already running the Ampersand Server (i.e. this is an upgrade),
you will need to shut down the service:

    sudo systemctl stop amp-server

Installation steps:

    export AMP_SERVER_VERSION=20260610
    export AMP_ARCH=$(uname -m)
    wget https://ampersand-asl.s3.us-west-1.amazonaws.com/releases/amp-${AMP_SERVER_VERSION}-${AMP_ARCH}.tar.gz
    tar xvf amp-${AMP_SERVER_VERSION}-${AMP_ARCH}.tar.gz
    ln -s amp-${AMP_SERVER_VERSION}-${AMP_ARCH} amp

In case you need the links:

* The latest package for arm-64 is here: [https://ampersand-asl.s3.us-west-1.amazonaws.com/releases/amp-20260610-aarch64.tar.gz](https://ampersand-asl.s3.us-west-1.amazonaws.com/releases/amp-20260610-aarch64.tar.gz)
* The latest package for x86-64 is here: [https://ampersand-asl.s3.us-west-1.amazonaws.com/releases/amp-20260610-x86_64.tar.gz](https://ampersand-asl.s3.us-west-1.amazonaws.com/releases/amp-20260610-x86_64.tar.gz)

Running the Server (Linux)
==========================

    cd amp
    ./amp-server 

Command-line options should be used if you want to override defaults:

* --httport (defaults to 8080).  Used to change the port that the web UI runs on.
* --httppwd (defaults to none).  Used to set the password for access to the web UI. Username
is always "user."  Please pay attention to shell quoting rules when using passwords that 
contain special characters.
* --config (defaults $HOME/amp-server.json). Used to change the location of the configuration 
file. This is particularly useful when running more than one server on the same machine.
* --trace Used to turn on extended network tracing.
* --capture Used to turn on full network capture. Creates a .pcap file in the current 
working directory.

The server is operated via a web UI. Point your browser to the server using port 8080 (the default), or a different port if you
have configured one on the command line. If you've set a password you will be prompted to
log in (username is always "user")  The main screen will look like this:

![Amp1](amp-server-home.jpg)

Running as a Linux Service
==========================

You might want to run your AMP Server as a service. This is optional, but
it will keep the server running after you log out or reboot.

Copy the amp-server binary to /usr/bin.

Create a service file called /lib/systemd/system/amp-server.service that looks
something like this:

    [Unit]
    Description=Ampersand ASL Server
    # Make sure that all USB devices are initialized before starting to avoid
    # any race conditions on reboot.
    After=network.target systemd-udev-settle.service sound.target
    Wants=network.target systemd-udev-settle.service sound.target
    # Avoid restart thrashing
    StartLimitIntervalSec=10

    [Service]
    Type=simple
    Restart=always
    RestartSec=5
    # Change to your id, best not to run as root
    User=bruce
    # Creates /run/amp-server, where the socket for amp-server-rx goes (see
    # "Asking The Server Questions From A Script" below)
    RuntimeDirectory=amp-server
    # Can add an optional password here by including --httppwd "YOURPASSWORD"
    ExecStart=/usr/bin/amp-server
    # Suggested by Tom KJ7T to resolve reboot race condition
    ExecStartPre=/bin/sleep 10
    WorkingDirectory=/tmp
    RestrictRealtime=off
    # Make the process real-time with high priority
    # The + requests higher privileges.
    ExecStartPost=+/bin/sh -c "/usr/bin/chrt --rr -p 50 $MAINPID"

    [Install]
    WantedBy=multi-user.target

Enable and start the service:

    sudo systemctl enable amp-server
    sudo systemctl start amp-server

You can view the log using this command:

    journalctl -u amp-server -f

Asking The Server Questions From A Script
=========================================

Scripts on the same machine can ask the server what it is doing, the same way
they would use `asterisk -rx` with app_rpt. Copy `amp-server-rx` to `/usr/bin`
next to the server and run:

    amp-server-rx "rpt show variables 672731"
    amp-server-rx "rpt stats 672731"

(use your own node number). `rpt show variables` prints `RPT_RXKEYED` (1 while
any connection is transmitting to the server), `RPT_TXKEYED` (1 while the server
is sending audio to any connection), `RPT_NUMLINKS`, `RPT_LINKS` (ex: 
`2,T1234,T5678`), `RPT_NUMALINKS`, `RPT_ALINKS` (ex: `2,1234TK,5678TU`, K = keyed, 
U = unkeyed), `RPT_ETXKEYED` and `RPT_AUTOPATCHUP` (these two are always 0). 
`rpt stats` prints the key-ups, TX time, kerchunks, time outs, commands run 
and the connected nodes. Example:

    if amp-server-rx "rpt show variables 672731" | grep -q "RPT_RXKEYED=1"; then
        echo "someone is talking"
    fi

The command talks to a Unix socket, `/run/amp-server/control.sock` by default.
That directory only exists when the server runs as a service with the
`RuntimeDirectory` line above. If you run the server by hand, give it a place 
to put the socket: `amp-server --controlsocket /tmp/amp.sock` and 
`amp-server-rx -s /tmp/amp.sock "rpt stats 672731"`. The environment variable 
`AMP_CONTROL_SOCKET` does the same for both, and `OFF` turns the socket off. 
Only the server's user, its group and root can use it unless you set
`AMP_CONTROL_SOCKET_MODE=666`.

The statistics that the server reports to the AllStarLink stats server (total 
key-ups, TX time, kerchunks, time outs, commands run, whether anyone is 
transmitting) are the same numbers. Each connection is counted separately, so 
two connections that talk for 10 seconds at once count as 20 seconds. The full
report goes out every 180 seconds, or every `aslStatIntervalSec` seconds if
that is in the configuration file.

Streaming To Icecast
====================

The server can stream what it hears (everyone who is talking, mixed) to one or
more Icecast servers as MP3. Each stream has its own settings, so you can send 
a low quality feed to Broadcastify and a high quality one to your own Icecast 
server at the same time. A stream is configured with settings in the configuration 
file (`~/amp-server.json`) whose names start with `icecast1`, `icecast2`, ... 
up to `icecast8`. A stream is on when it has a host:

    "icecast1Host": "icecast.example.com",
    "icecast1Port": "8000",
    "icecast1Mount": "/node.mp3",
    "icecast1User": "source",
    "icecast1Password": "changeme",
    "icecast1Channels": "2",
    "icecast1Bitrate": "128",
    "icecast1Name": "My node",

    "icecast2Host": "audio1.broadcastify.com",
    "icecast2Port": "80",
    "icecast2Mount": "/yourmount",
    "icecast2Password": "changeme",
    "icecast2Rate": "8000",
    "icecast2Channels": "1",
    "icecast2Bitrate": "16"

(The second one is what Broadcastify asks for: 8 kHz mono MP3 at 16 kbps. Use the
server, port, mount and password from your Broadcastify feed page.) The other
settings are `Rate` (48000, the default, 16000 or 8000), `Channels` (1, the 
default, or 2), `Bitrate` (kbps, default 64), `Protocol` (`HTTP` by default, or 
`XAUDIOCAST` or `ICY`), `Tls` (`ON` for https), `Description`, `Genre`, `Url` and 
`Public` (`ON`/`OFF`).

In stereo the first caller is in the centre, the second is 100% left, the third 
100% right, the fourth 50% left, the fifth 50% right, then 33% left and right,
and so on: the more callers, the closer to the centre. A limiter at -0.1 dBFS 
keeps the sum from clipping. The server keeps each stream connected: if the 
Icecast server is down or drops the stream it is retried quietly until it comes 
back. These settings are read when the server starts, so restart it after 
changing them (the Configuration page keeps them when it saves). Building the
server needs `libmp3lame-dev` and `libshout3-dev`; without them the server still 
builds, with streaming left out.

Archiving What Callers Send To The Parrot
=========================================

The server's parrot (DTMF *76) can keep the audio that callers send to it (not what the
parrot plays back). Put `"parrotArchive": "ON"` in the configuration file. A WAV file is
made for each transmission, in the sampling rate of the caller's CODEC (8000, 16000 or 
48000 Hz), in the folder `"parrotArchiveDir"` (default `/var/lib/amp-server/archive`; make
sure that the user the server runs as can write there, or pick another folder). The files are
named `YYYY-MM-DD-HH-MM-SS-NODE.wav` (local time), where NODE is the caller's node number, 
or the call sign if the caller is an app. It is off unless you turn it on. Nothing 
deletes the files: they take about 60 MB an hour of talking at 8 kHz, 115 MB at 16 kHz 
and 350 MB at 48 kHz. These are read when the server starts.

Changing What The Parrot Says
=============================

The server's parrot (DTMF *76) says something about a caller's recording and then
plays it back. What it says can be changed with a JSON file: the words, the order, 
lists of phrases that it picks from at random, and where the recording is played.
Put the name of the file in the configuration file as `"parrotSummaryFile"`. It is read 
again whenever it is saved. The format is described in the asl-parrot project's 
[docs/parrot-summary.md](https://github.com/borris84/asl-parrot/blob/codec-64bit/docs/parrot-summary.md)
(with an example in `etc/parrot-summary.example.json`). `"parrotSpeakDelayMs"` (default
500) is how long the parrot waits after it starts transmitting before it speaks, for 
radios that need a moment to key up. These are read when the server starts.

Setup/Configuration (Linux)
===========================

Press "Configuration" at the top of the screen to get to the configuration tab
that looks like this:

![Amp2](amp-server-config.jpg)

This configuration should be very consistent with that used on the ASL system. Fill 
in your node number, password, and IAX port number. All other defaults should be enough to get you started.

### Node Or App Login

**Connect As** chooses how the server is known on the AllStarLink network:

- **A node** (the usual way): your node number and its password, as on an ASL system. The
  node is registered with AllStarLink, so other nodes can call it, and it can call them.
- **An app**: your allstarlink.org call sign and password, as the AllStarLink apps
  (RepeaterPhone, DVSwitch Mobile) use. No node number is needed, but the server isn't
  registered, so nobody can call it: it only connects to other nodes. Each call gets a
  one-time token from AllStarLink (ASL App Authentication, ASL002); the node you call 
  checks it and sees you by your call sign. The node must accept app connections.

The password isn't shown on the page once it is saved (the field says so): leave the field
empty to keep it, or type a new one. A wrong password, or an account whose call sign
AllStarLink hasn't validated, is said in the log and on the main page ("AllStarLink login
failed"). As an app, private nodes and explicit `radio@` targets are still called as
before; nodes by number go as the app. The server's commands (`amp-server-rx "rpt cmd
<node> ..."`) take the call sign in place of the node number.

### Audio/Signal Configuration

If you are planning to connect a radio/microphone/speaker to your Ampersand server you will need
to set a few things on the configuration tab:

* The "Audio Device" setting selects the hardware interface used for audio input/output. This will usually
be a CM10x device connected to a USB port. The setting will default to the first CM10x device found. If you 
have more than one USB audio device you should pay close attention to the USB port number (something like "1.4.2") 
to disambiguate devices.
* The "Carrier Detect Device" controls the hardware interface used to detect an incoming signal. This will be
either (a) your radio's carrier detect signal (b) your microphone PTT button on a radio-less station. The most
typical configuration uses the CM10x Volume Down signal. This mode is enabled by selecting your USB audio device
in the "Carrier Detect Device" menu and selecting "Volume Down" option in the "Carrier Detect Signal" menu. Some 
systems make use of the signaling interface of a serial port to capture the carrier detect signal. In this case
select your serial port in the "Carrier Detect Device" menu and select the appropriate signal (either CTS or DCD)
in the "Carrier Detect Signal" menu.
* The "PTT Device" controls the hardware interface used to key a radio. The most typical configuration uses the 
CM10x GPIO3 signal for this purpose. This mode is enabled by selecting your USB audio device
in the "PTT Device" menu and selecting the "GPIO3" option in the "PTT Signal" menu. Some 
systems make use of the signaling interface of a serial port to generate the PTT signal. In this case
select your serial port in the "PTT Device" menu and select the appropriate signal (either RTS or DTR)
in the "PTT Signal" menu.

### Audio Level Configuration

The audio levels will be the next thing to configure. Your audio level will be displayed in 
the system log any time you key your microphone (regardless of whether you are connected to 
any other nodes). The levels will be displayed like this:

![Amp3](amp-3.jpg)

The audio level that you are transmitting into the ASL network is controlled using the 
"Receive Mixer" level on the configuration tab. This is a bit confusing since
the "Receive" in this context is from the perspective of the radio interface hardware.

![Amp3](amp-4.jpg)

## CODEC Priority

The CODECs the node offers, and the order it prefers them in, are under **CODEC Priority** in
Advanced Settings on the configuration page. Each CODEC has a check box and **Move up** /
**Move down** buttons (the list works with a keyboard and a screen reader: focus stays on the
button you press, and each change is announced). Press **Save** at the bottom of the page.

The default is Opus first: `opus,slin16,slin8,g726,ulaw`. 48K linear is only offered if you
turn it on, and goes where you put it.

G.726 is directly under 8K linear, ahead of mu-law, because there are still many HamVoIP nodes that
prefer G.726. With mu-law ahead of it, they can skip over mu-law and not negotiate a CODEC at all, so
the call fails. Settings that were saved by an earlier version keep their order, which had mu-law first: if you
have trouble with HamVoIP nodes, move G.726 up above mu-law and press **Save**.

* **Opus** (48 kHz, up to 20 kHz audio): the best choice with nodes that have it. If the
other node doesn't, the call uses the next one you offer. Holds up well when packets are lost.
* **48K Linear**: uncompressed 48 kHz (~800 kbps each way per call), only with other
Ampersand nodes.
* **G.722** (16 kHz): wideband, with little bandwidth.
* **16K Linear**, **8K Linear**, **mu-law**, **G.726**: always offered, since nearly every 
node has them. Their order can be changed.

When a node calls in, its own preference comes first; your order decides when it has none
that you offer. When your node calls out, it asks for the first CODEC in your list.

In the configuration file it is the `codecPriority` setting: the names, most preferred
first, separated by commas:

    "codecPriority": "opus,g722,slin16,slin8,g726,ulaw"

The names are `opus`, `slin48`, `g722`, `slin16`, `slin8`, `ulaw` and `g726`. Opus, 48K 
linear and G.722 are off if they aren't in the list; the others are always offered (any 
that you leave out go at the end). A file from before this setting keeps what its 
`codecG722` and `codecSlin48` switches turned on, with Opus first; those switches, and
`codecOpus`, aren't used any more.

### Opus Encoding (CPU)

Each Opus call has its own encoder, and on a small computer it is the CPU that a call costs
the most. Two settings in `/etc/amp-server.env` (create it if there isn't one, then
`sudo systemctl restart amp-server`) change it for every Opus call:

    AMP_OPUS_COMPLEXITY=5
    AMP_OPUS_BITRATE=64

`AMP_OPUS_COMPLEXITY` is 0 (fastest) to 10 (best); the default is 9, which is what libopus
picks on its own. 5 is hard to tell apart for voice and saves some CPU (in a test with 30
Opus callers all talking, a hub's main loop went from 32% busy at 9 to 27% at 5 and 23% at 2).
`AMP_OPUS_BITRATE` is in bps or kbps (64 means 64000), 6 to 510 kbps; the default is 64 kbps.
The log says which are in use when amp-server starts ("Opus encoding: complexity 9, 64000 bps").

## Favorites Configuration

A user-defined list of frequently-called nodes can be configured. Green buttons will appear 
across the top of the home screen.

![Favorites 2](fav2.jpg)

This list is entered on the Configuration Tab. 

![Favorites 1](fav1.jpg)

The list should be comma-separated with a colon between the node number and text description.
For example:

    2002:ASL Parrot,55553:ASL Parrot,672731:AMP Hub,27339:East Cost Reflector,51018:W6EK SFARC

Be sure to press "Save" at the bottom of the screen after making a configuration change.

When an explicit connection URI is being used instead of a node number (explained below), the 
node number will contain colons and commas. To eliminate parsing ambiguity the URI should be 
enclosed in double-quotes. For example:

    2002:ASL Parrot,"iax:radio@192.168.8.143:4568/672732,none":Local

This will look like this on the home screen:

![Favorites 3](cfg2.jpg)

Audio Level Hints
=================

Setting audio levels can be tricky because of the many variables involved. There
are two things that need to be adjusted.

**The audio that you send to the AllStar network** which comes from either (a) your 
radio receiver or (b) your microphone on a radio-less node. This level is displayed
on the "USB RX" line of the level meter on the Home tab. It is important to adjust 
your node to avoid clipping of this audio. A good target is around -6dBFS peak.

**The audio that you receive from the AllStar network** which is sent to either (a)
your radio transmitter or (b) your speaker on a radio-less node. This level is 
displayed on the "USB TX" line of the level meter on the Home tab. It is important
to adjust your system to avoid excessive deviation on a transmitter. 

Use the 55553 parrot to test audio and get feedback on your level. Good receive audio
should peak around -6dB. 

What your receiver or microphone hears is never sent on over -2 dBFS: a limiter with a look-ahead of 1 ms 
turns down what is louder. It is a protection, always on, and has no setting. The level meter shows 
the audio before it. It can't repair audio that was already clipped by the sound card, so the advice above still holds.

> [!NOTE]
> The terminology can be counter-intuitive to users of radio-less nodes
since they typically think of the audio that comes from their microphone as "transmit" 
audio. Keep in mind that the terms are defined from the perspective of a radio-connected
system. When you key the microphone on a radio-less node the level being displayed
is what is being **received** from the microphone connection.

Network Debugging Hints
=======================

* Pay close attention to the UDP port number you are using. Each ASL Node 
number is associated with an ASL Server. Each ASL Server is assigned a 
UDP port for IAX traffic. Sometimes people get confused about this when they
start running multiple nodes.
* Just because your node can call out doesn't mean that you can accept 
calls. The firewall/NAT adjustments described above aren't required to 
make outgoing calls - only to receive incoming ones.
* A valid ASL registration is required for some nodes to accept your call.
*ASL parrots often do not require registration* so if you find that your
call is accepted by a parrot but not by other nodes it is likely that your 
registration is invalid. Check your password.
* The ASL registration process takes some time to propagate. When your node
first starts up your calls may not be accepted. Wait about 10 minutes and try again.
* Test using parrot 55553 **before asking for network help**. This parrot will provide 
information about whether (a) your node is registered and (b) whether your 
node is reachable from the outside.

# Setup of SA818-Based Hotspot (SHARI and Derivatives) 

I know these devices have a mixed reputation (depending on supplier) so I'm 
not necessarily advocating/recommending any particular unit. Ampersand has 
been tested with a few SHARI variants and it seems to work fine. 

My SA818 reports this version string:

    +VERSION :SA818S_V1.2

Given the wide use of these devices Ampersand provides a basic configuration
capability. This avoids the need to install other SA818/SHARI configuration tools.
The configuration tab contains these settings:

![SA818](sa818-config.jpg)

Some notes:
* SHARI/SHARI-variants make **two** connections to your computer and both must 
be configured properly for the device to work:
  - SHARIs contain a CM1xx USB interface that enables audio to pass between 
the radio module and your computer. This is configured using the "Audio Device"
menu the configuration tab. The CM1xx chip also provides some I/O 
lines that can be used to receive the COS signal from your radio and to send
the PTT signal to your radio. These signals are configured using the "Carrier From" and 
"PTT To" options on the configuration tab.
  - SHARIs also contain a SA818 module that is programmed using a serial 
interface. Some SHARI vendors implement this interface using a USB port while others
implement it using GPIO pins. This serial interface is selected using the "Command Port" 
menu on the configuration tab.
* At the moment any configuration errors will be displayed on the console log. I 
will improve this in a future release.
* Many of the SHARI-type devices contain a CM1xx chip, so all of the audio setup 
described above still applies. Please test/adjust carefully to ensure good audio
on the AllStar network.
* The Command Port setting is the serial device that is used to communicate with the
SA818. Ampersand identifies this port by it's physical address (i.e. USB bus/port
numbers) to avoid some of the problems associated with multiple serial ports on the
same machine.
* I don't have any advice on setting the squelch level. 4 seems to work well in all
of my testing.
* The "Volume" setting controls the receive audio level (i.e audio out of the radio 
module and into the AllStar network). I don't have any advice on setting this level,
but 8 (highest) has worked fine in my tests. Please note that there is some coordination
required between this setting and the "Receive Mixer" setting earlier on the configuration
screen.

Discarding HID Input (Linux)
============================

(Please see [this article for more detail](https://www.florian-wolters.de/posts/discard-hid-input-from-cm108-device/))

There's an interesting problem that shows up on my computer when using
CM1XX-based radio interfaces. Per convention, most interface vendors
have connected the carrier detect (COS) signal to the **Volume Down**
pin on the CM108 chip. This is nice since it allows application software
to read the COS signal status without any additional hardware, but it can create
strange behaviors if your desktop environment thinks that you want to turn 
the audio volume down every time a carrier is detected. This behavior 
depends on your desktop configuration, but I've had this problem on Windows
and Linux.

Linux provides a way to work around this. It turns out the CM1XX volume
down pin is mapped to a keypress event to achieve the volume function.
This can be undone.

Create a custom udev hwdb rule file called /etc/udev/hwdb.d/50-cm108.hwdb.

Put this into the file, substituting the **correct** USB vendor ID/product ID:

    # Ignore HID input events from CM108 GPIOs. NOTE: Exactly one space
    # before the "KEYBOARD_KEY ..." line.
    evdev:input:b*v0D8Cp0012*
     KEYBOARD_KEY_c00ea=reserved

The "v0D8Cp0012" above refers the vendor ID/product ID of a common C-Media
USB audio interface, but **it's possible that your device will have a different
product ID**. Please use the lsusb command to validate the IDs being presented
by your hardware.

And then reload the hwdb:

    sudo systemd-hwdb update
    sudo udevadm trigger

Another Possible Solution to the "Volume Down" Problem (Linux)
==============================================================

Linux installations that include the Pulse Audio system 
may introduce a different variant of the CM1xx Volume Down 
problem. Pulse Audio often appears on systems that install a Window 
Manager (ex: KDE) since it improves the end-user experience.

I'm not a Pulse Audio expert, but it appears that:
* The Master Volume setting on the desktop is controlled by 
the volume up/down controls on the keyboard and possibly by 
the buttons on other CM1xx devices that are connected.
* When the Pulse Audio Master Volume is reduced, it also reduces
the volume on other sound devices that are under Pulse Audio control.

_(NOTE: If anyone understands this mechanism better, please reach out.)_

It's the second point above that causes the big problem. Every 
time the COS signal is asserted, the output volume on the audio 
interface is reduced. This is a frustrating problem. 

This can be resolved by telling Pulse Audio to ignore all CM1xx devices
connected to the system. There is a command-line way to force Pulse Audio to 
release all CM1xxx interfaces:

    # Make sure you have the pactl utility installed:
    sudo apt install pulseaudio-utils
    # Set profile to off for each C-Media sound card
    pactl list cards short | awk '$2 ~ /C-Media/' | awk '{print $1}' | xargs -I {} pactl set-card-profile {} off

This can also be done using to Pulse Audio control program (pavucontrol):

* Start the pavucontrol tool, which should open a sound control screen. (Note, you may need
to install this using sudo apt install pavucontrol.)
* Go to the Configuration tab.
* Find your USB audio device.
* Select the "Off" profile on the drop-down menu.

# Checking The Node

When the node isn't registered or can't be called, this looks for the reason (as ASL3's `asl-node-auth-check`):

    sudo amp-server --check

Or press **Check This Node** on the configuration page (it looks at what is saved).

It changes nothing, and takes some seconds. Each line is OK, Info, WARNING or ERROR, with what to do about it below. It looks at:

* **The settings**: the node number and password, the sound card, carrier detect and PTT devices that aren't plugged in, and
  mistakes in the configuration file, in `/etc/amp-server.env` and in the JSON files that it names.
* **This computer**: whether amp-server runs (and is the installed version), whether it has the IAX port or another program
  took it, the address that others see, over the web and over UDP (two different ones mean a shared address, CGNAT), and the clock.
* **The node**: whether it is registered and what the registration server said, where other nodes find it (DNS), 
  whether somebody else registers the same number, and whether other nodes can call it. For that AllStarLink's
  test server (nodeprobe.allstarlink.org) sends it a few packets.

The other options: `--node <node>` for only one node, `--json` for programs (the format is that of ASL's tool), and `--config <file>` for
another file. The exit status is 0 (no errors; there can be warnings), 1 (errors) or 2 (it couldn't be done).

`amp-server-rx "rpt show registrations"` shows only the registration.

# Audio Delay (Jitter Buffer)

The audio that comes in is held for a moment, so that packets that are late still get here in 
time to be played. How long follows what each connection needs: about 40 to 60 ms on a good one,
up to 200 ms on a bad one. It was always 200 ms before.
The settings are in `/etc/amp-server.env` (create it if there isn't one, then restart amp-server):

    AMP_JITTER_MIN_MS=40        # the default; 20 to 500
    AMP_JITTER_MAX_MS=200       # the default

- It is set at the start of each transmission, from how late the packets were before. The first
  transmission of a call starts at 100 ms, because nothing is known yet.
- When packets keep coming too late in the middle of a transmission, the delay goes up at once.
- If you hear short dropouts on a bad connection, raise the minimum. The same number for both is
  a fixed delay: `200` and `200` is how it was.
- The log says what it is: "Start TS ..., delay 40 ms".

# Audio Delay (Sound Card)

The delay between the radio and the rest of amp-server is kept short in two ways:

- The audio is processed right after each block (20 ms) comes from the sound card. Before, it 
  waited for up to 20 ms.
- The sound card is kept playing (silence, when there is nothing else), because it takes about
  30 ms to start. New audio is put 25 ms behind what is being played.

The settings, in `/etc/amp-server.env`:

    AMP_PLAY_DELAY_MS=25        # the default; 10 to 100, or 0: started for each transmission
    AMP_TICK_ALIGN=ON           # the default; OFF: not lined up with the sound card
    AMP_LOOP_STATS=ON           # off by default: logs every 10 s how busy the program is

- Less than 25 is a shorter delay, but if the computer is busy for a moment, there is a click. 
  On a Raspberry Pi with a C-Media sound card, 20 was enough with nothing linked, but not 
  when it had to encode for a linked node too.
- The log says when that happens: "The sound card ran out of audio". If you see it often, use a 
  higher number.

# Sidetone

With the sidetone on, you hear your own audio while you transmit (and a repeater repeats it). **Sidetone**, in the 
Advanced Settings of the configuration page, has two ways of doing it:

- **Enabled**: the program plays what it hears. It goes through noise reduction and audio processing, and is 
  heard some time later. Its level is **Sidetone Gain (dB)**.
- **Enabled (Hardware)**: the sound card plays its microphone input itself. The program only turns that on when carrier 
  detect (COS) is active, and off when it ends. There is no delay, and it is the audio as it comes in: noise 
  reduction, audio processing, the limiter and the trims don't change it, and DTMF digits are heard. Its level is
  **Hardware Sidetone Gain**.

The hang time, the courtesy tones and PTT are the same with both. The hardware sidetone needs a sound card with a 
"Mic Playback Switch", which the usual C-Media ones have. If yours can't do it there is no gain to choose, and the log says 
"no hardware sidetone". While it is on, amp-server sets that switch: don't use alsamixer for it.

# Squelch Tail Trim

If your receiver lets a burst of noise through when a signal goes away, **Squelch Tail Trim
(ms)** on the configuration page cuts it off. The received audio is delayed by that much,
and what is still held when carrier detect (COS) ends is thrown away. So the other stations
hear you that much later, and don't hear the tail. It goes in steps of 20 ms, and 0 is off. 
Start with 100 to 300 and use the shortest that works: if the ends of words are missing, 
it's too long. (It was called Receive Audio Delay before, and is `rxDelay` in the
settings file.) This is only for your own receiver, not for the nodes that are linked.

# Start Trim

If the push-to-talk switch of your microphone (or your receiver) makes a click at the start of 
each transmission, **Start Trim (ms)** on the configuration page silences it: everything until 
that long after carrier detect (COS) starts. Unlike the squelch tail trim it doesn't delay
anything, and it is exact to the millisecond. 0 is off. Start with 10 and go up until the click 
is gone; if the start of your first word is missing, it's too long. The two can be used together.

# Noise Reduction

**Receive Noise Reduction (RNNoise)** on the configuration page takes background noise out of
what your receiver (or microphone) hears. It is off until you check it. It is made for voices: speech and
steady tones come through, but music and data may not. DTMF still works, and 
the level meters show the audio as it was received. It adds 10 ms of delay. If there is only hiss and
nobody talks it takes longer to work, and it does less. On a Raspberry
Pi Zero 2 W it takes about 15% of one of the four cores while you are receiving.

# Audio Processing

The **Audio Processing** section of the configuration page has an equalizer, dynamics and filters. They work
like those of USBRadioPlus (from rpt_advanced), and the settings have the same names in the configuration 
file. Everything is off until you turn it on. There are two chains, each with its own settings:

* **Receive**: what this node hears from your radio, before it is sent to other nodes.
* **Transmit**: what you hear from other nodes. The speech and the tones that this node makes are not changed. Your own
audio is, when the sidetone is on, and so is a sound file that is played.

Each chain opens to show its parts: 

* **Band-Pass Filter**: takes out what is below and above the voice.
* **Equalizer**: bass, middle and treble.
* **Expander**: makes the noise between words quieter.
* **AGC**: brings quiet and loud stations to the same loudness, slowly. It holds its gain in pauses.
* **De-esser**: softens sharp S sounds.
* **Compressor** and **Band Limiter**: make loud parts quieter, in one band or in three.
* **Peak Limiter**: nothing gets over its ceiling. It looks ahead, which adds a few milliseconds of delay (5 at first).

The numbered ones can be put in another order with **Move earlier** and **Move later**. **Measurements** shows what each 
of them does while there is audio.

**Apply Audio Settings** saves this section only, and you hear the change within a second or two without a break in 
the audio. (Enter in one of its fields does the same.) **Save** at the end of the page saves it too.

## Presets

Choose a **Preset** and use **Load Preset** to start from a set of settings. That doesn't turn the chain on, and nothing 
changes until you apply it. **Save Preset** keeps the settings that you have now under a name of your own, for both chains. 
Under **Your presets** you can delete them, export them to a file, and import a file from another computer.

The limiter for received audio, at -2 dBFS, is still the last thing before other nodes and can't be turned off.

## Radios With Flat Audio (Emphasis, PL)

The **Radio** part is for a radio that is connected to flat audio, straight from the discriminator and to the modulator
(often called the 9600 baud output and input). These settings work by themselves, also when both chains are off.

* **De-Emphasis**: for flat received audio, which sounds thin and hissy without it.
* **PL Filter**: takes the PL (CTCSS) tone out of what is received, with a high-pass filter for all tones or with a narrow notch 
at the tone that you choose. The notch leaves more of the bass.
* **Pre-Emphasis**: for a flat transmitter input. It is on everything that is sent, speech and tones too, with a 
limiter after it. **Cut Above** keeps the high frequencies that it makes louder within the channel.

Leave the emphasis off with a speaker output or a microphone input. An SA818 has its own setting for pre- and 
de-emphasis: use that or these, not both.

# DTMF

Digits that your radio or microphone sends are commands for your own node, and always start 
with `*`:

| DTMF     | Function                        |
|----------|---------------------------------|
| *1nnnnn  | Disconnects a node              |
| *2nnnnn  | Connects to a node in monitor mode |
| *3nnnnn  | Connects to a node (transceive) |
| *4nnnnn  | Command mode: the digits after it go to node nnnnn, which must be connected, until `#` |
| *71, *806 | Disconnects everything except the permanent links |
| *811nnnnn | Removes a permanent link, and disconnects the node |
| *812nnnnn | Makes a permanent link in monitor mode |
| *813nnnnn | Makes a permanent link (transceive) |
| *76      | Your own node's parrot: it plays back what you send, and says how loud it was if [speech](#speech) is on. `#` or `*76` ends it |

The parrot says the peak and the average of what you sent, and how loud that is by the average (of the 
loudest second, in dBFS), which follows how loud a voice sounds:

| Average          | The parrot says                 |
|------------------|---------------------------------|
| -16 and up       | Level is way, way too high      |
| -19 to -17       | Level is critically high        |
| -22 to -20       | Level is high                   |
| -30 to -23       | Level is good                   |
| -39 to -31       | Level is low                    |
| -59 to -40       | Level is very low               |
| under -59        | Sorry, I didn't hear anything (nothing is played back) |

A command is carried out with its last digit when it can't be anything else. For that the program has
AllStarLink's list of nodes, which it downloads after it starts and then once a day, and keeps in 
`/var/lib/amp-server/astdb.txt` (`AMP_ASTDB_FILE`). `AMP_ASTDB_URL=OFF` turns that off. A number that isn't in the list, ex: 
a private node, is dialed about 3 seconds after the last digit, or right away with `#` after it.

A permanent link is dialed again whenever it drops, and after a restart. `*811`, `*812` and `*813` do the same as 
the permanent links on the web page, with the numbers that AllStarLink 3 uses. Only your own radio or microphone can use them, not the 
nodes that are connected to yours. If speech is on, it says what was done.

In place of nnnnn, `0` is the last node that you connected to, disconnected or used `*4` with, as in 
AllStarLink: `*40` is command mode for it, `*10` disconnects it and `*30` connects to it again.

In command mode every digit goes to that node as you press it, over as many transmissions as you
like, `*` too. `#` ends it, and it also ends when the node disconnects. A high tone says that it has 
started, a low one that it is over, and a longer, lower one that the node isn't connected. For example, on
the parrot: `*40`, then 4 for its test tone, 4 to stop it, and `#`. 

**Stop Sending After DTMF** on the configuration page (on by default; `dtmfMute` in the settings 
file) keeps commands off the network: as soon as a digit is heard, nothing more of that 
transmission is sent, neither tones nor voice, until you key again. The other stations hear at 
most the start of the first tone. 

**Send DTMF** on the main page sends any number of digits at once: type them and press Enter.
**Send to** chooses who gets them: the node that is connected (or this node if there is none), 
this node, or one of the nodes by number. The DTMF buttons go to the same place. For example, on 
the parrot (55553), 4 is a 1 kHz tone and 6 a real time echo. Digits for other nodes go as 
data, as AllStarLink's own software sends them, not as sound.

# Speech

With **Speech On The Radio** checked on the configuration page, your radio says which nodes 
connect and disconnect, when a connection fails, and when command mode starts and ends (in place 
of its tones). It is off until you check it. It is only for your radio: the nodes that you are
connected to don't hear it, except that a node that gives yours a DTMF command is told what came 
of it. **Announce Connections** can limit it to what follows a DTMF command. EchoLink stations and 
permanent links that can't be reached aren't announced.

- **Announce Connections**: "Those, and all nodes behind them" also announces the nodes that come and go farther out, 
  and where: "Node 5 2 3 7 9 0 connected to node 5 0 6 3 1 1". AllStarLink nodes tell each other that, and an amp-hub does 
  if `AMP_LINK_TELEMETRY=ON` is set there. Where nobody says it, you hear which of your own links the node is 
  behind: "Node 5 2 3 7 9 0 connected behind node 5 0 6 3 1 7". What a node already has behind it when it connects isn't 
  announced, a node that leaves is announced after about 10 seconds, and more than three at once are only 
  counted. On a busy network that is a lot of talk. When a node connects to yours or disconnects, those that still wait 
  to be said are dropped.
- **Say Nodes By** is the node number, the call sign, or both. The call sign comes from the 
  AllStarLink node list; a node that isn't in it is said by its number.
- **Read Text Messages** reads what connected nodes send to yours or to everyone (`rpt sendtext` 
  and `rpt sendall` on AllStarLink), and EchoLink chat. It is off until you check it, because your
  radio then transmits whatever anyone who is connected writes. Up to 300 characters of a message
  are read, and no more than three wait at a time.
- **Lower Speech While Someone Talks**: speech never interrupts the conversation. It is played over
  it, this much quieter (9 dB unless you change it, 0 for no difference).
- **Wait Until Nobody Is Transmitting** holds speech until your receiver and the network have been
  quiet for a second. Up to ten things wait; after that the oldest is left out. If someone 
  starts talking once the speech has started, it goes on at the lower volume.

There are four engines, all of them small:

- **eSpeak NG**, with a British accent unless you choose another one.
- **TGSpeechBox**, a formant synthesizer in the style of DECtalk and Eloquence.
- **Kanti Tiny**, a small neural voice that sounds more like a person. It has one American voice, and speaks only 
  English. Less common words and names can come out wrong; write them the way they sound if that matters. Its speed starts at 
  210 words a minute. It is slower than the others, so on a small computer it starts to speak while the rest is still being 
  made. If the computer couldn't keep up, it starts later, so that nothing is missing in the middle.
- **DECtalk**, if you installed it. It has no open licence, so it isn't part of amp-server: the 
  installer builds it on your computer if you ask for it. It starts at 300 words a minute and a
  pitch of 35 when you choose it. To add it later:

        curl -fsSL https://borris84.github.io/ampersand/install.sh | sudo bash -s -- --install amp-server --with-dectalk

If you choose DECtalk before it is installed, the configuration page shows this command, and the radio's 
announcements use eSpeak NG until DECtalk is there. **Listen** only says that it isn't installed.

With DECtalk there is one more field, **DECtalk Initialization String**, for a voice of your own:
`[:np][:dv ap 90 pr 180 hs 110]` is Perfect Paul with an average pitch of 90 Hz, a pitch range of 180 and a 
larger head. It is used before everything that DECtalk says, after the voice, speed and pitch of the page, so what 
is in it wins. Only commands for the voice can be used: `:np` and the other voices, `:name`, `:dv`, `:rate`, `:pitch`, `:gender`,
`:comma`, `:period`, `:punct` and `:volume` (which makes no difference: use **Volume** on the page). **Listen** tells you if 
there is another one; on the radio it is left out.

**Listen** plays a text in your browser with the engine, voice, speed, pitch and volume that are on 
the page, without transmitting or saving anything. The volume is the same for all engines at 0 dB.

# Courtesy Tones

A courtesy tone plays on your radio (or speaker) when a transmission ends. They are off
until you check **Courtesy Tones** on the configuration page. There are four:

- **Tone After You Key (Stations Linked):** your own carrier detect (COS, or the PTT button
  of a microphone) went away, and at least one node, app or EchoLink station is linked.
- **Tone After A Linked Station Keys:** a linked station stopped talking.
- **Tone After You Key (Nothing Linked):** as the first one, but nobody is there to hear you.
- **Tone After You Key (Monitor Mode):** as the first one, but you only monitor what is linked, so
  nobody hears you. If at least one linked station does hear you, the first one plays.

Each is (frequency,milliseconds,level), with up to four frequencies that play together:
`(500,400,50,2048)` is 500 and 400 Hz for 50 ms. The level is that of each frequency (32767
is full scale; they are turned down together if they would clip). A frequency of 0 is a
pause. Several in a row make a melody: `(440,100,2048)(660,100,2048)`. The default is `(440,0,100,2048)`, and
`(660,0,100,2048)(440,0,100,2048)` (high, then low) for monitor mode. An empty one is silent. **Courtesy Delay** is the wait before the tone.
It isn't used after a linked station that says that it unkeyed, as nearly all of them do: that tone plays right away.
The tone after you key always plays, also when a linked station is talking: you hear it over them. Theirs follows when they 
stop, unless they stop at about the same time as you: then there is only yours.
There is no tone after speech, the parrot or a recording, only after somebody has talked. With a
radio, all but the second key your transmitter for the tone.

# EchoLink

EchoLink stations can connect to your node, and everybody hears everybody. They connect
to your EchoLink call sign (or its EchoLink number), not to an AllStarLink node number.
Set it up in the **EchoLink** section of the configuration page:

- **EchoLink:** On. Turning it on or off takes a restart of the server; the other
  settings take effect when you save.
- **EchoLink Call Sign** and **EchoLink Password:** the ones EchoLink validated for you
  (a link node is your call sign with -L, a repeater -R).
- **Location:** shown in the EchoLink directory, with how many stations are connected.
- **Information:** what stations are shown when they connect (with who else is
  connected).
- **Most Stations At Once:** 1 to 15.
- **Internal Node Number:** leave it at 1999. Inside the server, EchoLink stations are on
  a private node of their own, which is always linked to yours: EchoLink station → private
  node 1999 → your node. EchoLink itself knows nothing about it. It is there so that
  EchoLink stations have allow/deny lists and statistics of their own (you see the number
  in those commands). Change it only if you use 1999 for something else.

Your router needs UDP ports 5198 and 5199 forwarded to the server (and TCP 5200 out,
which routers allow anyway). EchoLink's ports are fixed, so only one EchoLink station
can be on an internet address.

- **Who gets in:** stations that are in the EchoLink directory at the address they
  connect from, while there is room. EchoLink has allow/deny lists of its own, kept
  apart from your node's: to keep a station out, put its node number (3 and its
  EchoLink number in 6 digits: EchoLink 12345 is 3012345) or its call sign on EchoLink's
  node's denylist: `amp-server-rx "database put denylist/1999 3012345 reason"` (1999 being
  EchoLink's node). Your node's lists (`database put denylist/<your node> ...`) are for
  AllStar callers. The files are /var/lib/amp-server/echolink-lists.json and
  /var/lib/amp-server/lists.json (`AMP_ECHOLINK_LISTS_FILE`, `AMP_LISTS_FILE`). A
  station or caller that is already connected is dropped within a second when its
  lists stop letting it in.
- **Connecting out:** `*3` and a station's node number from the radio (`*33012345`),
  or `amp-server-rx "echolink connect 12345"`.
- **What's going on:** `amp-server-rx echolink` shows the directory login and who is
  connected; `echolink drop <call>` drops a station; `echolink chat <text>` sends text
  to the stations (what they type each other shows in the log).

# Links And AMI (allmon3, AllScan, Supermon)

The server can be controlled the way an app_rpt node is, from the command socket and from
the Asterisk Manager Interface (AMI), with app_rpt's `ilink` functions:

    amp-server-rx "rpt cmd 672731 ilink 3 2000"       # connect to 2000
    amp-server-rx "rpt cmd 672731 ilink 2 2000"       # monitor 2000
    amp-server-rx "rpt cmd 672731 ilink 1 2000"       # disconnect 2000
    amp-server-rx "rpt cmd 672731 ilink 13 2000"      # a permanent link to 2000
    amp-server-rx "rpt cmd 672731 ilink 11 2000"      # not permanent any more (and dropped)
    amp-server-rx "rpt cmd 672731 ilink 6 0"          # disconnect all but the permanent links

**Permanent links** are kept in `/var/lib/amp-server/links.json` (`AMP_LINKS_FILE`). They
are dialed when the server starts and again whenever they drop (after 5 seconds, then
less and less often, up to a minute apart). They can be made on the main page too, in
**Permanent Links**: type the node (or an explicit URI, see below), choose Transceive or
Monitor and press **Add Permanent Link**. The list shows each one and how it is doing
(connected, connecting, down); **Remove** takes it away and drops it. **Disconnect All**
on the main page leaves them, as `ilink 6` does. The file can be written by hand; it is
read again when it changes:

    {"links": [{"node": "2000", "mode": "T"},
               {"node": "1999", "mode": "R", "target": "iax:radio@192.0.2.5:4569/1999,NONE"}]}

**AMI** is the same as amp-hub's: allmon3, AllScan, Supermon and the like log in, see the
connections and who is keyed (`RptStatus` XStat and SawStat), and connect and disconnect
nodes (`Command`: `rpt cmd <node> ilink ...`). It is off unless there is a file of users.
Put the settings in `/etc/amp-server.env` (create it if it isn't there) and restart:

    AMP_AMI_USERS_FILE=/etc/amp-server/ami-users.json
    AMP_AMI_BIND=127.0.0.1:5038

and the users in that file:

    {"users": [
      {"username": "allmon", "secret": "a-long-random-secret", "permit": ["127.0.0.1"]},
      {"username": "viewer", "secret": "another-secret", "permit": ["192.168.1.0/24"], "write": false}
    ]}

`permit` is a list of addresses or networks (a user without it can connect from
anywhere); `"write": false` makes a user read-only (they can look, but not link). The
file is read when the server starts. AMI listens on 127.0.0.1 only unless
`AMP_AMI_BIND` says otherwise (ex: `0.0.0.0:5038` for a dashboard on another
computer; keep `permit` tight then). Port 5038 is Asterisk's: if Asterisk also runs on
this computer, give one of them another port. Protect the file, it has the secrets:

    sudo chown root:amp-server /etc/amp-server/ami-users.json
    sudo chmod 640 /etc/amp-server/ami-users.json

The node number in the commands is the one on the configuration page; when it is
changed there, AMI follows it.

# Using Explicit Connection URIs

Normally connections are initiated using a node number. DNS is used to convert an ASL node 
number into a IP address/port number combination. In some situations it is desirable to bypass
the usual DNS lookup and provide the target address explicitly. This can be accomplished using
an IAX URI syntax like this:

    iax:radio@192.168.8.143:4568/672732,none

The tokens of the URI are as follows:

    iax:username@ip_address:port/number,password

* iax: - This is a constant
* username - Per the ASL standard, use "radio" for public nodes or the username provided by the
node operator when connecting to a private node.
* ip_address - The IP address of the target node. IPv4 only at the moment.
* port - The IAX port number of the target node. Defaults to 4569.
* number - The ASL node number of the target node.
* password - Ignored when connecting to a public node or the password provided by the node operator
when connecting to a private node.

# Who Can Call In

Nodes that call amp-server have to be registered with AllStarLink: it checks each
caller (a public key, see below, or the address the node is registered at), the same as
amp-hub's `AMP_IAX_AUTHMODE=REQUIRED`. There is no setting to turn that off. Callers
that aren't registered log in with a user name and password from the authentication
file instead (see "Accepting Private Connections").

# Using Public Key Authentication

The current AllStarLink network uses source IP address validation to authenticate callers. This method provides
reasonable security since a secret password is needed to register the association between a node
number and its IP address. Unfortunately, 
this method also creates an unnecessary link between network addressing and authentication. The problem is exacerbated by a ~15 minute latency in the current ASL registration process. This latency is particularly inconvenient in two situations:
* When a node starts up after an extended down-time. The current ASL registration server "times out" registrations that aren't refreshed constantly. Authentication of new calls will
fail until the new node number/IP address association fully propagates.
* When a mobile node moves to a different location on the network. Authentication of new calls will
fail until the new node number/IP address association fully propagates.

Ampersand supports an alternate method of authentication that completely eliminates the dependency on IP addresses.
A public-key encryption method is used to authenticate inbound calls.

Ampersand uses Ed25519 key-pairs for authentication. Ed25519 is a highly secure, fast, and modern public-key digital signature scheme that is based on elliptic curve cryptography. Importantly,
the keys are reasonably short (64 characters) which makes setup easy. The Ed25519 cryptographic 
algorithms are well suited to compute/memory-constrained microcontroller implementations.

**NOTE: At the moment this mechanism is only useful for Ampersand-to-Ampersand calls.**

This authentication mechanism relies on a few extensions to the IAX2 protocol. These extensions
have been formally proposed to [IANA](https://www.iana.org/) and they are currently under review.
You can see [the current text of the proposal here](https://github.com/brucemack/rfc5456-update/blob/main/proposal-2.md).

The one-time setup is straight-forward:
* The caller creates a public/private key pair for ASL use. 
* The caller creates a DNS subdomain in the [ampr.org domain](https://portal.ampr.org/home) and posts their ASL public key. More on this
below.
* The caller configures their Ampersand server with their private key. 
* The caller configures their Ampersand server with their amateur callsign. 

When a call is made:
* The caller places a call to an Ampersand node. The protocol includes the caller's call sign in the initial message.
* The called node uses the ASL stats API (ex: https://api.allstarlink.org/v1/stats/55553) to 
validate that the caller's call sign is associated with the node number that they are calling from.
* The called node uses the caller's call sign to check the ampr.org domain for the caller's public key.
* The called node sends back an Ed25519 authentication challenge to the caller.
* The caller signs the challenge using its private key and responds. 
* The called node uses the caller's public key to validate the signed challenge.

If no public key is found for the caller the server falls back to the traditional source IP address
validation mechanism.

## Generating Your Key Pair

You can generate the Ed25519 public/private key pair any way you want. [This online tool](https://cyphr.me/ed25519_tool/ed.html) is one easy way, but very paranoid users may not view this as sufficiently 
secure. Importantly, **the hex string representation of the public and private keys are exactly 64 characters in length.**

Here's an example key pair:

* Private: A2CF5B0FEC039AF4F3EB10294CBFBD021ADFFD3BFEAFBB48136CA3A4C5DA860B
* Public: 7F406A33164D59F6A42F15C70106F669F4199482F91B5F32A259AE795ECCEA18

## Publishing Your Public Key

Ampersand leverages the [AMPRNet system](https://portal.ampr.org/home) sponsored by the [ARDC](https://www.ardc.net/). There are a few reasons for selecting this method of key publication:
* The service is free for hams.
* The ARDC performs a license validation during the account setup process. This provides an added
level of security and ensures that only licensed hams will be able to use the ASL network.
* Many hams already have ARDC/44net accounts.

If not done already, setup an AMPRNet account by following the [registration instructions](https://portal.ampr.org/register/step-one).

Using the DNS menu on the AMPR Portal, create a subdomain for your call sign. In my case, I created a subdomain called "kc1fsz.ampr.org."

Under your subdomain, create a DNS resource record of type TXT with hostname "aslpk." The data for this
record should contain your 64-character public key in quotes. The full DNS record name will be "aslpk.YOURCALLSIGN.ampr.org."  Here's what it looks like in my case:

![Example 1](pk1.jpg)

Wait a few hours for the new record to propagate.

You can validate your public TXT record using any DNS query tool. [Here is one example of a lookup tool](https://mxtoolbox.com/txtlookup.aspx). Here's what it looks like in my case:

![Example 2](pk2.jpg)

Finally, paste your private key into the Ampersand configuration tab on your server.

![Example 3](pk3.jpg)

# Running a Private Node

A private node is not registered in the ASL directory and is not visible
on the "normal" ASL network. This capability may be useful on private IP networks
or for nodes on the public internet that should not be available to the general public.
The only way to connect to a private node is to use explicit connection parameters (i.e. 
address, port, username, password, etc.). The method of connecting to a private node from 
an Ampersand server is described in the next section.

To operate a private node you must do the following:
* Assign yourself a node number and enter it on the Ampersand configuration 
tab. Private node numbers are arbitrary but it's best not to re-use
the number of a public node to avoid confusion. Private nodes often use the
1000–1999 range.
* Leave the password field blank on the Ampersand configuration tab. This
tells your private node not to attempt to register itself into the ASL
directory.
* Create an authentication file with the username/passwords for the callers
who will be allowed to connect to your node. This file is described in the
next section. 
* Distribute the private node's number, IP address and port number to 
any authorized callers. Private node callers will also need their username and password.

Private Ampersand nodes will be able to accept connections from non-Ampersand
callers who follow the correct procedure for sending a username and password
at connection time. (Include reference to ASL documentation here)

# Accepting Private Connections

In this context, the term "private connection" means a connection from a node that is not registered
in the ASL directory. This situation most often applies to a connection to/from a private node, but 
there may be other situations where you want to support calls for node numbers that are not in the 
ASL directory. 

From what understand, the ASL convention assumes that a call using the username "radio" 
is a public connection that will be authenticated using the ASL registry. This is the default
behavior of most calls placed on the ASL network. Calls that use any other
username will treated as private connections.

There are two things that need to happen to establish a private connection:
* The called node must assign a username password for the caller to use. Remember that the ASL directory
is not used to authenticate callers in this mode.
* The caller must provide a valid username/password combination at connection time.

An Ampersand node can accept a private connection from any AllStarLink node assuming authentication
is configured properly. This feature is not limited to Ampersand-to-Ampersand calls.

The called node must create an authentication file that defines a set of username/password
combinations. The authentication file looks like this:

    # Ampersand ASL Server
    # Example authentication file
    # Bruce MacKinnon KC1FSZ 27-May-2026
    #
    # Each line contains two tokens (space delimited). The first token is the IAX 
    # username and the second token is the password.
    #
    # Blank lines and lines starting with "#" are comments
    bruce 999
    ka1iyr a8urdr0

The location of this authentication must be specified on the Configuration tab:

![Private Node 2](priv2.jpg)

# Establishing a Private Connection

As mentioned above, a private connection makes no use of the ASL registry. Therefore, a private caller
must provide call parameters explicitly. Per the [IAX2 RFC](https://datatracker.ietf.org/doc/html/rfc5456#page-8), a URI notation is used to provide these details.

When originating a call using a private connection the URI looks like this:

    iax:bruce@192.168.8.143:4568/1002,999

In this example the connection is to node 1002 at address 192.168.8.143 using port 4568. The
username/password combination used to authenticate the call is bruce/999.

IAX URIs can be entered in the node number field on the Ampersand home tab. IAX URIs can also be
used in favorites to cut down on typing.

![Private Node 1](priv1.jpg)

Asking For Help
===============

I'm happy to take any questions, but keep in mind that I'm not an expert on
Linux administration.

Please **do not** post questions that are specific to the Ampersand Server on the [AllStarLink Community Forum](https://community.allstarlink.org/). That forum
is friendly and is very useful for general AllStarLink questions, but they are
primarily focused on supporting the Asterisk/app_rpt based software.

