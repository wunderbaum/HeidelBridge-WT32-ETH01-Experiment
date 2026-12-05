// Value shown at page load; the counter is only sent when the user changed it,
// otherwise every settings save would rebase it to a stale value.
let loadedEnergyCounterKwh = null;
let chargingControlPending = false;
let chargingStateRequestPending = false;
let chargingSliderDirty = false;
let chargingStepA = 1;
let ledControlsDirty = false;
let ledControlPending = false;
let ledOutputReady = false;
let isWt32Eth01Board = false;
const LED_MANUAL_SELECTOR = "#led-controls input, #led-controls button, #led-settings-manual input, #led-settings-manual button";
const POWER_HISTORY_DURATION_MS = 10 * 60 * 1000;
const POWER_HISTORY_MAX_POINTS = 200;
const MAX_PHASE_CURRENT_A = 16;
const THEME_STORAGE_KEY = "heidelbridge-theme";
const powerHistory = [];

document.addEventListener("DOMContentLoaded", async function () {
    const themeToggle = document.getElementById("theme-toggle");
    const systemDarkMode = window.matchMedia("(prefers-color-scheme: dark)");
    const getActiveTheme = () => document.documentElement.dataset.theme ||
        (systemDarkMode.matches ? "dark" : "light");
    const updateThemeToggle = () => {
        const isDark = getActiveTheme() === "dark";
        const label = isDark ? "Hellmodus aktivieren" : "Dunkelmodus aktivieren";
        themeToggle.setAttribute("aria-pressed", String(isDark));
        themeToggle.setAttribute("aria-label", label);
        themeToggle.title = label;
        themeToggle.querySelector("span").textContent = isDark ? "☀" : "☾";
    };
    themeToggle.addEventListener("click", () => {
        const nextTheme = getActiveTheme() === "dark" ? "light" : "dark";
        document.documentElement.dataset.theme = nextTheme;
        try {
            localStorage.setItem(THEME_STORAGE_KEY, nextTheme);
        } catch (error) {
            console.error(`Die Designauswahl konnte nicht gespeichert werden: ${error.message}`);
            messageBox("Designauswahl", "Die Auswahl ist aktiv, konnte aber in diesem Browser nicht gespeichert werden.");
        }
        updateThemeToggle();
        drawPowerHistoryChart();
    });
    systemDarkMode.addEventListener("change", () => {
        if (!document.documentElement.dataset.theme) {
            updateThemeToggle();
            drawPowerHistoryChart();
        }
    });
    updateThemeToggle();

    const sectionTabs = Array.from(document.querySelectorAll(".section-tab"));
    sectionTabs.forEach((tab, index) => {
        tab.addEventListener("click", () => {
            selectSection(tab);
            if (tab.id === "control-tab" || tab.id === "wallbox-data-tab") {
                loadChargingState();
            }
        });
        tab.addEventListener("keydown", event => {
            let nextIndex = index;
            if (event.key === "ArrowRight") {
                nextIndex = (index + 1) % sectionTabs.length;
            } else if (event.key === "ArrowLeft") {
                nextIndex = (index + sectionTabs.length - 1) % sectionTabs.length;
            } else if (event.key === "Home") {
                nextIndex = 0;
            } else if (event.key === "End") {
                nextIndex = sectionTabs.length - 1;
            } else {
                return;
            }
            event.preventDefault();
            selectSection(sectionTabs[nextIndex], true);
        });
    });

    const chargingSlider = document.getElementById("charging-current-limit");
    chargingSlider.addEventListener("input", () => {
        chargingSliderDirty = true;
        updateChargingCurrentDisplay(Number(chargingSlider.value));
    });
    window.addEventListener("resize", drawPowerHistoryChart);

    document.querySelectorAll(".led-manual-on, .led-manual-color").forEach(control => {
        control.addEventListener(control.type === "checkbox" ? "change" : "input", () => {
            ledControlsDirty = true;
        });
    });
    document.querySelectorAll(".led-manual-brightness").forEach(control => {
        control.addEventListener("input", event => {
            ledControlsDirty = true;
            event.target.parentElement.querySelector(".led-manual-brightness-value").textContent =
                `${event.target.value} %`;
        });
    });
    document.getElementById("led-auto-brightness-percent").addEventListener("input", event => {
        document.getElementById("led-auto-brightness-value").textContent = `${event.target.value} %`;
    });
    document.getElementById("led-fault-interval-s").addEventListener("input", event => {
        document.getElementById("led-fault-interval-value").textContent = `${event.target.value} s`;
    });

    loadChargingState();
    loadSystemStatus();
    window.setInterval(() => {
        if (!document.hidden && !chargingControlPending) {
            loadChargingState();
        }
    }, 3000);
    window.setInterval(() => {
        if (!document.hidden) {
            loadSystemStatus();
        }
    }, 5000);
    try {
        // Call the API on the same server
        const response = await fetch("/api/settings_read");

        // Ensure the request was successful
        if (!response.ok) {
            throw new Error(`HTTP-Fehler ${response.status}`);
        }

        // Parse JSON response
        const data = await response.json();
        isWt32Eth01Board = data["is-wt32-eth01"] === true;
        configureLedUi(isWt32Eth01Board);

        // Update the HTML
        document.getElementById("device-name").value = data["device-name"];
        document.getElementById("wifi-ssid").value = data["wifi-ssid"];
        document.getElementById("wifi-password").value = data["wifi-password"];
        document.getElementById("mqtt-enabled").checked = data["mqtt-enabled"];
        document.getElementById("mqtt-server").value = data["mqtt-server"];
        document.getElementById("mqtt-port").value = data["mqtt-port"];
        document.getElementById("mqtt-user").value = data["mqtt-user"];
        document.getElementById("mqtt-password").value = data["mqtt-password"];
        document.getElementById("mdns-enabled").checked = data["mdns-enabled"];
        document.getElementById("mdns-hostname").value = data["mdns-hostname"];
        document.getElementById("board-type").value = data["board-type"] || "generic";
        document.getElementById("rs485-rx-pin").value = data["rs485-rx-pin"];
        document.getElementById("rs485-tx-pin").value = data["rs485-tx-pin"];
        document.getElementById("rs485-de-pin").value = data["rs485-de-pin"];
        document.getElementById("led-data-pin").value = data["led-data-pin"];
        document.getElementById("led-data-pin").max = data["gpio-max"];
        document.getElementById("led-count").value = data["led-count"];
        document.getElementById("led-count").max = data["led-count-max"];
        document.getElementById("led-auto-brightness-percent").value = data["led-auto-brightness-percent"];
        document.getElementById("led-auto-brightness-percent").max = data["led-auto-brightness-max"];
        document.getElementById("led-auto-brightness-value").textContent =
            `${data["led-auto-brightness-percent"]} %`;
        document.getElementById("led-fault-interval-s").value = data["led-fault-interval-s"];
        document.getElementById("led-fault-interval-s").max = data["led-fault-interval-max-s"];
        document.getElementById("led-fault-interval-value").textContent =
            `${data["led-fault-interval-s"]} s`;
        ["rs485-rx-pin", "rs485-tx-pin", "rs485-de-pin"].forEach(id => {
            document.getElementById(id).max = data["gpio-max"];
        });
        const updateGpioSettings = () => {
            const isWt32Eth01 = data["is-wt32-eth01"];
            const boardType = document.getElementById("board-type");
            const isConfigurable = isWt32Eth01 || data["is-esp32c3"] || boardType.value !== "lilygo";
            document.querySelector('label[for="board-type"]').hidden = isWt32Eth01;
            boardType.hidden = isWt32Eth01;
            document.getElementById("network-mode-help").hidden = !isWt32Eth01;
            updateGpioSettingsVisibility(isConfigurable);
            document.getElementById("gpio-help").textContent = isWt32Eth01
                ? "WT32-ETH01: RS-485-Ausgänge GPIO 4, 14, 15 und 33; RX GPIO 35, 36 oder 39. GPIO 5 und 17 sind für die Onboard-LEDs reserviert; Ethernet-Pins sind belegt."
                : data["is-esp32c3"]
                    ? "Geeignete ESP32-C3-GPIOs: 0, 1, 3, 4, 5, 6, 7 und 10. Meide GPIO 2, 8 und 9 (Boot-Pins) sowie USB- und Flash-Pins."
                    : "Geeignete ESP32-Ausgangs-GPIOs: 4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32 und 33. Für RX sind zusätzlich GPIO 34, 35, 36 und 39 möglich.";
            const ledPinSupported = !isWt32Eth01 && (data["is-esp32c3"] || boardType.value !== "lilygo");
            document.getElementById("led-data-pin").disabled = !ledPinSupported;
            document.getElementById("led-gpio-help").textContent = !ledPinSupported
                ? "LED-Ausgabe ist für das LilyGo T-CAN485 derzeit nicht verfügbar."
                : isWt32Eth01
                    ? "WT32-ETH01-Ausgänge: GPIO 4, 14, 15, 17 oder 33. Ethernet-Pins nicht verwenden und nicht mit RS-485 teilen."
                    : data["is-esp32c3"]
                        ? "ESP32-C3-Ausgänge: GPIO 0, 1, 3, 4, 5, 6, 7 oder 10. Nicht mit RS-485 belegen."
                        : "ESP32-Ausgänge: GPIO 4, 13, 14, 16, 17, 18, 19, 21, 22, 23, 25, 26, 27, 32 oder 33. Nicht mit RS-485 belegen.";
        };
        updateGpioSettings();
        document.getElementById("board-type").addEventListener("change", updateGpioSettings);
        if (data["energy-counter-kwh"] !== undefined) {
            loadedEnergyCounterKwh = data["energy-counter-kwh"].toFixed(2);
            document.getElementById("energy-counter-kwh").value = loadedEnergyCounterKwh;
            if (data["energy-raw-kwh"] !== undefined) {
                document.getElementById("energy-meter-info").textContent +=
                    ` Wallbox-Zähler: ${data["energy-raw-kwh"].toFixed(2)} kWh; Korrekturwert: ${data["energy-offset-kwh"].toFixed(2)} kWh.`;
            }
        } else {
            document.getElementById("energy-counter-kwh").placeholder = "Noch kein Zählerstand verfügbar";
            document.getElementById("energy-counter-kwh").disabled = true;
        }
    } catch (error) {
        console.error(`Error: ${error.message}`);
    }

    document.getElementById("standby-enabled").addEventListener("change", setStandbyEnabled);
});

function selectSection(tab, focus = false) {
    document.querySelectorAll(".section-tab").forEach(candidate => {
        const selected = candidate === tab;
        candidate.setAttribute("aria-selected", selected);
        candidate.tabIndex = selected ? 0 : -1;
    });
    document.querySelectorAll(".section-panel").forEach(panel => {
        panel.hidden = panel.id !== tab.getAttribute("aria-controls");
    });
    if (focus) {
        tab.focus();
    }
}

function updateGpioSettingsVisibility(isConfigurable) {
    document.getElementById("gpio-settings").hidden = !isConfigurable;
}

async function loadSystemStatus() {
    try {
        const response = await fetch("/api/system_status", { cache: "no-store" });
        if (!response.ok) {
            throw new Error(`HTTP-Fehler ${response.status}`);
        }
        const status = await response.json();
        updateNetworkIndicator(status);
        document.getElementById("system-wifi-status").textContent =
            status["network-connected"]
                ? `Verbunden (${status["network-interface"]})`
                : "Nicht verbunden";
        document.getElementById("system-wifi-ssid").textContent =
            status["wifi-ssid"] || "–";
        document.getElementById("system-wifi-rssi").textContent =
            status["wifi-connected"] ? `${Number(status["wifi-rssi-dbm"])} dBm` : "–";
        document.getElementById("system-ip-address").textContent =
            status["ip-address"] || "–";
        document.getElementById("system-uptime").textContent =
            formatUptime(Number(status["uptime-s"]));
        document.getElementById("system-wifi-disconnects").textContent =
            Number(status["wifi-disconnects"]).toLocaleString("de-DE");
        document.getElementById("system-mqtt-disconnects").textContent =
            Number(status["mqtt-disconnects"]).toLocaleString("de-DE");
        document.getElementById("system-modbus-read-errors").textContent =
            Number(status["modbus-read-errors"]).toLocaleString("de-DE");
        document.getElementById("system-modbus-write-errors").textContent =
            Number(status["modbus-write-errors"]).toLocaleString("de-DE");
        document.getElementById("system-free-heap").textContent =
            formatBytes(Number(status["free-heap-bytes"]));
        document.getElementById("system-min-free-heap").textContent =
            formatBytes(Number(status["minimum-free-heap-bytes"]));
    } catch (error) {
        updateNetworkIndicator(null);
        document.getElementById("system-wifi-status").textContent = "Nicht verfügbar";
        console.error(`Error: ${error.message}`);
    }
}

function updateNetworkIndicator(status) {
    const indicator = document.getElementById("network-indicator");
    const label = document.getElementById("network-status-label");
    const connected = status?.["network-connected"] === true;
    const interfaceName = status?.["network-interface"];
    const iconName = !status
        ? "unknown"
        : !connected
            ? "disconnected"
            : interfaceName === "Ethernet"
                ? "ethernet"
                : "wifi";
    const labelText = !status
        ? "Status unbekannt"
        : !connected
            ? "Nicht verbunden"
            : iconName === "ethernet"
                ? "Ethernet"
                : "WLAN";
    const details = [`Netzwerk: ${labelText}`];
    if (connected && interfaceName === "WLAN" && status["wifi-ssid"]) {
        details.push(`SSID: ${status["wifi-ssid"]}`);
    }
    if (connected && interfaceName === "WLAN" && status["wifi-connected"] === true) {
        const rssi = Number(status["wifi-rssi-dbm"]);
        if (Number.isFinite(rssi)) {
            details.push(`Signal: ${rssi} dBm`);
        }
    }
    if (connected && status["ip-address"] && status["ip-address"] !== "0.0.0.0") {
        details.push(`IP: ${status["ip-address"]}`);
    }
    const tooltip = details.join("\n");

    indicator.dataset.state = !status ? "unknown" : connected ? "connected" : "disconnected";
    indicator.setAttribute("aria-label", tooltip.replace(/\n/g, ", "));
    indicator.title = tooltip;
    label.textContent = labelText;
    ["ethernet", "wifi", "disconnected", "unknown"].forEach(name => {
        const icon = document.getElementById(`network-icon-${name}`);
        if (name === iconName) {
            icon.removeAttribute("hidden");
        } else {
            icon.setAttribute("hidden", "");
        }
    });
}

function formatUptime(seconds) {
    if (!Number.isFinite(seconds) || seconds < 0) {
        return "–";
    }
    const days = Math.floor(seconds / 86400);
    const hours = Math.floor((seconds % 86400) / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    if (days > 0) {
        return `${days} d ${hours} h ${minutes} min`;
    }
    if (hours > 0) {
        return `${hours} h ${minutes} min`;
    }
    return `${minutes} min`;
}

function formatBytes(bytes) {
    if (!Number.isFinite(bytes) || bytes < 0) {
        return "–";
    }
    return `${bytes.toLocaleString("de-DE")} Byte`;
}

async function loadChargingState() {
    if (chargingStateRequestPending) {
        return;
    }
    chargingStateRequestPending = true;
    const status = document.getElementById("charging-state");
    try {
        let response;
        for (let attempt = 0; attempt < 6; attempt++) {
            response = await fetch("/api/charging_state", { cache: "no-store" });
            if (response.ok || response.status !== 503) {
                break;
            }
            await new Promise(resolve => setTimeout(resolve, 1000));
        }
        if (!response.ok) {
            throw new Error(`HTTP-Fehler ${response.status}`);
        }
        const state = await response.json();
        const currentLimit = Number(state["current-limit"]);
        if (!Number.isFinite(currentLimit) ||
            (currentLimit !== 0 && (currentLimit < 6 || currentLimit > 16))) {
            throw new Error("Die Wallbox hat einen ungültigen Ladestromwert gemeldet.");
        }
        renderWallboxData(state);
        if (!chargingSliderDirty) {
            const slider = document.getElementById("charging-current-limit");
            if (currentLimit >= 6 && currentLimit <= 16) {
                slider.value = currentLimit.toFixed(1);
                updateChargingCurrentDisplay(currentLimit);
            } else {
                slider.value = "6";
                updateChargingCurrentDisplay(currentLimit === 0 ? 0 : null);
            }
        }
        document.getElementById("standby-enabled").checked = state["standby-enabled"];
        document.getElementById("charging-submit").textContent =
            currentLimit === 0 ? "Ladevorgang starten" : "Ladestrom einstellen";
        status.textContent = currentLimit === 0
            ? `Laden gestoppt (0 A). Standby ist ${state["standby-enabled"] ? "erlaubt" : "gesperrt"}.`
            : `Ladestromgrenze: ${formatChargingCurrent(currentLimit)} A. Standby ist ${state["standby-enabled"] ? "erlaubt" : "gesperrt"}.`;
    } catch (error) {
        status.textContent = "Wallbox-Status konnte nicht geladen werden.";
        console.error(`Error: ${error.message}`);
    } finally {
        chargingStateRequestPending = false;
    }
}

function updateChargingCurrentDisplay(currentLimit) {
    const display = document.getElementById("charging-current-value");
    display.textContent = currentLimit === null
        ? "Wert nicht verfügbar"
        : currentLimit === 0
            ? "Aus (0 A)"
            : `${formatChargingCurrent(currentLimit)} A`;
}

function formatChargingCurrent(currentLimit) {
    return currentLimit.toLocaleString("de-DE", { minimumFractionDigits: 1, maximumFractionDigits: 1 });
}

function renderWallboxData(state) {
    const vehicleStates = {
        1: "Kein Fahrzeug angeschlossen",
        2: "Fahrzeug angeschlossen",
        4: "Fahrzeug lädt"
    };
    document.getElementById("vehicle-state").textContent = state["has-vehicle-state"]
        ? vehicleStates[state["vehicle-state"]] || "Unbekannter Fahrzeugstatus"
        : "Wird geladen …";

    updateChargingPowerDisplay(state["charging-power-w"], state["has-charging-power"]);
    setWallboxReading("charging-power", state["charging-power-w"], state["has-charging-power"], "W", 0);
    setWallboxReading("failsafe-current", state["failsafe-current-a"], state["has-failsafe-current"], "A", 1);
    setWallboxReading("energy-meter", state["energy-meter-kwh"], state["has-energy-meter"], "kWh", 2);
    setWallboxReading("energy-raw", state["energy-raw-wh"], state["has-energy-diagnostics"], "Wh", 0);
    setWallboxReading("energy-offset", state["energy-offset-wh"], state["has-energy-diagnostics"], "Wh", 0);

    const hasCurrents = state["has-charging-currents"];
    setWallboxReading("current-phase1", state["charging-current-phase1-a"], hasCurrents, "A", 1);
    setWallboxReading("current-phase2", state["charging-current-phase2-a"], hasCurrents, "A", 1);
    setWallboxReading("current-phase3", state["charging-current-phase3-a"], hasCurrents, "A", 1);
    updatePhaseVisualization(state, hasCurrents);
    updatePowerHistory(state);

    const hasVoltages = state["has-charging-voltages"];
    setWallboxReading("voltage-phase1", state["charging-voltage-phase1-v"], hasVoltages, "V", 0);
    setWallboxReading("voltage-phase2", state["charging-voltage-phase2-v"], hasVoltages, "V", 0);
    setWallboxReading("voltage-phase3", state["charging-voltage-phase3-v"], hasVoltages, "V", 0);
    setWallboxReading("wallbox-temperature", state["temperature-c"], state["has-temperature"], "°C", 1);
    renderLedState(state);
}

function renderLedState(state) {
    const status = document.getElementById("led-status");
    const controls = document.querySelectorAll(LED_MANUAL_SELECTOR);
    const ready = state["led-ready"] === true;
    ledOutputReady = ready;
    controls.forEach(control => control.disabled = !ready || ledControlPending);

    const modbusStates = {
        unknown: "Modbus wird geprüft",
        connected: "Modbus verbunden",
        disconnected: "Modbus-Verbindung gestört"
    };
    const modbusState = modbusStates[state["modbus-state"]] || modbusStates.unknown;
    if (!ready) {
        status.textContent = isWt32Eth01Board
            ? `Onboard-LEDs nicht verfügbar · ${modbusState}. Prüfe, dass GPIO5/17 nicht für RS-485 belegt sind.`
            : `LED-Ausgabe nicht verfügbar · ${modbusState}. Prüfe LED-GPIO und RMT-Treiber.`;
        return;
    }

    const isAutomatic = state["led-mode"] === "auto";
    const vehicleStates = {
        1: "kein Fahrzeug",
        2: "Fahrzeug verbunden",
        4: "Fahrzeug lädt"
    };
    const vehicleState = state["has-vehicle-state"]
        ? vehicleStates[state["vehicle-state"]] || "unbekannter Fahrzeugstatus"
        : "Status noch nicht verfügbar";
    status.textContent = isAutomatic
        ? `Statusautomatik aktiv · ${modbusState} · ${vehicleState}`
        : `Manuelle Steuerung aktiv · LEDs ${state["led-on"] ? "an" : "aus"} · ${modbusState}`;

    if (ledControlsDirty) {
        return;
    }

    document.querySelectorAll(".led-manual-on").forEach(control => {
        control.checked = state["led-on"] === true;
    });
    const red = Number(state["led-color-r"]);
    const green = Number(state["led-color-g"]);
    const blue = Number(state["led-color-b"]);
    if ([red, green, blue].every(channel => Number.isInteger(channel) && channel >= 0 && channel <= 255)) {
        const color = `#${[red, green, blue].map(channel => channel.toString(16).padStart(2, "0")).join("")}`;
        document.querySelectorAll(".led-manual-color").forEach(control => {
            control.value = color;
        });
    }
    const brightness = Number(state["led-brightness"]);
    if (Number.isInteger(brightness) && brightness >= 0 && brightness <= 255) {
        const percentage = Math.round(brightness * 100 / 255);
        document.querySelectorAll(".led-manual-brightness").forEach(control => {
            control.value = percentage;
        });
        document.querySelectorAll(".led-manual-brightness-value").forEach(output => {
            output.textContent = `${percentage} %`;
        });
    }
}

function updatePhaseVisualization(state, isAvailable) {
    [1, 2, 3].forEach(phase => {
        const current = Number(state[`charging-current-phase${phase}-a`]);
        const available = isAvailable && Number.isFinite(current);
        const meter = document.querySelector(`#phase-current-bar-${phase}`).parentElement;
        const output = document.getElementById(`visual-current-phase${phase}`);
        const bar = document.getElementById(`phase-current-bar-${phase}`);
        const clampedCurrent = available
            ? Math.min(MAX_PHASE_CURRENT_A, Math.max(0, current))
            : 0;

        output.textContent = available
            ? `${current.toLocaleString("de-DE", { minimumFractionDigits: 1, maximumFractionDigits: 1 })} A`
            : "–";
        bar.style.width = `${(clampedCurrent / MAX_PHASE_CURRENT_A) * 100}%`;
        meter.setAttribute("aria-valuenow", clampedCurrent.toFixed(1));
        meter.setAttribute("aria-valuetext", available ? `${output.textContent}` : "Nicht verfügbar");
    });
}

function updatePowerHistory(state) {
    const now = Date.now();
    const power = Number(state["charging-power-w"]);
    if (state["has-charging-power"] && Number.isFinite(power)) {
        powerHistory.push({ timestamp: now, watts: Math.max(0, power) });
    }
    while (powerHistory.length > POWER_HISTORY_MAX_POINTS ||
        (powerHistory.length > 0 && powerHistory[0].timestamp < now - POWER_HISTORY_DURATION_MS)) {
        powerHistory.shift();
    }

    const hasData = powerHistory.length > 0;
    document.getElementById("power-history-empty").hidden = hasData;
    drawPowerHistoryChart();
}

function drawPowerHistoryChart() {
    const canvas = document.getElementById("power-history-chart");
    if (!canvas) {
        return;
    }
    const context = canvas.getContext("2d");
    const width = canvas.clientWidth;
    const height = canvas.clientHeight;
    if (!context || width === 0 || height === 0) {
        return;
    }

    const pixelRatio = window.devicePixelRatio || 1;
    const pixelWidth = Math.round(width * pixelRatio);
    const pixelHeight = Math.round(height * pixelRatio);
    if (canvas.width !== pixelWidth || canvas.height !== pixelHeight) {
        canvas.width = pixelWidth;
        canvas.height = pixelHeight;
    }
    context.setTransform(pixelRatio, 0, 0, pixelRatio, 0, 0);
    context.clearRect(0, 0, width, height);

    const now = Date.now();
    const points = powerHistory.filter(point => point.timestamp >= now - POWER_HISTORY_DURATION_MS);
    if (points.length === 0) {
        return;
    }

    const left = 48;
    const right = width - 10;
    const top = 12;
    const bottom = height - 26;
    const graphWidth = right - left;
    const graphHeight = bottom - top;
    if (graphWidth <= 0 || graphHeight <= 0) {
        return;
    }

    const peakWatts = Math.max(...points.map(point => point.watts));
    const maxWatts = Math.max(1000, Math.ceil(peakWatts / 1000) * 1000);
    const styles = getComputedStyle(document.documentElement);
    const mutedColor = styles.getPropertyValue("--pico-muted-color").trim() || "#777";
    const gridColor = styles.getPropertyValue("--pico-muted-border-color").trim() || "#ccc";
    const lineColor = styles.getPropertyValue("--pico-primary").trim() || "#a34800";

    context.font = "11px system-ui, sans-serif";
    context.textBaseline = "middle";
    context.lineWidth = 1;
    context.strokeStyle = gridColor;
    context.fillStyle = mutedColor;
    [0, 0.5, 1].forEach(fraction => {
        const y = bottom - graphHeight * fraction;
        context.beginPath();
        context.moveTo(left, y);
        context.lineTo(right, y);
        context.stroke();
        const watts = maxWatts * fraction;
        const label = watts >= 1000
            ? `${(watts / 1000).toLocaleString("de-DE", { maximumFractionDigits: 1 })} kW`
            : `${Math.round(watts)} W`;
        context.textAlign = "right";
        context.fillText(label, left - 6, y);
    });

    context.fillStyle = mutedColor;
    context.textAlign = "left";
    context.fillText("10 Min.", left, height - 10);
    context.textAlign = "center";
    context.fillText("5 Min.", left + graphWidth / 2, height - 10);
    context.textAlign = "right";
    context.fillText("Jetzt", right, height - 10);

    const xFor = timestamp => left + graphWidth *
        (1 - (now - timestamp) / POWER_HISTORY_DURATION_MS);
    const yFor = watts => bottom - graphHeight * Math.min(watts / maxWatts, 1);
    context.beginPath();
    points.forEach((point, index) => {
        const x = xFor(point.timestamp);
        const y = yFor(point.watts);
        if (index === 0) {
            context.moveTo(x, y);
        } else {
            context.lineTo(x, y);
        }
    });
    context.lineWidth = 2.5;
    context.lineJoin = "round";
    context.lineCap = "round";
    context.strokeStyle = lineColor;
    context.stroke();

    const latestPoint = points[points.length - 1];
    context.beginPath();
    context.arc(xFor(latestPoint.timestamp), yFor(latestPoint.watts), 3, 0, Math.PI * 2);
    context.fillStyle = lineColor;
    context.fill();

    const powerLabel = formatChargingPower(latestPoint.watts);
    canvas.setAttribute("aria-label", `Ladeleistung zuletzt ${powerLabel}; Verlauf der letzten zehn Minuten.`);
}

function updateChargingPowerDisplay(value, isAvailable) {
    const watts = Number(value);
    document.getElementById("charging-power-current").textContent =
        isAvailable && Number.isFinite(watts) ? formatChargingPower(Math.max(0, watts)) : "–";
}

function formatChargingPower(watts) {
    return watts >= 1000
        ? `${(watts / 1000).toLocaleString("de-DE", { maximumFractionDigits: 2 })} kW`
        : `${Math.round(watts).toLocaleString("de-DE")} W`;
}

function setWallboxReading(id, value, isAvailable, unit, fractionDigits) {
    const reading = document.getElementById(id);
    const numericValue = Number(value);
    reading.textContent = isAvailable && Number.isFinite(numericValue)
        ? `${numericValue.toLocaleString("de-DE", {
            minimumFractionDigits: fractionDigits,
            maximumFractionDigits: fractionDigits
        })} ${unit}`
        : "–";
}

function configureLedUi(isWt32Eth01) {
    if (!isWt32Eth01) {
        return;
    }

    document.getElementById("led-controls-heading").textContent = "WT32-ETH01-Onboard-LEDs";
    document.getElementById("led-controls-description").textContent =
        "Automatik: GPIO17 pulsiert beim Laden; GPIO5 blinkt bei Modbus-Fehlern. Beide LEDs sind grün.";
    document.getElementById("led-controls-footer").textContent =
        "Manuelle Ein/Aus-Steuerung schaltet beide LEDs zusammen. Die Automatik wird damit bis zur erneuten Auswahl pausiert.";
    document.querySelectorAll(".led-rgb-control").forEach(control => {
        control.hidden = true;
    });
    document.querySelectorAll(".led-manual-apply").forEach(button => {
        button.textContent = "Manuelle Ein/Aus-Steuerung übernehmen";
    });

    document.getElementById("led-hardware-heading").textContent = "Onboard-LED-Einstellungen";
    document.getElementById("led-hardware-description").textContent =
        "Die eingebauten LEDs liegen an GPIO5 und GPIO17; die RS-485-Pins müssen auf andere GPIOs gelegt werden.";
    document.getElementById("external-led-hardware-options").hidden = true;
    document.getElementById("led-fault-help").textContent =
        "Bei Modbus-Fehlern blinkt GPIO5 für 150 ms im gewählten Intervall. Beim Laden pulsiert GPIO17.";
}

function ledColorChannels(color) {
    return {
        r: parseInt(color.slice(1, 3), 16),
        g: parseInt(color.slice(3, 5), 16),
        b: parseInt(color.slice(5, 7), 16)
    };
}

async function sendLedCommand(command) {
    if (ledControlPending) {
        return;
    }
    ledControlPending = true;
    document.querySelectorAll(LED_MANUAL_SELECTOR)
        .forEach(control => control.disabled = true);
    try {
        const response = await fetch("/api/led_control", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify(command)
        });
        const result = await response.json();
        if (!response.ok || result.status !== "accepted") {
            throw new Error(result.message || `HTTP-Fehler ${response.status}`);
        }
        ledControlsDirty = false;
        window.setTimeout(() => {
            void loadChargingState();
        }, 100);
    } catch (error) {
        messageBox("LED-Steuerung fehlgeschlagen", error.message);
    } finally {
        ledControlPending = false;
        document.querySelectorAll(LED_MANUAL_SELECTOR)
            .forEach(control => control.disabled = !ledOutputReady);
    }
}

function applyLedSettings(scopeId = "led-controls") {
    const scope = document.getElementById(scopeId);
    const brightnessPercent = Number(scope.querySelector(".led-manual-brightness").value);
    if (!Number.isInteger(brightnessPercent) || brightnessPercent < 0 || brightnessPercent > 100) {
        messageBox("Ungültige Helligkeit", "Wähle eine Helligkeit zwischen 0 und 100 Prozent.");
        return;
    }
    sendLedCommand({
        mode: "manual",
        state: scope.querySelector(".led-manual-on").checked ? "ON" : "OFF",
        brightness: Math.round(brightnessPercent * 255 / 100),
        color: ledColorChannels(scope.querySelector(".led-manual-color").value)
    });
}

function enableLedAutoMode() {
    sendLedCommand({ mode: "auto" });
}

async function updateChargingControl(data) {
    if (chargingControlPending) {
        return;
    }
    chargingControlPending = true;
    const controls = [...document.querySelectorAll("#charging-controls button, #charging-controls input")];
    controls.forEach(control => control.disabled = true);
    try {
        const response = await fetch("/api/charging_control", {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify(data)
        });
        const result = await response.json();
        if (!response.ok || result.status !== "accepted") {
            throw new Error(result.message || `HTTP-Fehler ${response.status}`);
        }
        const requestId = result["request-id"];
        for (let attempt = 0; attempt < 120; attempt++) {
            await new Promise(resolve => setTimeout(resolve, 500));
            const statusResponse = await fetch("/api/charging_control_status", { cache: "no-store" });
            if (!statusResponse.ok) {
                throw new Error(`Status der Ladesteuerung konnte nicht abgefragt werden (HTTP ${statusResponse.status}).`);
            }
            const command = await statusResponse.json();
            if (command["request-id"] !== requestId) {
                continue;
            }
            if (command.status === "ok") {
                if (data["current-limit"] !== undefined) {
                    chargingSliderDirty = false;
                }
                await loadChargingState();
                return;
            }
            if (command.status === "error") {
                throw new Error(command.message || "Die Ladesteuerung ist fehlgeschlagen.");
            }
        }
        throw new Error("Zeitüberschreitung: Die Ladesteuerung antwortet nicht.");
    } finally {
        chargingControlPending = false;
        controls.forEach(control => control.disabled = false);
    }
}

async function setChargingCurrent() {
    const currentLimit = Number(document.getElementById("charging-current-limit").value);
    if (!Number.isFinite(currentLimit) || currentLimit < 6 || currentLimit > 16) {
        messageBox("Ungültiger Ladestrom", "Gib einen Wert zwischen 6 und 16 A ein.");
        return;
    }
    try {
        await updateChargingControl({ "current-limit": currentLimit });
    } catch (error) {
        messageBox("Fehler", error.message);
    }
}

function selectChargingStep(button) {
    chargingStepA = Number(button.dataset.step);
    document.querySelectorAll(".charging-step-option").forEach(option => {
        option.setAttribute("aria-pressed", option === button ? "true" : "false");
    });
}

function adjustChargingCurrent(direction) {
    const slider = document.getElementById("charging-current-limit");
    const currentValue = Number(slider.value);
    const nextValue = Math.min(
        Number(slider.max),
        Math.max(Number(slider.min), Math.round((currentValue + direction * chargingStepA) * 10) / 10)
    );
    if (nextValue === currentValue) {
        return;
    }
    slider.value = nextValue.toFixed(1);
    slider.dispatchEvent(new Event("input", { bubbles: true }));
}

async function stopCharging() {
    try {
        await updateChargingControl({ "current-limit": 0 });
    } catch (error) {
        messageBox("Fehler", error.message);
    }
}

async function setStandbyEnabled(event) {
    const checkbox = event.target;
    try {
        await updateChargingControl({ "standby-enabled": checkbox.checked });
    } catch (error) {
        checkbox.checked = !checkbox.checked;
        messageBox("Fehler", error.message);
    }
}

function messageBox(title, text) {
    document.getElementById("message-box-title").textContent = title;
    document.getElementById("message-box-text").textContent = text;
    toggleModal("message-box");
}

function writeSettings() {
    // Write the settings from the UI to the device
    const data = {
        "device-name": document.getElementById("device-name").value,
        "wifi-ssid": document.getElementById("wifi-ssid").value,
        "wifi-password": document.getElementById("wifi-password").value,
        "mqtt-enabled": document.getElementById("mqtt-enabled").checked,
        "mqtt-server": document.getElementById("mqtt-server").value,
        "mqtt-port": parseInt(document.getElementById("mqtt-port").value),
        "mqtt-user": document.getElementById("mqtt-user").value,
        "mqtt-password": document.getElementById("mqtt-password").value,
        "mdns-enabled": document.getElementById("mdns-enabled").checked,
        "mdns-hostname": document.getElementById("mdns-hostname").value.trim().toLowerCase(),
        "board-type": document.getElementById("board-type").value,
        "led-data-pin": Number(document.getElementById("led-data-pin").value),
        "led-count": Number(document.getElementById("led-count").value),
        "led-auto-brightness-percent": Number(document.getElementById("led-auto-brightness-percent").value),
        "led-fault-interval-s": Number(document.getElementById("led-fault-interval-s").value)
    };
    if (!/^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/.test(data["mdns-hostname"])) {
        messageBox("Ungültiger mDNS-Hostname",
            "Verwende 1 bis 63 Kleinbuchstaben, Ziffern oder Bindestriche. Der Name muss mit einem Buchstaben oder einer Ziffer beginnen und enden.");
        return;
    }
    const ledDataPin = data["led-data-pin"];
    const ledCount = data["led-count"];
    const ledAutoBrightness = data["led-auto-brightness-percent"];
    const ledFaultInterval = data["led-fault-interval-s"];
    if (![ledDataPin, ledCount, ledAutoBrightness, ledFaultInterval].every(Number.isInteger) ||
        ledDataPin < 0 || ledDataPin > Number(document.getElementById("led-data-pin").max) ||
        ledCount < 1 || ledCount > Number(document.getElementById("led-count").max) ||
        ledAutoBrightness < 1 ||
        ledAutoBrightness > Number(document.getElementById("led-auto-brightness-percent").max) ||
        ledFaultInterval < 1 || ledFaultInterval > Number(document.getElementById("led-fault-interval-s").max)) {
        messageBox("Ungültige LED-Einstellungen", "Prüfe GPIO, LED-Anzahl, Helligkeit und Blinkintervall.");
        return;
    }
    if (!document.getElementById("gpio-settings").hidden) {
        const rxPin = Number(document.getElementById("rs485-rx-pin").value);
        const txPin = Number(document.getElementById("rs485-tx-pin").value);
        const dePin = Number(document.getElementById("rs485-de-pin").value);
        if (![rxPin, txPin, dePin].every(Number.isInteger) ||
            new Set([rxPin, txPin, dePin]).size !== 3) {
            messageBox("Ungültige GPIOs", "Gib drei unterschiedliche ganze GPIO-Nummern ein.");
            return;
        }
        data["rs485-rx-pin"] = rxPin;
        data["rs485-tx-pin"] = txPin;
        data["rs485-de-pin"] = dePin;
    }
    const energyInput = document.getElementById("energy-counter-kwh");
    if (loadedEnergyCounterKwh !== null && energyInput.value !== "" && energyInput.value !== loadedEnergyCounterKwh) {
        data["energy-counter-kwh"] = parseFloat(energyInput.value);
    }
    fetch("/api/settings_write", {
        method: "POST",
        headers: {
            "Content-Type": "application/json"
        },
        body: JSON.stringify(data)
    })
        .then(response => {
            if (!response.ok) {
                throw new Error(`HTTP-Fehler ${response.status}`);
            }
            return response.json();
        })
        .then(result => {
            if (result.status !== "ok") {
                throw new Error(result.message || "Die Einstellungen wurden nicht übernommen.");
            }

            // Show a success message popup
            messageBox("Gespeichert", "Das Gerät startet jetzt neu, damit die Änderungen übernommen werden.");
            restartEsp();
        })
        .catch(error => {
            console.error(`Error: ${error.message}`);
            messageBox("Fehler", error.message);
        });
}

function restartEsp() {
    fetch("/api/reboot", {
        method: "POST"
    })
        .catch(error => {
            console.error(`Error: ${error.message}`);
        });
}
