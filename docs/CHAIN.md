# The chain on a computer or a compute module

`audio (tone, file or RTP) -> audio processor -> stereo and RDS -> MPX composite -> NEXUSWAVE-NODE-MONITOR`

Everything happens on samples in memory. **Nothing is transmitted**, no sound device is used unless one is set, and the
readings are computed by a program: they are marked as simulated and are not measurements of a transmitter. Tried on a
PC; not yet on a compute module, and never with a sound device.

## Install and start (Linux with systemd)

It needs `git`, `python3`, `g++` and the network.

```
c=$(mktemp -d) && git clone -q --depth 1 https://github.com/JuanenRac/NEXUSWAVE-NODE-IP-MPX.git "$c" && sudo python3 "$c/deploy/install_chain.py" --apply
```

It compiles the chain and the monitor, tries them for 8 seconds, installs them in `/opt/nexuswave-chain`, starts the
service `nexuswave-chain` and ends with `CHECK=PASS` or `CHECK=FAIL`. Without `--apply` it only prints the plan.

| What | Command |
|---|---|
| Readings, one every 10 s | `sudo journalctl -u nexuswave-chain -f -o cat` |
| Check again | `sudo python3 "$c/deploy/install_chain.py" --check` |
| Stop and start | `sudo systemctl stop nexuswave-chain` / `start` |
| Remove the service | `sudo python3 "$c/deploy/install_chain.py" --remove --apply` |

A later `--apply` updates the programs and keeps the settings.

## Settings

`/opt/nexuswave-chain/config/chain_run.conf` (each key is explained in the file), then `sudo systemctl restart nexuswave-chain`.

* `input = wav` and `file = /path/readable/by/everyone.wav`, with `loop = on`: your own audio. Home folders are closed to
  the service; put the file in `/opt/nexuswave-chain`.
* `input = rtp`: the settings of `audio_input.conf` in the same folder. It listens on the loopback only, unless `udp_bind`
  says otherwise. To try it: `python3 /opt/nexuswave-chain/tools/send_rtp.py`.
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

The readings are not sent to NEXUSWAVE-SERVER, so Studio does not show them. RDS is the basic set of the DSP library
(PS, RadioText); what is edited in Studio does not reach it.
