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

HeidelBridge ist eine Firmware für ESP32-Mikrocontroller. Sie verbindet deine
[Heidelberg-Wallbox](https://www.heidelberg-wallbox.eu) mit deinem WLAN oder
Ethernet-Netzwerk und macht sie mit [Daheimladen](https://www.daheimladen.de/)
kompatibel. So lässt sich die Wallbox einfach in Energiemanagementsysteme wie
[evcc](https://github.com/evcc-io/evcc) integrieren.

<a href="https://www.buymeacoffee.com/borisbrock" target="_blank"><img src="https://cdn.buymeacoffee.com/buttons/v2/default-violet.png" alt="Buy Me A Coffee" style="height: 60px !important;width: 217px !important;" ></a>

---

![graph](/docs/img/graph.svg)

---

# Benötigte Hardware

Für dieses Projekt benötigst du ein ESP32-Board und ein MAX485-Modul. Beide
Komponenten sind leicht und günstig erhältlich. Außerdem brauchst du ein
Breadboard und einige Jumper-Kabel.

Teileliste:
- ESP32-Mikrocontroller-Board*
- MAX485-Breakout-Board
- 6 Jumper-Kabel
- Breadboard

Damit lässt sich schnell ein funktionsfähiger Prototyp aufbauen. Eine eigene
Platine wäre natürlich schöner, ist aber noch in Arbeit.

> *\* Der klassische ESP32 und das LILYGO T-CAN485 verwenden gemeinsam den Build `esp32`; für das WT32-ETH01 / ESP32-ETH01 V1.4 gibt es einen separaten Build `wt32-eth01` mit Ethernet und WLAN-Fallback. Beim Build `esp32` wird der Hardwaretyp in der Weboberfläche ausgewählt. Neuere ESP32-Modelle wie S2 und C6 werden nicht unterstützt.*

## Unterstützte Hardware und Build-Umgebungen

| Board | PlatformIO-Umgebung | RS-485 | Netzwerk |
| ----- | ------------------- | ------ | -------- |
| Generischer ESP32 + MAX485 | `esp32` | Extern, Standard RX=18, TX=19, DE/RE=21 | WLAN |
| LILYGO T-CAN485 | `esp32` (Board bei der Einrichtung auswählen) | Integriert, feste Pins | WLAN |
| ESP32-C3 Super Mini + MAX485 | `esp32c3` | Extern, RX=4, TX=5, DE/RE=10 | WLAN |
| WT32-ETH01 / ESP32-ETH01 V1.4 | `wt32-eth01` | Extern, RX=35, TX=14, DE/RE=33 | Ethernet, WLAN-Fallback |

### Generischer ESP32 mit MAX485

Build erstellen:

```bash
pio run -e esp32
```

Wähle bei der ersten Einrichtung **Generic ESP32 + MAX485** aus. Die
Standardverkabelung: GPIO18 (RX) an RO, GPIO19 (TX) an DI und GPIO21 an DE
und RE (DE und RE miteinander verbinden). Verbinde die Masseleitungen von
ESP32 und Transceiver. Die Anschlüsse A/B des Transceivers werden mit der
Wallbox verbunden.

![Verkabelung von ESP32 und MAX485](docs/img/hardware_connections.png)

Die Grafik setzt einen 3,3-V-kompatiblen Transceiver voraus. ESP32-GPIOs sind
nicht 5-V-tolerant. Kann der RO-Ausgang des Transceivers 5 V liefern, muss
dessen Signal pegelgewandelt werden. Ein optionaler WS2812-Streifen verwendet
GPIO23. Hinweise zu Stromversorgung und Verkabelung findest du in der
[Hardware-Installationsanleitung](docs/HardwareSetup.md).

### LILYGO T-CAN485

Das LILYGO T-CAN485 verwendet ebenfalls den Build `esp32`. Wähle bei der
ersten Einrichtung **LilyGo T-CAN485** aus. Der RS-485-Transceiver ist bereits
integriert; ein externes MAX485-Modul und zusätzliche UART-Jumper sind nicht
nötig. Verbinde die integrierten RS-485-Anschlüsse A/B mit der Wallbox. Das
Board wird über seinen USB-Anschluss geflasht.

Die feste interne RS-485-Belegung ist RX=GPIO21, TX=GPIO22 und DE/RE=GPIO17.
Die Grafik zeigt logische Verbindungen, nicht die genaue Position der
Anschlüsse auf der Platine.

![LILYGO T-CAN485 mit Wallbox verbinden](docs/img/lilygo_t-can485_wiring.svg)

### ESP32-C3 Super Mini

Build erstellen:

```bash
pio run -e esp32c3
```

Verwende einen externen, 3,3-V-kompatiblen RS-485-Transceiver. Verbinde
GPIO4 (RX) mit RO, GPIO5 (TX) mit DI und GPIO10 mit den zusammengeschalteten
DE/RE-Pins. Verbinde GND und versorge den Transceiver gemäß seiner
Spezifikation. Die Anschlüsse A/B werden mit der Wallbox verbunden. USB am
Super Mini dient zur Stromversorgung und zum Flashen.

![RS-485-Verkabelung des ESP32-C3 Super Mini](docs/img/esp32c3_wiring.svg)

ESP32-GPIOs vertragen keine 5-V-Signale. Kann der RO-Ausgang des Transceivers
5 V liefern, verwende vor GPIO4 einen Pegelwandler. Ein optionaler WS2812-
Streifen verwendet GPIO6. Details zur sicheren Stromversorgung und
Datenverkabelung stehen in der
[Hardware-Installationsanleitung](docs/HardwareSetup.md).

## WT32-ETH01 / ESP32-ETH01 mit Ethernet

Das WT32-ETH01 (auch als ESP32-ETH01 V1.4 erhältlich) hat integriertes
Ethernet. Verwende dafür die separate PlatformIO-Umgebung `wt32-eth01`. Dieser
Build bevorzugt Ethernet und verwendet das konfigurierte WLAN als Fallback.

```bash
pio run -e wt32-eth01
```

### RS-485-Verkabelung

Verbinde einen 3,3-V-kompatiblen RS-485-Transceiver mit dem WT32-ETH01:

| WT32-ETH01 | RS-485-Transceiver |
| ---------- | ------------------ |
| GPIO35 (RX) | RO |
| GPIO14 (TX) | DI |
| GPIO33 | DE und RE (miteinander verbinden) |
| 3V3 | VCC (bei einem 3,3-V-Transceiver) |
| GND | GND |

Verbinde die A/B-Anschlüsse des Transceivers mit den A/B-Anschlüssen der
Wallbox. Verbinde die Masseleitungen wie in der
[Hardware-Installationsanleitung](docs/HardwareSetup.md) beschrieben. Die
integrierte Ethernet-Buchse des WT32-ETH01 wird direkt mit dem Netzwerk
verbunden. GPIO5 und GPIO17 sind für die eingebauten Status-LEDs reserviert;
externe LEDs werden nicht benötigt.

**Achtung Spannung:** ESP32-GPIOs sind nicht 5-V-tolerant. Prüfe vor dem
Anschließen die technischen Daten des Transceiver-Boards. Kann dessen
RO-Ausgang 5 V liefern, verwende einen Pegelwandler vor GPIO35 oder einen
3,3-V-kompatiblen Transceiver.

![WT32-ETH01 RS-485- und Ethernet-Verkabelung](docs/img/wt32_eth01_wiring.svg)

Die Grafik zeigt logische Verbindungen, nicht die tatsächliche Anordnung der
Pins auf der Platine. Die Pinpositionen findest du im
[WT32-ETH01-Pinout](https://www.hackerspace-ffm.de/wiki/images/WT32-ETH01_pinout_LL.png).

### Erstes Flashen über UART

Das Board hat keinen USB-Anschluss. Für das erste Flashen benötigst du einen
USB-zu-UART-Adapter mit 3,3-V-Logikpegel:

- Adapter TX -> RXD0 der Platine (GPIO3)
- Adapter RX -> TXD0 der Platine (GPIO1)
- Adapter GND -> Platinen-GND
- Halte GPIO0 während des Resets oder Einschaltens auf LOW, um den
  Bootloader zu starten. Gib GPIO0 wieder frei, sobald der Upload begonnen hat.

Versorge die Platine separat und entsprechend ihrer Spezifikation. Lege keine
5-V-UART-Signale an den ESP32 an. Ersetze `COM5` durch den COM-Port deines
Adapters:

```powershell
pio run -e wt32-eth01 -t upload --upload-port COM5
```

Nach dem ersten seriellen Flashen können Firmware-Updates über Ethernet oder
WLAN von der Weboberfläche aus installiert werden.

## Entwicklungsumgebungen

Die Umgebung `dummy` simuliert eine Wallbox ohne angeschlossene Hardware.
`native` führt Unit-Tests direkt auf dem Build-Rechner aus. Keine dieser
Umgebungen ist ein Firmware-Target für ein ESP32-Board.

# Erste Schritte

Folge diesen Anleitungen, um HeidelBridge einzurichten:
- Schritt 1: [ESP32 flashen](docs/SoftwareSetup.md)
- Schritt 2: [Hardware anschließen](docs/HardwareSetup.md)

# HeidelBridge aktuell halten

HeidelBridge unterstützt OTA-Updates (Over The Air). Damit kannst du die
Firmware über WLAN oder Ethernet aktualisieren, ohne direkt auf das Gerät
zugreifen zu müssen. Die Anleitung findest du unter
[HeidelBridge aktualisieren](docs/SoftwareSetup.md#updating-your-heidelbridge).

# HeidelBridge mit evcc verwenden

Die Integration von HeidelBridge in evcc ist unkompliziert. Details findest du
in der [evcc-Anleitung](docs/evcc.md).
evcc akzeptiert HeidelBridge nur mit einem
[evcc-Sponsor-Token](https://docs.evcc.io/docs/sponsorship). Ohne Token startet
evcc nicht und meldet `sponsorship required`.

# HeidelBridge mit Home Assistant verwenden

HeidelBridge lässt sich einfach in Home Assistant integrieren. Siehe dazu
die [Home-Assistant-Anleitung](docs/HomeAssistant.md).

Beispiel:

![Home-Assistant-Beispiel](docs/img/home_assistant.png)

---

# Verfügbare APIs

HeidelBridge bietet eine MQTT-API und eine REST-API. Details stehen in der
[HeidelBridge-API-Referenz](docs/APIReference.md).

# Web-Endpunkte

HeidelBridge stellt derzeit folgende Web-Endpunkte bereit:

| URL | Funktion |
| --- | -------- |
| `{ip}` | Weboberfläche zur Konfiguration |
| `{ip}/update` | Weboberfläche für OTA-Updates |

# Fehlerbehebung

Etwas funktioniert nicht wie erwartet? Vielleicht hilft die
[Fehlerbehebungs-Anleitung](docs/Troubleshooting.md).

# Mitwirken

:heart: Beiträge sind willkommen! Hast du eine Heidelberg Energy Control
Wallbox? Kennst du dich mit Modbus aus? Hast du Ideen oder einen Fehler
gefunden? Erstelle gerne Pull Requests oder Issues oder kontaktiere den Autor
direkt.

# Verwendete Assets und Bibliotheken

Dieses Projekt verwendet unter anderem folgende Assets und Bibliotheken:

- [Blueberry-Logo](https://www.vecteezy.com/free-vector/blueberry)
- [eModbus Arduino-Bibliothek](https://github.com/eModbus/eModbus)
- [Async TCP Arduino-Bibliothek](https://github.com/mathieucarbou/AsyncTCP)
- [ESP Async Webserver Arduino-Bibliothek](https://github.com/HenkHoldijk/mathieucarbou_ESPAsyncWebServer)
- [Websockets Arduino-Bibliothek](https://github.com/Links2004/arduinoWebSockets)
- [Async MQTT Client](https://github.com/marvinroger/async-mqtt-client)
- [Daheimladen Modbus API](https://www.daheimladen.de/post/modbus-api)
