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
            messageBox("Update erfolgreich", "Die Firmware wurde aktualisiert. Das Gerät startet jetzt neu.");
        } else {
            closeModal("busy-box");
            messageBox("Update fehlgeschlagen", "Die Firmware konnte nicht aktualisiert werden. Prüfe die Datei und versuche es erneut.");
        }
    } catch (error) {
        closeModal("busy-box");
        messageBox("Fehler", "Die Verbindung zum Gerät ist fehlgeschlagen. Prüfe die Verbindung und versuche es erneut.");
    }
});