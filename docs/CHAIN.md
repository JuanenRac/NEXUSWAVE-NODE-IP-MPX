# The chain on a computer or a compute module

`audio (tone, file or RTP) -> audio processor -> stereo and RDS -> MPX composite -> NEXUSWAVE-NODE-MONITOR`

Everything happens on samples in memory. **Nothing is transmitted**, no sound device is used unless one is set, and the
readings are computed by a program: they are marked as simulated and are not measurements of a transmitter. Tried on a
PC; not yet on a compute module, and never with a sound device.

## Install (Linux with systemd)

It needs `git`, `python3`, `g++` and the network.

```
c=$(mktemp -d) && git clone -q --depth 1 https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git "$c" && sudo python3 "$c/deploy/install_chain.py" --apply
```

It compiles the chain and the monitor, tries them for 8 seconds, installs them in `/opt/nexuswave-chain` and ends with
`CHECK=PASS` or `CHECK=FAIL`. Without `--apply` it only prints the plan. **The service `nexuswave-chain` is left stopped
and does not start with the computer**: it runs only when you start it (it takes some CPU while it does).

| What | Command |
|---|---|
| Start it | `sudo systemctl start nexuswave-chain` |
| Stop it | `sudo systemctl stop nexuswave-chain` |
| Readings and RDS, every 10 s | `sudo journalctl -u nexuswave-chain -f -o cat` |
| Check (running or stopped) | `sudo python3 "$c/deploy/install_chain.py" --check` |
| Remove the service | `sudo python3 "$c/deploy/install_chain.py" --remove --apply` |

A later `--apply` updates the programs and keeps the settings; it leaves the service stopped again.

## RDS edited in NEXUSWAVE-STUDIO

It needs NEXUSWAVE-SERVER installed on the same computer and `sudo apt install mosquitto`.

```
sudo python3 "$c/deploy/install_chain.py" --link-studio --apply
sudo systemctl start nexuswave-chain
```

The first command runs a broker of its own (`nexuswave-broker`, on 127.0.0.1:18885 only, one account for the server and
one for the chain, started with the computer), writes the MQTT settings of the server when it has none (a server already
set to a broker is left alone and nothing is changed) and restarts the server. While the chain runs, Studio lists the node
`ip-mpx-sim`: choose it in the RDS editor and send. The chain checks the settings with the rules of the DSP library,
answers the order, keeps them for its next start and says in its journal:

```
mpx_chain: RDS settings in use (order rds.apply): pi=C201 ps="..." radiotext="..." clock_time=on
SIMULATED rds pi=C201 pty=10 tp=1 ta=0 ps="..." radiotext="..." clock=HH:MMUTC+60min
```

The second line is what the monitor decodes from the composite, so it is the proof that the text went through. `clock=`
stays `none` until a minute begins with the clock of the computer synchronised to a time server (`timedatectl`): without
that, no group 4A is sent. The order to restart it is refused. `--unlink-studio --apply` undoes all of this.

## Level meters

While it is linked, the chain also publishes its status every `meters_ms` (500) to `nexuswave/ip-mpx-sim/chain`, marked
`simulated`: peak and RMS of the input left and right, silence, clipped samples, and the deviation, pilot and RDS that
the analyser of NEXUSWAVE-NODE-MONITOR (a locked copy, `monitor.lock`) reads from the composite. They are computed, not
measured on equipment. NEXUSWAVE-SERVER and NEXUSWAVE-STUDIO must be versions that know the meters; an older server
leaves the whole message out. The journal line shows the input levels too (`input=L -6.0 R -10.5 dBFS`).

## Settings

`/opt/nexuswave-chain/config/chain_run.conf` (each key is explained in the file), then `sudo systemctl restart nexuswave-chain`.

* `rds_pi`, `rds_ps`, `rds_text`, `rds_clock`: the RDS until an order of Studio arrives; the settings of the last order
  replace them, also after a restart (they are kept in `/var/lib/nexuswave-chain/rds.conf`).
* `input = wav` and `file = /path/readable/by/everyone.wav`, with `loop = on`: your own audio. Home folders are closed to
  the service; put the file in `/opt/nexuswave-chain`.
* `input = rtp`: the settings of `audio_input.conf` in the same folder. It listens on the loopback only, unless `udp_bind`
  says otherwise. To try it: `python3 /opt/nexuswave-chain/tools/send_rtp.py`.
  `--sdp FILE` takes the format, the port and the multicast group from the description of the sender. See [AES67.md](AES67.md).
* `processor`: `off`, `safe`, `speech` or `music`.
* `device`: an ALSA device that really runs at 192 kHz (`hw:1,0`), played with `aplay`. **Off as delivered.** Whatever is
  wired to it receives the composite: set it only with nothing on air behind it. Levels on a real converter have not been
  checked.

## Without installing

```
cmake -S tests -B build/tests && cmake --build build/tests
build/tests/mpx_chain --set output=- | ./mpx_monitor --file - --rate 192000 --config ../NEXUSWAVE-NODE-MONITOR/config --simulated
```

`mpx_monitor` is built in NEXUSWAVE-NODE-MONITOR. On Windows the chain takes tones and files and writes to a file or the
standard output; RTP and sound devices are for Linux.

## Not in this chain yet

No telemetry messages (`audio.mpx.status`) are sent to the server: only the status of the chain.
