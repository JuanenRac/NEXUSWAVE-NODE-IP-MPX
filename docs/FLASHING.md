# Flashing the board

Board: **Waveshare ESP32-P4-ETH**. These steps have not been tried yet; nothing of this firmware has run on the board.

## 1. Get the images

The images are built only by the workflow `Firmware build (manual)` (Actions tab, or a pull request). Download its artifact and check it:

```
gh run download <run-id> -R JuanenRac/NEXUSWAVE-NODE-IP-MPX -D images
cd images/<artifact>
sha256sum -c SHA256SUMS
```

## 2. Find the revision of the chip

Connect the USB Type-C port of the serial converter of the board and ask the chip (`pip install esptool`):

```
python -m esptool --chip esp32p4 -p COMx chip_id
```

| esptool says | Files to use |
|---|---|
| revision v3.0 or later | `...-p4eth-...` |
| revision v1.x | `...-p4ethv1-...` |

The two images are not interchangeable, and a node refuses an update made for the other one.

## 3. Write the first image

```
python -m esptool --chip esp32p4 -p COMx -b 460800 write_flash 0x0 nexuswave-node-ip-mpx-<version>-p4eth-complete.bin
```

If the port does not answer, hold BOOT, press RESET, release BOOT and try again. The complete image writes over the settings area: the settings go back to their defaults.

## 4. First start

Open the same port at 115200 baud (any serial terminal) and press RESET. The log shows the identity (component, version, board, node_id) and, with a cable to a network with DHCP, `link up` and the address. The DHCP server sees the node by its `node_id`; the node announces itself no other way.

Commands, each ended with Enter:

```
help
status
show
set node_id nw-test
set ip_address 192.168.1.50
set ip_netmask 255.255.255.0
set ip_gateway 192.168.1.1
reboot
```

`set ip_address` with no value goes back to DHCP. A change is used from the next start. Whoever has the serial cable has the node: there is no password on it.

## The audio chain

The node starts the buffer and the MPX generator by itself and **throws the result away**: there is no converter, so no audio or RF leaves the board. Every ten seconds the log says how much of real time the computing takes, how many blocks came late and how many packets arrived. Whether the chip keeps real time is not known; that line is what tells.

The audio port is closed until `set audio_listen 1` and `reboot` (UDP 5004, RTP L24 stereo at 48 kHz, see `config/audio_input.conf`). RTP carries no authentication: use a network you trust.

## 5. Updates over the network

Both ways are off until they are switched on from the serial console, and both take only an image signed with the key of the maintainer and with a newer version. Sign the application image (`...-app.bin`, not the complete one) on the computer of the maintainer with the signing tool of NEXUSWAVE-FIRMWARE: `node tools/sign_firmware.mjs --key /path/outside/update_signing_ed25519.pem <image>-app.bin`.

**Direct package.** The node takes it through its web panel: over HTTPS and only after signing in. On the serial console set `panel password <secret>`, `set web_panel 1`, `set update_direct 1` and `reboot`. Then either open `https://<address>/`, sign in and choose the image and its `.sig.json` under Update, or send it from the computer of the maintainer with the script of NEXUSWAVE-FIRMWARE:

```
python tools/send_update.py --host <address> --fingerprint <certificate_sha256 of `panel show`> --image <image>-app.bin
```

The script sends nothing unless the certificate has that fingerprint, and asks for the password (or reads `NEXUSWAVE_PANEL_PASSWORD`).

**GitHub.** `set update_github 1` and `reboot`; the node looks at the latest release of its repository one minute after it has an address and then every few hours. The command `update github` looks at once. No release carries these images yet.

A new image gets one start: it is kept if it passes its self-test (the settings and the Ethernet chip answer), otherwise the previous one comes back. The command `revert` goes back to the previous image on request (then `reboot`).

## What to report from the first try

The output of `chip_id`, the log of the first start, whether `link up` and an address appear, and the output of `status`.
