document.addEventListener("DOMContentLoaded", async function () {
    try {
        // Call the API on the same server
        const response = await fetch("/api/version");

        // Ensure the request was successful
        if (!response.ok) {
            throw new Error(`HTTP-Fehler ${response.status}`);
        }

        // Parse JSON response
        const data = await response.json();

        // Update the HTML
        document.getElementById("version").textContent =
            `Installierte Version: ${data["version"]} (Build-Datum: ${data["build_date"]})`;
    } catch (error) {
        console.error(`Error: ${error.message}`);
        document.getElementById("version").textContent = "Version konnte nicht geladen werden.";
    }
});

const UPDATE_RESTART_DELAY_MS = 8000;
const UPDATE_RECONNECT_INTERVAL_MS = 1000;
const UPDATE_RECONNECT_REQUEST_TIMEOUT_MS = 2000;
const UPDATE_RECONNECT_TIMEOUT_MS = 60000;

async function returnToMainPageAfterUpdate() {
    await new Promise(resolve => setTimeout(resolve, UPDATE_RESTART_DELAY_MS));
    const deadline = Date.now() + UPDATE_RECONNECT_TIMEOUT_MS;
    let lastConnectionError;

    while (Date.now() < deadline) {
        const controller = new AbortController();
        const requestTimeout = setTimeout(
            () => controller.abort(),
            UPDATE_RECONNECT_REQUEST_TIMEOUT_MS
        );
        try {
            const response = await fetch("/api/version", {
                cache: "no-store",
                signal: controller.signal
            });
            if (response.ok) {
                window.location.assign("/");
                return;
            }
        } catch (error) {
            lastConnectionError = error;
        } finally {
            clearTimeout(requestTimeout);
        }

        await new Promise(resolve => setTimeout(resolve, UPDATE_RECONNECT_INTERVAL_MS));
    }

    if (lastConnectionError) {
        console.error(`Gerät nach Firmwareupdate nicht erreichbar: ${lastConnectionError.message}`);
    }
    messageBox(
        "Update erfolgreich",
        "Das Gerät ist noch nicht erreichbar. Bitte öffne die Hauptseite manuell, sobald der Neustart abgeschlossen ist."
    );
}

// Shows a nessage box
function messageBox(title, text) {
    document.getElementById("message-box-title").textContent = title;
    document.getElementById("message-box-text").textContent = text;
    toggleModal("message-box");
}

// OTA update
document.getElementById("otaForm").addEventListener("submit", async function (event) {
    event.preventDefault();

    let fileInput = document.getElementById("firmwareFile");
    if (fileInput.files.length === 0) {
        messageBox("Fehler", "Bitte wähle zuerst eine Firmware-Datei aus.");
        return;
    }

    let formData = new FormData();
    formData.append("firmware", fileInput.files[0]);

    openModal("busy-box");

    try {
        let response = await fetch("/api/update", {
            method: "POST",
            body: formData
        });

        if (response.ok) {
            closeModal("busy-box");
            messageBox(
                "Update erfolgreich",
                "Die Firmware wurde aktualisiert. Das Gerät startet neu. Sobald es wieder erreichbar ist, wirst du automatisch zur Hauptseite geleitet."
            );
            void returnToMainPageAfterUpdate();
        } else {
            closeModal("busy-box");
            messageBox("Update fehlgeschlagen", "Die Firmware konnte nicht aktualisiert werden. Prüfe die Datei und versuche es erneut.");
        }
    } catch (error) {
        closeModal("busy-box");
        messageBox("Fehler", "Die Verbindung zum Gerät ist fehlgeschlagen. Prüfe die Verbindung und versuche es erneut.");
    }
});