# BLECommand

Arduino ESP32 BLE command transport by H1M4W4R1. Header and source files are directly inside `lib/BLECommand/`.

`BLECommand` creates one BLE service with three command endpoints:

| Endpoint | Properties | Purpose |
| --- | --- | --- |
| TX | Write, Write Without Response | Input from the BLE client into the device |
| RX | Read, Notify | Replies from the device to the BLE client |
| NX | Notify | Unsolicited events from the device |

All endpoint values use ASCII. Packets have this form:

```text
COMMAND:DATA0:DATA1:DATA2;
```

The command has no data when no colon is present: `Start;`. Commands may be split across BLE writes or several commands may be included in one write. Registered names are compared case-insensitively; PascalCase is the convention.

## Install

Place this directory in a PlatformIO project at `lib/BLECommand/`.

The library uses the Arduino ESP32 BLE API (`BLEDevice.h`) and supports ESP32 Arduino projects.

## Use

The simple overload uses preferred compatible UUIDs. `begin()` uses the name `BluetoothCommandAPI` and `X=4`, `Y=0`, `Z=3`; pass a device name to change only the advertised name.

```cpp
#include <Arduino.h>
#include <BluetoothCommandAPI.h>

void on_start(const char *const *data)
{
    (void)data;
    (void)BluetoothCommandAPI::send("OK");
}

void setup()
{
    const bluetooth_command_result_t result = BluetoothCommandAPI::begin("MyDevice");
    if (result == bluetooth_command_result_ok)
    {
        (void)BluetoothCommandAPI::register_command("Start", on_start);
    }
}

void loop()
{
    BluetoothCommandAPI::loop();
}
```

This generates the following UUIDs by default:

| Endpoint | UUID |
| --- | --- |
| Service | `40300001-0023-4bd4-bbd5-a6920e4c5653` |
| TX | `40300002-0023-4bd4-bbd5-a6920e4c5653` |
| RX | `40300003-0023-4bd4-bbd5-a6920e4c5653` |
| NX | `40300004-0023-4bd4-bbd5-a6920e4c5653` |

To choose a permitted variation, use `BluetoothCommandAPI::begin("MyDevice", x, y, z)`, where `x` is `0x4` or `0x5`, `y` is `0x0` through `0xF`, and `z` is `0x3` or `0x4`. The five-argument `begin` overload remains available for fully custom UUIDs.

`bluetooth_command_handler_t` is the registration callback type:

```cpp
typedef void (*bluetooth_command_handler_t)(const char *const *data);
```

`data` is a NULL-terminated array of NUL-terminated ASCII strings, valid only during the callback. No heap allocation occurs while packets are parsed or sent. For `Rotate:10;`, `data[0]` is `"10"` and `data[1]` is `NULL`.

`BluetoothCommandAPI` is a singleton-style static API: do not construct an object. Use `send()` for RX replies and `notify()` for NX events. Both functions format and queue the supplied command and data as semicolon-terminated packets. Call `BluetoothCommandAPI::loop()` from the Arduino `loop()` function: it combines every queued RX packet into one RX notification and every queued NX packet into one NX notification.

The default transmit rate is 20 Hz (one send opportunity every 50 ms). Change it before use when needed:

```cpp
(void)BluetoothCommandAPI::set_transmit_rate_hz(10u);
```

Commands queued while disconnected are rejected. Queues are cleared after disconnect, so stale replies are never sent to the next client.

Unknown command names, packets with too many data fields, and packets exceeding the fixed packet limit receive an RX error reply in the form `ERR:error_type;`. Application command handlers should use the same form for invalid command values or failed operations.

```cpp
const char *const speed[] = {"10"};
(void)BluetoothCommandAPI::notify("Rotate", speed, 1u);
```

## BLE metadata

Every endpoint includes a Characteristic User Description descriptor (0x2901). The library also publishes a readable service-name characteristic at UUID `0x00FF`, with a `Service Name` CUD. Advertising starts after initialization and restarts automatically when a client disconnects.

## Limits

Defaults are fixed to make embedded behavior predictable:

| Limit | Default | Override |
| --- | ---: | --- |
| Registered commands | 16 | `BLUETOOTH_COMMAND_API_MAX_COMMANDS` |
| Packet length, including semicolon | 256 bytes | `BLUETOOTH_COMMAND_API_MAX_PACKET_LENGTH` |
| Queued RX or NX bytes | 512 bytes each | `BLUETOOTH_COMMAND_API_MAX_TRANSMIT_BUFFER_LENGTH` |
| Data fields | 16 | `BLUETOOTH_COMMAND_API_MAX_DATA_FIELDS` |

Set an override with `build_flags` before compiling the library, for example:

```ini
build_flags = -D BLUETOOTH_COMMAND_API_MAX_PACKET_LENGTH=512
```
