# Node panel

The `panel/` folder is a first static page in eight languages; the firmware does not serve it yet.

# Panel of the node, serial port and alarms

The web panel of the common base (off by default) shows the readings of the audio chain once the chain reports, which it does while its audio port is open: whether audio is playing, the peak level of the composite (which has no output), the drift of the clock, packets received and lost, the fill of the buffer, the time error while following a PTP clock, both network paths when a second one has brought packets, and the PI and name in use. `audio` on the serial port lists the same.

| Alarm (`warning`) | Raised when |
|---|---|
| `audio_stream_lost` | audio had been playing and has stopped |
| `audio_path_a_down`, `audio_path_b_down` | with two paths, one of them brings no packets |

Each is cleared when it ends.

`sim off|normal|path_down|silence`, on the serial port or on a signed-in panel, shows a made-up state to try the panel, the server and the alarms. It is marked as simulated (panel, telemetry and the text of the alarms), sends no chain status, is off at every start and touches nothing of the chain. Tried on a PC (`tests/test_link_app.cpp`), not on a board.
