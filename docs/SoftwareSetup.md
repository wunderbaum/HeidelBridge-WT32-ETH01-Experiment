# Setting Up Your HeidelBridge

## Initial Programming Of The ESP32

Follow these steps to turn your ESP32 into a HeidelBridge. This has to be done only once. After that you can update your HeidelBridge via OTA-updates (see [here](#updating-your-heidelbridge)).

- Connect your ESP32 to the computer via USB.
- Visit the [HeidelBridge Web Flasher](https://borisbrock.github.io/HeidelBridge/) in a Chromium based web browser (Chromium, Brave, Vivaldi etc.). Firefox does currently **not** support the WebSerial standard.
- Connect to your ESP32.
- Flash the firmware to your ESP32.

### Fixing Connection Issues

If you cannot connect to your ESP32 via WebSerial, these hints might help:

- Use a USB data cable! Make sure you use a cable that transfers power and data and is not for charging only.
- On Windows, make sure you have installed the serial port drivers for your ESP32. It should appear as a COM port in the Windows Device Manager.
- On Linux, make sure you have added your user to the required user groups (e.g. `sudo usermod -aG dialout $USER` for Ubuntu, `sudo usermod -aG uucp,lock $USER` for Arch)
- Sometimes you need to hold the boot-button and/or press the reset button for the flahing process to start.

## Configuring Your HeidelBridge

Once the firmware has been uploaded, the device will restart and open up a Wifi captive portal. Use your smartphone or laptop to connect to this access point. The SSID is `HeidelBridge Setup`.

You should then automatically be taken to the configuration web interface of the HeidelBridge. If this is not the case, open the IP address `4.3.2.1` manually in a web browser.

In the web interface you need to configure your home WiFi SSID and password. You can also enable MQTT and set up the MQTT connection. Under **mDNS**, enable local discovery and choose a hostname; the web interface is then available at `http://<hostname>.local/`. Once all settings have been entered, click *Apply and restart* to save the settings.
The interface follows the system color scheme by default. Use the moon/sun button in the header to switch themes; your choice is saved in that browser.
For a Generic ESP32 or ESP32-C3 with an external MAX485 module, the **RS485 GPIO pins** section lets you set the RX, TX and DE/RE pins used by your wiring. Pin changes take effect after restart.

![Settings](/docs/img/Screenshot_Settings.png)

The HeidelBridge will restart and connect to your WiFi and MQTT server.

## Changing Your HeidelBridge Configuration

If you want to change the configuration of your HeidelBridge, you can open the web interface at any time by navigating to your HeidelBridge's IP address in a web browser.

## Updating Your HeidelBridge

To update the firmware on your HeidelBridge, download the latest firmware binary from the [GitHub releases](https://github.com/BorisBrock/HeidelBridge/releases).

Now open the update web interface of your heidelbridge in a web browser: `{ip}/update` (where {ip} is the IP address of your HeidelBridge).

Here you can upload the firmware binary and start the update.
After a successful update, the page waits for the device to restart and then returns to the main page automatically.

![OTA](/docs/img/Screenshot_OTA.png)

## Programming Your ESP32 Manually

To compile this project you will need to install VS Code and the PlatformIO extension. Both are available for free for Linux, MacOS and Windows.

Then follow these steps:

- Start by cloning or downloading this repository.
- Optional: change `board = ...` in platformio.ini to match the ESP32 board you are actually using.
- Compile the desired environment with PlatformIO.
- Connect the board via USB, or use a 3.3 V USB-to-UART adapter for boards without USB.
- Upload the firmware. Web resources are embedded in the firmware, so no separate file-system image is required.

## Build Environments

HeidelBridge supports these build environments:

### Standard ESP32 (`esp32`)

This is the default build for production use with either a Generic ESP32 + MAX485 module or a LilyGo T-CAN485 board.

**To compile:**

```bash
pio run -e esp32
```

**Hardware selection:**

The hardware type is selected in the web interface during initial setup. After flashing, connect to the captive portal (`HeidelBridge Setup`) and choose either "Generic ESP32 + MAX485" or "LilyGo T-CAN485" under the Hardware section.

### ESP32-C3 (`esp32c3`)

This build targets ESP32-C3 boards such as the ESP32-C3 Super Mini.

```bash
pio run -e esp32c3
```

### Dummy Wallbox (`dummy`)

This build environment creates a simulation mode for testing without actual wallbox hardware.

**To compile:**

```bash
pio run -e dummy
```

### WT32-ETH01 (`wt32-eth01`)

This build targets the Wireless-Tag WT32-ETH01 / ESP32-ETH01 V1.4. It starts
with Ethernet and falls back to the configured WiFi network if Ethernet is
unavailable. The initial firmware upload requires a 3.3 V TTL USB-to-UART
adapter because this board has no USB connector.

To flash it from PlatformIO, connect the adapter's TX to board RXD0 (GPIO3),
adapter RX to board TXD0 (GPIO1), and connect GND. Power the board separately
using its rated supply; UART signals must use 3.3 V logic, not 5 V. Hold GPIO0
low while resetting or powering the board to enter its ROM bootloader, then
run:

```powershell
pio run -e wt32-eth01 -t upload --upload-port COM5
```

Replace `COM5` with the adapter's COM port. Release GPIO0 after the upload
starts. The profile uses the board's LAN8720 Ethernet PHY and default
RS-485 pins RX=GPIO35, TX=GPIO14, DE/RE=GPIO33. The onboard status LEDs use
GPIO5 and GPIO17.
After the first serial flash, updates can be installed from the web interface
over Ethernet or WiFi.