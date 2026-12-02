#include <Arduino.h>
#include <ArduinoJson.h>
#include "../../Configuration/Constants.h"
#include "../../Configuration/Settings.h"
#include "../Logger/Logger.h"
#include "WifiConnection.h"
#include "CaptivePortal.h"
#include "WebServer.h"
#include "WifiManager.h"
#include "../../Utils/NetworkConnection.h"

#if defined(BOARD_WT32_ETH01)
namespace
{
    bool gEthernetWasConnected = false;
    bool gWifiFallbackAttempted = false;

    bool StartEthernet()
    {
        Logger::Info("Starting Ethernet (WT32-ETH01 LAN8720)");
        if (!ETH.begin())
        {
            Logger::Error("Failed to start Ethernet");
            return false;
        }

        ETH.setHostname(Settings::Instance()->DeviceName.c_str());
        const uint32_t startTimeMs = millis();
        while (!NetworkConnection::IsEthernetConnected() &&
               millis() - startTimeMs < Constants::Ethernet::ConnectionTimeoutMs)
        {
            delay(100);
        }

        if (!NetworkConnection::IsEthernetConnected())
        {
            Logger::Warning("Ethernet did not obtain an IP address; trying WiFi fallback");
            return false;
        }

        Logger::Info("Ethernet connected; IP address: %s",
                     NetworkConnection::LocalIP().toString().c_str());
        WifiConnection::StartMdns();
        return true;
    }
}
#endif

WifiManager *WifiManager::Instance()
{
    static WifiManager instance;
    return &instance;
}

void WifiManager::Start()
{
    Logger::Info("Starting network manager");

#if defined(BOARD_WT32_ETH01)
    bool isConnected = StartEthernet();
    if (!isConnected)
    {
        gWifiFallbackAttempted = true;
        if (Settings::Instance()->WifiSsid.length() > 0)
        {
            isConnected = ConnectToWifiNetwork();
        }
        if (!isConnected)
        {
            StartCaptivePortal();
        }
    }
    else
    {
        gEthernetWasConnected = true;
    }
#else
    bool isConnected = false;
    if (Settings::Instance()->WifiSsid.length() > 0)
    {
        isConnected = ConnectToWifiNetwork();
    }

    if (!isConnected)
    {
        StartCaptivePortal();
    }
#endif

    // Start the web server
    WebServer::Instance()->Init();
}

// Starts the captive portal
void WifiManager::StartCaptivePortal()
{
    Logger::Info("Starting captive portal");

    CaptivePortal::Start();
}

// Connects to a known WiFi network
bool WifiManager::ConnectToWifiNetwork()
{
    Logger::Info("Connecting to configured WiFi network");
    
    WifiConnection::Connect(Settings::Instance()->WifiSsid, Settings::Instance()->WifiPassword);

    // Wait for connection
    uint32_t startTimeMs = millis();
    while (!WifiConnection::IsConnected())
    {
        delay(100);
        if (millis() - startTimeMs > Constants::WiFi::ConnectionTimeoutMs)
        {
            WifiConnection::Disconnect();
            Logger::Error(" -> Failed to connect to WiFi network");
            return false;
        }
    }

    Logger::Trace(" -> WiFi connection established");
    return true;
}

// Cyclic processing
void WifiManager::Update()
{
#if defined(BOARD_WT32_ETH01)
    const bool ethernetConnected = NetworkConnection::IsEthernetConnected();
    if (ethernetConnected && !gEthernetWasConnected)
    {
        Logger::Info("Ethernet connected; IP address: %s",
                     NetworkConnection::LocalIP().toString().c_str());
        WifiConnection::StartMdns();
    }
    else if (!ethernetConnected && gEthernetWasConnected && !WifiConnection::IsConnected())
    {
        WifiConnection::StopMdns();
    }
    gEthernetWasConnected = ethernetConnected;

    if (!ethernetConnected && !WifiConnection::IsConnected() && !gWifiFallbackAttempted)
    {
        gWifiFallbackAttempted = true;
        if (Settings::Instance()->WifiSsid.length() > 0)
        {
            Logger::Warning("Ethernet is unavailable; starting WiFi fallback");
            WifiConnection::Connect(Settings::Instance()->WifiSsid, Settings::Instance()->WifiPassword);
        }
        else
        {
            StartCaptivePortal();
        }
    }
#endif

    CaptivePortal::Update();

    // If the captive portal has been running for a while without any activity, restart the ESP32
    if (CaptivePortal::GetUptime() > Constants::WiFi::CaptivePortalTimeoutS * 1000)
    {
        if(!WebServer::Instance()->HadActivity())
        {
            Logger::Error("Captive portal timeout reached, restarting ESP32");
            ESP.restart();
        } 
    }
}