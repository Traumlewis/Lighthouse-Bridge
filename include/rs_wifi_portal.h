#pragma once
#include <WiFiManager.h>
// Preserve the pinned vendor root's captive redirect and access timestamp.
class PortalWifiManager : public WiFiManager {
public:
  bool beginCustomRoot() {
    if (captivePortal()) return false;
    handleRequest();
    return true;
  }

  void sendAsset(const char* type, const unsigned char* content, size_t size) {
    server->sendHeader("Cache-Control", "no-store");
    server->sendHeader("Content-Encoding", "gzip");
    server->sendHeader("X-Content-Type-Options", "nosniff");
    server->send_P(200, type, reinterpret_cast<const char*>(content), size);
  }
};
// Local assets only. Public setup HTML contains the broadcast SSID, never credentials.
constexpr char kRsWifiPortalHead[] = R"LHHEAD(<meta name="color-scheme" content="dark"><link rel="stylesheet" href="/wifi-portal.css"><script src="/wifi-portal.js" defer></script>)LHHEAD";
constexpr char kRsWifiPortalPage[] = R"LHPAGE(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Lighthouse Bridge · Wi-Fi setup</title>%PORTAL_HEAD%</head><body><main class="wrap"><header class="portal-header"><div class="portal-brand"><span class="portal-mark" aria-hidden="true">%PORTAL_LOGO%</span><span>Lighthouse Bridge</span></div><select class="portal-language" id="portal-language" aria-label="Language"><option value="en">English</option><option value="de">Deutsch</option></select></header><h1 data-copy="title">Choose your connection.</h1><p class="portal-intro" data-copy="intro">Connect the bridge to your home Wi-Fi or use it directly without a router.</p><div class="portal-ssid"><span data-copy="ssid">Setup Wi-Fi</span><code id="setup-ssid">%SSID%</code></div><div class="portal-modes"><form action="/wifi" method="get"><button class="mode-card" type="submit"><span class="mode-icon" aria-hidden="true">⌂</span><span class="mode-copy"><span class="mode-title" data-copy="home">Home Wi-Fi</span><span class="mode-description" data-copy="homeHelp">For Alexa, Matter and your home network.</span></span><span class="mode-arrow" aria-hidden="true">→</span></button></form><form action="/local" method="get"><button class="mode-card" type="submit"><span class="mode-icon" aria-hidden="true">↔</span><span class="mode-copy"><span class="mode-title">Local Mode</span><span class="mode-description" data-copy="localHelp">Connect directly to the bridge, without a router.</span></span><span class="mode-arrow" aria-hidden="true">→</span></button></form></div><div class="portal-secondary"><form action="/info" method="get"><button type="submit" data-copy="info">Device info</button></form><form action="/exit" method="get"><button type="submit" data-copy="exit">Leave setup</button></form></div><p class="portal-note" data-copy="note">Your station assignments and existing Matter pairings stay saved.</p></main></body></html>)LHPAGE";
