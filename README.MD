<div align="center">
  <h1>Remote PSU</h1>
  <img src="https://github.com/H1M4W4R1/RemotePSU/blob/master/gh_images/photo.jpg" alt="Device photo"/>
</div>

This project is a remotely-controlled (BLE and/or 433MHz ASK Remote) device used to enable/disable various
machines or devices from a distance. A good example of such usage is enabling/disabling desktop mill vacuum cleaner
to evacuate chips.

## Hardware
- Board: WEMOS D1 R32 / ESP32
- Relay: 5V relay module controlled
- Relay control: FR120 N-MOSFET module
- 433MHz ASK Receiver Module (SYN480R recommended)
- 1mm² (1.5mm² recommended) wire

## Configuration
- Framework: Arduino via PlatformIO
- Relay output pin: `19` 
- RF input pin: `26`
- Serial baud: `115200`

The relay module output is active-low: activation drives the output pin `LOW`, and deactivation drives it `HIGH`.

## RF Control
- Command `0xF55EA1`: activate relay and start the session timer
- Command `0xF55EA2`: deactivate relay and stop the session timer

Unknown RF commands are logged over serial only, you can replace above commands if your remote has different ones.

## Sessions

A session starts when the relay activates and stops when the relay deactivates. The default session time limit is `28800` seconds, equal to 8 hours. When the configured limit expires, the firmware deactivates the relay automatically.

## BLE Control

BLE device name: `OST-RFO`

BLE uses [BLECommand](lib/BLECommand/README.md): one service with three ASCII command endpoints.

| Endpoint | UUID | Properties | Direction |
|---|---|---|---|
| Service | `ae615000-0000-4000-8000-12670255c8fa` | — | — |
| TX | `ae615000-0001-4000-8000-12670255c8fa` | Write, Write Without Response | Client → device commands |
| RX | `ae615000-0002-4000-8000-12670255c8fa` | Read, Notify | Device → client replies |
| NX | `ae615000-0003-4000-8000-12670255c8fa` | Notify | Device → client events |

Packets are semicolon-terminated ASCII commands: `Command:Value;`. Names are case-insensitive; PascalCase is the convention. RX replies and NX events are notifications, so subscribe to both characteristics before sending commands.

| Command | Write | Reply | NX event |
|---|---|---|---|
| `SessionMaxTimeSeconds` | `SessionMaxTimeSeconds:28800;` | `OK;` | — |
| `SessionMaxTimeSeconds` | `SessionMaxTimeSeconds;` | `SessionMaxTimeSeconds:28800;` | — |
| `SessionActiveStatus` | `SessionActiveStatus:1;` or `SessionActiveStatus:0;` | `OK;` | `SessionActiveStatus:0;` or `SessionActiveStatus:1;` when state changes |
| `SessionActiveStatus` | `SessionActiveStatus;` | `SessionActiveStatus:0;` or `SessionActiveStatus:1;` | — |
| `SessionCurrentTimeSeconds` | `SessionCurrentTimeSeconds;` | `SessionCurrentTimeSeconds:42;` | `SessionCurrentTimeSeconds:42;` while connected |

`SessionCurrentTimeSeconds` is read-only. A successful setter always replies `OK;`.

### BLE error codes

All command errors reply on RX as `ERR:[error_type];`.

| Error reply | Meaning |
|---|---|
| `ERR:bad_argument;` | The command has the wrong number of values, or `SessionActiveStatus` is not exactly `0` or `1`. |
| `ERR:bad_limit;` | The session limit is not a decimal `uint32_t` value in the allowed range. |
| `ERR:output_error;` | The relay output could not change state. |
| `ERR:unknown_command;` | No registered command has the received name. |
| `ERR:invalid_arguments;` | A packet contains more than 16 data fields. |
| `ERR:packet_too_long;` | A packet exceeds the 256-byte BLECommand limit. |

## Build

```powershell
pio run
```

The BLECommand source is vendored in `lib/BLECommand/`, so no sibling repository is required to build the firmware.
