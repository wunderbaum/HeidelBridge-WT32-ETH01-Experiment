# HeidelBridge API Reference

## MQTT API

The following topics are published by HeidelBridge:

| Topic                                     | Unit | Data Type | Description                                                             |
| ----------------------------------------- | ---- | --------- | ----------------------------------------------------------------------- |
| {DeviceName}/version                      | -    | String    | The version of the HeidelBridge firmware (e.g. 1.0.0).                  |
| {DeviceName}/build_date                   | -    | String    | Build date of the HeidelBridge firmware.                                |
| {DeviceName}/ip_address                   | -    | String    | Currently assigned IP address of the HeidelBridge.                      |
| {DeviceName}/is_vehicle_connected         | -    | Integer   | Boolean (0 or 1) indicating if a vehicle is connected.                  |
| {DeviceName}/is_vehicle_charging          | -    | Integer   | Boolean (0 or 1) indicating if a vehicle is charging.                   |
| {DeviceName}/vehicle_state                | -    | String    | 'disconnected', 'connected' or 'charging'.                              |
| {DeviceName}/charging_current_limit       | A    | Float     | Charging current limit in Ampere.                                       |
| {DeviceName}/charging_power               | W    | Float     | Momentary charging power in Watt.                                       |
| {DeviceName}/failsafe_current             | A    | Float     | Current the wallbox will fall back to in case of a communication error. |
| {DeviceName}/energy_meter                 | kWh  | Float     | Total charged energy so far.                                            |
| {DeviceName}/temperature                  | °C   | Float     | Current wallbox PCB temperature.                                        |
| {DeviceName}/charging_current/phase1      | A    | Float     | Momentary charging current on phase 1.                                  |
| {DeviceName}/charging_current/phase2      | A    | Float     | Momentary charging current on phase 2.                                  |
| {DeviceName}/charging_current/phase3      | A    | Float     | Momentary charging current on phase 3.                                  |
| {DeviceName}/charging_voltage/phase1      | V    | Float     | Momentary charging voltage on phase 1.                                  |
| {DeviceName}/charging_voltage/phase2      | V    | Float     | Momentary charging voltage on phase 2.                                  |
| {DeviceName}/charging_voltage/phase3      | V    | Float     | Momentary charging voltage on phase 3.                                  |
| {DeviceName}/led_state                     | -    | JSON      | Current LED state: `state`, `brightness`, `color` (RGB), and `mode`.      |
| {DeviceName}/led_mode                      | -    | String    | `ON` for automatic wallbox-status colors, `OFF` for manual mode.         |
| {DeviceName}/internal/uptime              | s    | Integer   | Total time this HeidelBridge has been up and running.                   |
| {DeviceName}/internal/wifi_disconnects    | -    | Integer   | Total number of WiFi connection losses since start.                     |
| {DeviceName}/internal/mqtt_disconnects    | -    | Integer   | Total number of MQTT connection losses since start.                     |
| {DeviceName}/internal/modbus_read_errors  | -    | Integer   | Total number of Modbus RTU read errors since start.                     |
| {DeviceName}/internal/modbus_write_errors | -    | Integer   | Total number of Modbus RTU write errors since start.                    |
| {DeviceName}/internal/wifi_rssi           | dBm  | Integer   | Current WiFi signal strength (RSSI). Closer to 0 is better.             |
| {DeviceName}/internal/energy_offset_wh    | Wh   | Integer   | Offset added to the wallbox energy register to keep `energy_meter` monotonic. |
| {DeviceName}/internal/energy_raw_wh       | Wh   | Integer   | Last accepted raw value of the wallbox energy register.                  |

The following topics are subscribed by HeidelBridge. Use these to control your wallbox:

| Topic                                        | Unit | Data Type     | Description                                                                            |
| -------------------------------------------- | ---- | ------------- | --------------------------------------------------------------------------------------- |
| {DeviceName}/control/charging_current_limit  | A    | Float         | Charging current limit in Ampere. 0 disables charging; 6.0-16.0 permits it (0.1 steps). |
| {DeviceName}/control/standby                 | -    | String        | `ON` allows the wallbox to enter standby, `OFF` prevents it.                            |
| {DeviceName}/control/led                     | -    | JSON          | Set LED state, RGB color, brightness, or automatic/manual mode.                         |
| {DeviceName}/control/led_mode                | -    | String        | `AUTO`/`ON` enables status colors; `MANUAL`/`OFF` selects manual control.               |

Examples (publish without retain):

- `{DeviceName}/control/charging_current_limit` with `0` stops charging.
- The same topic with `6` through `16` (e.g. `10.5`) sets the manual current limit in amperes.
- `{DeviceName}/control/standby` with `ON` or `OFF` allows or prevents standby.
- `{DeviceName}/control/led` with `{"state":"ON","brightness":128,"color":{"r":255,"g":64,"b":0}}` sets a manual color and brightness.
- `{DeviceName}/control/led` with `{"mode":"auto"}` returns to automatic status colors.
- `{DeviceName}/control/led_mode` with `AUTO` or `MANUAL` switches LED mode.

These controls are also available on the device's web page at `http://{ip-address}/`
under **Steuerung**. Manual LED controls are mirrored under **Einstellungen**.
Wallbox telemetry is shown separately under **Messwerte**.
Use **Laden stoppen (0 A)** to set the current limit to 0 A, or
set a manual current between 6 and 16 A. The standby checkbox allows or prevents standby.
The current slider supports 0.1 A increments; the adjacent buttons adjust by a
selectable 0.5, 1, or 2 A step. Click **Ladestrom einstellen** to apply the selected limit.
On the ESP32-C3 and generic ESP32, the WS2812 controls provide an RGB color
picker, brightness, manual on/off, and automatic status colors. Automatic mode
uses only the first pixel: it pulses softly in green while charging, flashes
red for 150 ms at the configured interval when Modbus has a problem, and stays
off otherwise. Manual controls apply to the configured pixel count.
Manual settings remain active until automatic mode is selected again.
These runtime controls apply immediately and are not stored as startup settings.

The WT32-ETH01 uses its built-in green LEDs on GPIO5 and GPIO17 instead of a
WS2812 strip. GPIO17 pulses while charging; GPIO5 flashes on Modbus errors.
Both are active-low. Manual on/off switches both LEDs together; RGB and
brightness settings are ignored.

On the ESP32-C3 and generic ESP32, the persistent WS2812 settings are part of
`GET /api/settings_read` and `POST /api/settings_write`: `led-data-pin` selects
the data GPIO, `led-count` sets 1-8 pixels, `led-auto-brightness-percent` sets
automatic brightness to 1-30%, and `led-fault-interval-s` sets the Modbus error
blink interval to 1-30 seconds. On the WT32-ETH01 the pin, count, and brightness
settings are ignored; only the Modbus blink interval applies. Changes take
effect after the normal settings reboot.

The matching web API endpoints are `GET /api/charging_state` and
`POST /api/charging_control`, plus `POST /api/led_control` for LED commands.
The charging POST body may contain `{"current-limit":0}`,
`{"current-limit":10.5}`, `{"standby-enabled":true}`, or both fields together.
Charging commands are applied from the main loop; the POST responds with HTTP 202
and a request ID. Poll `GET /api/charging_control_status` for the final result.
The LED POST accepts the same JSON shape as `{DeviceName}/control/led` and returns
HTTP 202 when queued.

`GET /api/charging_state` returns the current charging limit and standby setting,
as well as the wallbox telemetry shown on the web page:

| JSON field | Unit | Description |
| ---------- | ---- | ----------- |
| `modbus-state` | - | `unknown`, `connected`, or `disconnected`, based on existing RTU transactions. |
| `vehicle-state` | - | `1` disconnected, `2` connected, `4` charging; check `has-vehicle-state`. |
| `charging-power-w` | W | Momentary charging power; check `has-charging-power`. |
| `failsafe-current-a` | A | Current used as fallback after a communication error; check `has-failsafe-current`. |
| `energy-meter-kwh` | kWh | Corrected total energy; check `has-energy-meter`. |
| `energy-raw-wh`, `energy-offset-wh` | Wh | Raw wallbox counter and applied correction; check `has-energy-diagnostics`. |
| `charging-current-phase1-a` through `charging-current-phase3-a` | A | Current on each phase; check `has-charging-currents`. |
| `charging-voltage-phase1-v` through `charging-voltage-phase3-v` | V | Voltage on each phase; check `has-charging-voltages`. |
| `temperature-c` | °C | Wallbox PCB temperature; check `has-temperature`. |
| `led-ready` | - | Whether the board's LED output initialized successfully. |
| `led-mode` | - | `auto` or `manual`. |
| `led-on`, `led-brightness`, `led-color-r/g/b` | - | Current LED state and RGB values. |

Telemetry is read from the wallbox in rotation while the web page is polling the
status endpoint, so individual measurements may be a few seconds apart.
The LED status automation uses the result of existing Modbus RTU reads and writes
and reuses vehicle-state reads already performed for web or MQTT status updates;
it does not add Modbus polling.

Control messages are handled strictly so that a malformed or stale message never changes the charging state:
- The charging current limit must be a plain decimal number (e.g. `0`, `6`, `10.5`). Values are rounded to the nearest 0.1 A, values below 6.0 block charging and values above 16.0 are capped at 16.0. Anything else (text, negative numbers, `nan`, JSON, ...) is ignored.
- The standby command must be `ON` or `OFF` (case-insensitive). Anything else is ignored.
- Retained control messages are ignored. Publish control commands without the retain flag, otherwise an outdated setpoint would be re-applied on every reconnect.
- LED command JSON accepts only `mode` (`auto`/`manual`), `state` (`ON`/`OFF` or boolean), integer `brightness` (0-255), and `color` with integer `r`, `g`, and `b` channels (0-255). Manual fields select manual mode; retained commands are ignored.
