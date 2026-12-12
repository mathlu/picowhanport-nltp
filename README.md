# Pico W HAN port reader

Firmware for a Raspberry Pi Pico W that reads an electricity meter's HAN port, turns each telegram
into JSON and sends it over Wi-Fi to a receiver using [NLTP](nltp/) over UDP.

```
meter HAN port ──UART──> Pico W ──Wi-Fi / NLTP over UDP──> receiver (gets han.json)
```

- Reads telegrams at 115200 baud, 8N1, inverted signal.
- Converts the known OBIS readings (energy, power, voltage, current per phase) and the meter's
  identification line to a flat JSON object.
- Sends one JSON file (`han.json`) per telegram and reconnects to Wi-Fi by itself when the link drops.
- Shows its state on the onboard LED, so it can be checked at the meter without a USB cable.

The hardware is Henrik Solver's [picowhanport](https://github.com/HenrikSolver/picowhanport): a Pico W
connected to the meter's RJ12 HAN port with a single pull-up resistor. His project runs MicroPython and
publishes the raw telegrams to an MQTT broker. This one is C firmware for the same board that sends
JSON over NLTP instead.

## Hardware

Build the board as described in [HenrikSolver/picowhanport](https://github.com/HenrikSolver/picowhanport),
which has the schematic (contributed by speedbird620), a parts list and photos. The firmware here uses
the same pins and needs no changes to the hardware. In short:

| RJ12 (HAN port) | Pico W |
|---|---|
| 1 (+5 V) and 2 (data request), tied together | 39 (VSYS) |
| 5 (data out) | 7 (GPIO5, UART1 RX) |
| 6 (GND) | 38 (GND) |

- A pull-up resistor of about 3 kΩ goes from pin 7 (GPIO5) to pin 36 (3V3). Pull up to 3.3 V, never
  to 5 V: the Pico's GPIOs are not 5 V tolerant.
- Connect the board to the meter with a straight RJ12 cable (pin 1 to pin 1 and so on).
- The data signal is inverted; the firmware inverts GPIO5 to match.
- The meter powers the Pico. Swedish HAN ports typically supply 5 V at up to about 250 mA. That is
  enough on average (the Pico W draws about 45 mA when connected), but Wi-Fi transmits in short, much
  higher peaks. VSYS accepts 1.8–5.5 V.
- The Pico W only supports 2.4 GHz Wi-Fi.

## Setup

### 1. Local settings

Wi-Fi credentials, the NLTP receiver and the meter mode are set at the top of `CMakeLists.txt`. That
file is in `.gitignore`, so your credentials are never committed. Create it from the committed
template, [CMakeLists.txt.example](CMakeLists.txt.example):

```sh
cp CMakeLists.txt.example CMakeLists.txt
```

Then fill in the local settings block:

| Setting | Example value | Meaning |
|---|---|---|
| `WIFI_SSID` | `"your-network"` | Wi-Fi network name (2.4 GHz) |
| `WIFI_PSK` | `"your-password"` | Wi-Fi password |
| `WIFI_HOSTNAME` | `"HANMeter"` | Name the Pico gives the DHCP server, shown in the router's client list |
| `NLTP_PEER_IP` | `"192.168.1.100"` | Receiver's IPv4 address |
| `NLTP_PEER_PORT` | `9192` | Receiver's UDP port |
| `NLTP_LOCAL_PORT` | `9001` | Local UDP port; the receiver sends its acknowledgements here |
| `NLTP_CONN_ID` | `1234` | This sender's NLTP connection ID |
| `HAN_LOOPBACK_TEST` | `0` | `0`: read a real meter on GPIO5. `1`: test without a meter (see below). |

The firmware does not compile without these settings. Avoid the characters `"`, `\`, `;` and `$` in
the values, or escape them for CMake.

The rest of the file is the normal build setup. If you change it (for example to add a source
file), make the same change in `CMakeLists.txt.example`, which is the copy that gets committed.

### 2. Firmware options

These are `#define`s at the top of [main.c](main.c):

| Setting | Default | Meaning |
|---|---|---|
| `NODE_ID` | not set | Name for this installation, sent as `node_id` (see [Output](#output)) |
| `JSON_INCLUDE_RAW_TELEGRAM` | `0` | Add the whole telegram to the JSON as `raw_telegram` (for diagnosis) |
| `NLTP_TRANSFER_TIMEOUT_MS` | `5000` | Cancel a transfer that hasn't completed by then |
| `WIFI_CONNECT_TIMEOUT_MS` | `60000` | Give up on one Wi-Fi connect attempt after this |
| `WIFI_REBOOT_AFTER_MS` | 5 minutes | Reboot the Pico (and its Wi-Fi chip) after being offline this long |
| `WIFI_RETRY_DELAY_MS` | `5000` | Wait before retrying, and after losing the link |

### 3. Build

The project uses Pico SDK 2.3.1. In VS Code with the Raspberry Pi Pico extension, run the
**Compile Project** task. From a terminal (with the SDK and ARM toolchain installed):

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

### 4. Flash

Hold BOOTSEL while plugging in the Pico, then copy `build/main.uf2` to the drive that appears. In
VS Code you can use the **Run Project** task instead.

Status messages are printed over USB serial; open the Pico's serial port with any terminal program.

## Testing without a meter

With `HAN_LOOPBACK_TEST` set to `1` in `CMakeLists.txt`, the Pico sends a recorded sample telegram
([src/han_sample_telegram.h](src/han_sample_telegram.h)) out of GPIO0 every 2 seconds and reads
from GPIO1. **Connect GPIO0 to GPIO1 with a jumper wire.** The whole chain then runs as it would at a
meter: framing, JSON, NLTP transfer and the LED.

## LED

The LED is driven by the Wi-Fi chip, so it stays dark until that chip has started.

| LED | Meaning |
|---|---|
| Nothing at all | No power, a wiring fault, or the Wi-Fi chip failed to start |
| 3 quick flashes, once | Booted normally |
| 3 quick flashes every few seconds | The board keeps resetting, most likely the power supply can't keep up |
| 3 quick flashes about every 5 minutes | The firmware rebooted itself because it couldn't connect (see below) |
| Slow blink (½ s on, ½ s off) | Connecting to Wi-Fi, or waiting to reconnect |
| Bursts of 2 flashes | Wi-Fi network not found (out of range, or wrong SSID) |
| Bursts of 3 flashes | Wrong Wi-Fi password |
| Bursts of 4 flashes | Wi-Fi connect failed or timed out for another reason |
| Bursts of 5 flashes | Joined the Wi-Fi network but got no IP address (DHCP failed, often from packet loss) |
| Steady on | Connected |
| Short dark flicker while on | A telegram was delivered |

The failure bursts show during the 5 s wait before each retry; while a new attempt runs, the LED
goes back to the slow blink. If the Pico has been without Wi-Fi for 5 minutes, it reboots, which also
restarts the Wi-Fi chip.

## Output

Each telegram becomes one JSON object, sent as the NLTP file `han.json`. All values are strings,
copied from the telegram with the unit removed:

```json
{"node_id":"E6614103E7452D2F","meter":"LGF5E360","timestamp":"261212113830W","active_energy_out":"00011343.003",
 "active_energy_in":"00000000.000", ... ,"l1_voltage":"240.3","l2_voltage":"240.1",
 "l3_voltage":"241.3","l1_current":"004.2","l2_current":"001.6","l3_current":"001.7"}
```

- `node_id` identifies the installation; the receiver uses it in the MQTT topic. It is, in order:
  1. `NODE_ID`, if you define it in `main.c` (e.g. `#define NODE_ID "home"`);
  2. the `Ident` of the meter's identification line, if it has the form `/XXXZ\Ident`;
  3. otherwise the Pico's unique board ID, a 16-character hex string.

  Many meters, such as the Landis+Gyr E360 (`/LGF5E360`), identify only their model in that line,
  so without `NODE_ID` they get the Pico's ID, which changes if you replace the Pico.
- `meter` is the identification line without its `/`, e.g. `LGF5E360`.
- The other keys and the OBIS codes they come from are listed in [src/han_json.c](src/han_json.c).
- `raw_telegram`, the last key, is the telegram exactly as received, so you can see what your meter
  sends. It is off by default; set `JSON_INCLUDE_RAW_TELEGRAM` to `1` to add it. It roughly doubles
  the payload, and if a telegram is too long to fit with it, the JSON is sent without it.
- Readings missing from a telegram are left out.

A telegram is dropped, with a message on the USB serial log, when:

- Wi-Fi is not connected;
- the previous transfer is still in progress;
- it is longer than 2047 bytes, or contains a malformed value.

## Receiver

[server/](server/) contains a ready-made receiver: a small Python bridge that publishes each JSON
message to MQTT as `picowhanport/data/<node_id>`, with a `Containerfile` to run it in Podman or
Docker. See [server/README.md](server/README.md).

To write your own, the receiver must speak NLTP v1 without encryption. The bundled library in
[nltp/](nltp/) is wire-compatible with the Python `NLTPServer`/`NLTPClient` from the `pynltp`
package. It must listen on `NLTP_PEER_PORT` and send its acknowledgements back to the Pico's
`NLTP_LOCAL_PORT`.

## Unit tests

The parts that don't depend on hardware (JSON conversion, telegram framing, the UART buffer, the
Wi-Fi reconnect logic and the LED patterns) have unit tests that run on a PC. They need CMake and
a C compiler, nothing else:

```sh
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

The tests are built with AddressSanitizer and UBSan. Add `-DHAN_TESTS_SANITIZE=OFF` to the first
command to turn them off.

## Project layout

| Path | Contents |
|---|---|
| [CMakeLists.txt.example](CMakeLists.txt.example) | Build file template with placeholder settings; copy to `CMakeLists.txt` |
| [main.c](main.c) | Hardware setup and the main loop: UART, Wi-Fi, NLTP, LED |
| [src/han_json.c](src/han_json.c) | Telegram → JSON |
| [src/han_framer.c](src/han_framer.c) | Splits the UART byte stream into telegrams |
| [src/byte_ring.h](src/byte_ring.h) | Buffer between the UART interrupt and the main loop |
| [src/wifi_monitor.c](src/wifi_monitor.c) | Wi-Fi connect and reconnect logic |
| [src/status_led.c](src/status_led.c) | LED patterns |
| [tests/](tests/) | Unit tests |
| [server/](server/) | NLTP → MQTT bridge (Python) and its `Containerfile` |
| [nltp/](nltp/) | Bundled NLTP library (MIT licence, see [nltp/LICENSE](nltp/LICENSE)) |
| [lwipopts.h](lwipopts.h) | lwIP network stack settings |
