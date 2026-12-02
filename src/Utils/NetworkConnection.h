#pragma once

#include <WiFi.h>

#if defined(BOARD_WT32_ETH01)
#include <ETH.h>
#endif

namespace NetworkConnection
{
    inline bool IsEthernetConnected()
    {
#if defined(BOARD_WT32_ETH01)
        return ETH.linkUp() && ETH.localIP() != IPAddress(0, 0, 0, 0);
#else
        return false;
#endif
    }

    inline bool IsWifiConnected()
    {
        return WiFi.status() == WL_CONNECTED;
    }

    inline bool IsConnected()
    {
        return IsEthernetConnected() || IsWifiConnected();
    }

    inline IPAddress LocalIP()
    {
        if (IsEthernetConnected())
        {
#if defined(BOARD_WT32_ETH01)
            return ETH.localIP();
#endif
        }
        if (IsWifiConnected())
        {
            return WiFi.localIP();
        }
        return WiFi.softAPIP();
    }

    inline const char *InterfaceName()
    {
        if (IsEthernetConnected())
        {
            return "Ethernet";
        }
        return "WLAN";
    }
}
