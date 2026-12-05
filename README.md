<div align="center">
  <a href="#">
    <img src="https://raw.githubusercontent.com/BorisBrock/Heidelbridge/main/docs/img/blueberry.svg" height="100px" />
 </a>
</div>
<h1 align="center">Heidel<span style="color:#646bafff">Bridge</span></h1>

![PlatformIO CI Build](https://github.com/BorisBrock/Heidelbridge/actions/workflows/build.yml/badge.svg)
![PlatformIO CI Test](https://github.com/BorisBrock/Heidelbridge/actions/workflows/test.yml/badge.svg)
![Flawfinder Code Analysis](https://github.com/BorisBrock/Heidelbridge/actions/workflows/flawfinder.yml/badge.svg)
![Cppcheck Code Analysis](https://github.com/BorisBrock/Heidelbridge/actions/workflows/cppcheck.yml/badge.svg)

[English](README.md) | [Deutsch](README.de.md)

HeidelBridge is firmware for ESP32 microcontrollers. It connects your [Heidelberg wallbox](https://www.heidelberg-wallbox.eu) to your WiFi or Ethernet network and makes it compatible with [Daheimladen](https://www.daheimladen.de/). This way the wallbox can easily be integrated into home energy management systems like [evcc](https://github.com/evcc-io/evcc).

<a href="https://www.buymeacoffee.com/borisbrock" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-violet.png" alt="Buy Me A Coffee" style="height: 60px !important;width: 217px !important;" ></a>

---

![graph](/docs/img/graph.svg)

---

# Required Hardware

You only need two components for this project: an ESP32 microcontroller and a MAX485 module. Both are available in large quantities and at reasonable prices on the Internet. You will also need a breadboard and a few jumper wires. All in all, it shouldn't cost you more than 10€.

Parts list:
- ESP32 microcontroller board*
- MAX485 breakout board
- 6 jumper wires
- A breadboard

This should be enough for quickly putting together a fully functioning prototype.
Of course a well designed PCB would be much nicer, but this is still work in progress. Once the design is ready, the schematics will be available *right here*.

> *\* The classic ESP32 and LILYGO T-CAN485 share the `esp32` build; the WT32-ETH01 / ESP32-ETH01 V1.4 has a separate `wt32-eth01` build with Ethernet and WiFi fallback. The hardware type is selected in the web interface for the `esp32` build. Newer ESP32 models like the S2 and C6 are not supported.*

## Supported hardware and build environments

| Board | PlatformIO environment | RS-485 | Network |
| ----- | ---------------------- | ------ | ------- |
| Generic ESP32 + MAX485 | `esp32` | External, default RX=18, TX=19, DE/RE=21 | Wi-Fi |
| LILYGO T-CAN485 | `esp32` (select board in setup) | Built in, fixed pins | Wi-Fi |
| ESP32-C3 Super Mini + MAX485 | `esp32c3` | External, RX=4, TX=5, DE/RE=10 | Wi-Fi |
| WT32-ETH01 / ESP32-ETH01 V1.4 | `wt32-eth01` | External, RX=35, TX=14, DE/RE=33 | Ethernet, Wi-Fi fallback |

### Generic ESP32 with MAX485

Build with:

```bash
pio run -e esp32
```

In the initial web setup, select **Generic ESP32 + MAX485**. The default
connections are GPIO18 (RX) to RO, GPIO19 (TX) to DI, and GPIO21 to DE and RE
(tie DE and RE together). Connect GND between the ESP32 and transceiver, and
connect the transceiver's A/B terminals to the wallbox.

![Generic ESP32 and MAX485 wiring](docs/img/hardware_connections.png)

The diagram assumes a transceiver that is compatible with 3.3 V. ESP32 GPIOs
are not 5 V tolerant; level-shift the transceiver's RO output if it can reach
5 V. An optional WS2812 strip uses GPIO23. See the
[hardware setup guide](docs/HardwareSetup.md) for LED power and wiring details.

### LILYGO T-CAN485

The LILYGO T-CAN485 also uses the `esp32` build. Select **LilyGo T-CAN485** in
the initial web setup. Its RS-485 transceiver is built in, so no external
MAX485 module or UART jumpers are needed. Connect the onboard RS-485 A/B
terminals to the wallbox and flash the board through its USB connection.

The fixed internal RS-485 mapping is RX=GPIO21, TX=GPIO22, and DE/RE=GPIO17.
The diagram is logical and does not show the board's physical connector
locations.

![LILYGO T-CAN485 wallbox wiring](docs/img/lilygo_t-can485_wiring.svg)

### ESP32-C3 Super Mini

Build with:

```bash
pio run -e esp32c3
```

Use an external 3.3 V-compatible RS-485 transceiver. Connect GPIO4 (RX) to RO,
GPIO5 (TX) to DI, and GPIO10 to the tied DE/RE pins. Connect GND and the
transceiver supply as required by its specification; connect A/B to the
wallbox. The Super Mini's USB connector is used for power and flashing.

![ESP32-C3 Super Mini RS-485 wiring](docs/img/esp32c3_wiring.svg)

ESP32 GPIOs are not 5 V tolerant. If the transceiver's RO output can reach 5 V,
use a level shifter before GPIO4. An optional WS2812 strip uses GPIO6; see the
[hardware setup guide](docs/HardwareSetup.md) for safe power and data wiring.

## WT32-ETH01 / ESP32-ETH01 Ethernet Version

The WT32-ETH01 (also sold as ESP32-ETH01 V1.4) has built-in Ethernet. Use the
separate `wt32-eth01` PlatformIO environment; this build prefers Ethernet and
uses configured WiFi as a fallback.

```bash
pio run -e wt32-eth01
```

### RS-485 wiring

Connect a 3.3 V-compatible RS-485 transceiver to the WT32-ETH01:

| WT32-ETH01 | RS-485 transceiver |
| ---------- | ------------------ |
| GPIO35 (RX) | RO |
| GPIO14 (TX) | DI |
| GPIO33 | DE and RE (tie DE and RE together) |
| 3V3 | VCC (for a 3.3 V transceiver) |
| GND | GND |

Connect the transceiver's A/B terminals to the wallbox's A/B terminals and
connect the grounds as described in the [hardware setup guide](docs/HardwareSetup.md).
The WT32-ETH01's built-in Ethernet jack connects directly to your network.
GPIO5 and GPIO17 are reserved for its built-in status LEDs; no external LEDs
are needed.

**Voltage warning:** ESP32 GPIOs are not 5 V tolerant. Check the transceiver
board's specifications before powering it. If its RO output can reach 5 V,
use a level shifter before connecting it to GPIO35, or use a 3.3 V-compatible
transceiver.

![WT32-ETH01 RS-485 and Ethernet wiring](docs/img/wt32_eth01_wiring.svg)

The diagram shows logical connections, not the physical header layout. See
the [WT32-ETH01 pinout image](https://www.hackerspace-ffm.de/wiki/images/WT32-ETH01_pinout_LL.png)
for the board's pin locations.

### Initial serial flashing

The board has no USB connector. For the initial upload, use a 3.3 V logic-level
USB-to-UART adapter:

- Adapter TX -> board RXD0 (GPIO3)
- Adapter RX -> board TXD0 (GPIO1)
- Adapter GND -> board GND
- Hold GPIO0 low while resetting or powering the board to enter its bootloader.
  Release GPIO0 after the upload starts.

Power the board separately using its rated supply; do not connect 5 V UART
signals to the ESP32. For example, replace `COM5` with the adapter's port:

```powershell
pio run -e wt32-eth01 -t upload --upload-port COM5
```

After the initial serial flash, you can update the firmware over Ethernet or
WiFi from the web interface.

## Development-only environments

The `dummy` environment simulates a wallbox without real hardware. The `native`
environment runs host-based unit tests; neither is a firmware target for an
ESP32 board.

# Getting Started

To get your very own HeidelBridge up and running follow these guides:
- Step 1: [Programming the ESP32](/docs/SoftwareSetup.md)
- Step 2: [Hardware Setup](/docs/HardwareSetup.md)

# Keeping Your HeidelBridge Up-To-Date

Heidelbridge supports OTA (Over The Air) updates. That means that you can update the device firmware via WiFi without physical access to the device. This process is described here: [updating your HeidelBridge](/docs/SoftwareSetup.md#updating-your-heidelbridge).

# Using HeidelBridge With evcc

Adding your HeidelBridge to evcc is very straight forward.
See [these instructions](/docs/evcc.md) for details.
evcc only accepts HeidelBridge with an [evcc sponsor token](https://docs.evcc.io/docs/sponsorship). Without one, evcc refuses to start with `sponsorship required`.

# Using HeidelBridge With Home Assistant

HeidelBridge can easily be integrated into Home Assistant. Check out [this guide](/docs/HomeAssistant.md) to get started.

GUI Example:

![graph](/docs/img/home_assistant.png)

---

# Available APIs

The HeidelBridge offers a MQTT API and a REST API. You can find more details about both APIs in the [HeidelBridge API Reference](/docs/APIReference.md).

# Web Endpoints

The following web endpoints are currently served by HeidelBridge:

| URL         | Function                    |
| ----------- | --------------------------- |
| {ip}        | Configuration web interface |
| {ip}/update | OTA update web interface    |

# Troubleshooting

Things aren't working as expected? [Maybe the troubleshooting section can help](docs/Troubleshooting.md).

# Contribution

:heart: Help is welcome! Do you own a Heidelberg Energy Control wallbox? Are you a Modbus expert? Do you have ideas for improvements? Did you find a bug? Feel free to review the code, create pull requests, open issues or contact me directly.


# Used Assets and Libraries

The following assets and libraries are used by this project:

- [Blueberry logo](https://www.vecteezy.com/free-vector/blueberry)
- [eModbus Arduino library](https://github.com/eModbus/eModbus)
- [Async TCP Arduino library](https://github.com/mathieucarbou/AsyncTCP)
- [ESP Async Webserver Arduino library](https://github.com/HenkHoldijk/mathieucarbou_ESPAsyncWebServer)
- [Websockets Arduino library](https://github.com/Links2004/arduinoWebSockets)
- [Async MQTT Client](https://github.com/marvinroger/async-mqtt-client)
- [Daheimladen Modbus API](https://www.daheimladen.de/post/modbus-api)
