# Hardware Installation

## Configuring The Heidelberg Wallbox

1. Disconnect the wallbox from the power supply.
2. Open the housing.
3. Set DIP switch S4 pin 4 to 1 (this sets the Modbus ID to 1).
4. Set DIP switch S6 pin 2 to 1 (this enables the 120 Ohm termination).

## Connecting the Hardware Components

The hardware connections are very simple:

- ESP32's GND to MAX485-board GND
- ESP32's 3.3 V to MAX485-board VCC
- ESP32 pin 18 to MAX485-board RO pin
- ESP32 pin 19 to MAX485-board DI pin
- ESP32 pin 21 to MAX485-board DE+RE pins
- MAX485-board A terminal to Heidelberg wallbox A terminal
- MAX485-board B terminal to Heidelberg wallbox B terminal

For an ESP32-C3 Super Mini, the default RS485 wiring is:

- GPIO4 to MAX485 RO
- GPIO5 to MAX485 DI
- GPIO10 to MAX485 DE+RE

For the WT32-ETH01 / ESP32-ETH01 V1.4, the firmware defaults to RS485 RX on
GPIO5, TX on GPIO17, and DE/RE on GPIO33. GPIO5 is also a boot-strapping pin;
keep the transceiver's idle level high and use the board's recommended
RS-485 wiring. Ethernet uses GPIO0, 16, 18, 19, 21, 22, 23, 25, 26, and 27;
do not assign these pins to RS-485 or LEDs.

The RS485 RX, TX and DE/RE GPIOs can be changed in the HeidelBridge web interface
under **RS485 GPIO pins**. Use supported, distinct GPIOs and restart the device
after changing them. The LilyGo T-CAN485 uses its fixed onboard pin mapping.

## WS2812 Status LEDs

The firmware supports up to eight WS2812 pixels. The default data pin is GPIO6
on the ESP32-C3 Super Mini, GPIO23 on a generic ESP32, and GPIO4 on the
WT32-ETH01 / ESP32-ETH01 V1.4. Change the data pin
and configured pixel count under **Einstellungen > WS2812-LED-Einstellungen**;
the device restarts to apply them. Connect the strip's DIN through a 330-470
Ohm series resistor. Power the LEDs from a regulated 5 V supply sized for the
strip; eight pixels can draw up to about 480 mA at full white. Connect the LED
supply ground to ESP32 GND. Do not power the strip from an ESP32 GPIO. A
500-1000 uF capacitor across 5 V and GND near the strip and a 3.3 V-to-5 V data
level shifter are recommended for reliable operation.

The LED pin must not also be assigned to RS-485. The web settings validate
this, and the firmware disables LED output rather than interfering with
wallbox communication if a conflict is found. WS2812 output uses the ESP32 RMT
peripheral; LED commands are applied from the main loop.
In automatic mode, only the first pixel is used: it pulses softly in green
while charging, flashes red for 150 ms at the configured interval when Modbus
has a problem, and stays off otherwise. Set automatic brightness and the
Modbus fault blink interval in the same settings section. Manual web/MQTT
control still applies to the configured pixel count. The indicator uses
existing Modbus transactions; it does not add polling.

![Hardware connections](/docs/img/hardware_connections.png)

## Powering the ESP32

The ESP32 is **not** powered by the Modbus line. You need to power it externally, usually via an USB phone charger.

## Modbus Connection

To establish a stable and reliable Modbus connection between the Heidelberg wallbox and the HeidelBridge, please consider the following recommendations:

- Use a high-quality cable, preferably Ethernet CAT5 or CAT6.
- Use a twisted pair for the RS-485 A/B signal lines.
- Connect the ground (GND) of the wallbox and the ESP32, ideally using a dedicated conductor.
- Connect the cable shield on one side only (preferably at the wallbox) to protective earth (PE) or ground (GND).
- Terminate the RS-485 bus with 120 Ω resistors at both ends of the bus (verification with a multimeter is recommended).
- Avoid unnecessarily long cable runs and keep the cable away from sources of electromagnetic interference.

If the communication is not working as expected check [the troubleshooting section](Troubleshooting.md).