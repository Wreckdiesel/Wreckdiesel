#include "wifiscan.h"

#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "theme.h"

namespace {

constexpr int kMaxNets = 16;

struct Net {
  char ssid[33];
  int rssi;
};

Net nets[kMaxNets];
int netCount = 0;
bool scanning = false;
bool started = false;

int buttonH(TFT_eSPI &tft) { return tft.height() >= 300 ? 28 : 24; }
int buttonY(TFT_eSPI &tft) { return tft.height() - buttonH(tft) - 8; }
int buttonW(TFT_eSPI &tft) { return (tft.width() - 24 - 8) / 2; }

void sortNets() {
  for (int i = 0; i < netCount; i++) {
    for (int j = i + 1; j < netCount; j++) {
      if (nets[j].rssi > nets[i].rssi) {
        const Net tmp = nets[i];
        nets[i] = nets[j];
        nets[j] = tmp;
      }
    }
  }
}

void copyResults(int found) {
  netCount = 0;
  if (found <= 0) {
    return;
  }
  for (int i = 0; i < found && netCount < kMaxNets; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) {
      strncpy(nets[netCount].ssid, "(hidden)", sizeof(nets[netCount].ssid) - 1);
    } else {
      strncpy(nets[netCount].ssid, ssid.c_str(), sizeof(nets[netCount].ssid) - 1);
    }
    nets[netCount].ssid[sizeof(nets[netCount].ssid) - 1] = '\0';
    nets[netCount].rssi = WiFi.RSSI(i);
    netCount++;
  }
  sortNets();
}

void fitSsid(TFT_eSPI &tft, char *text, int maxW) {
  while (text[0] != '\0' && tft.textWidth(text, 2) > maxW) {
    const size_t n = strlen(text);
    if (n <= 1) {
      text[0] = '\0';
      return;
    }
    text[n - 1] = '\0';
  }
}

}  // namespace

void wifiScanBegin() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true, true);
  started = true;
  wifiScanStart();
}

void wifiScanStart() {
  if (!started) {
    wifiScanBegin();
    return;
  }
  if (scanning) {
    return;
  }
  scanning = true;
  WiFi.scanDelete();
  WiFi.scanNetworks(true, true);
}

bool wifiScanPoll() {
  if (!scanning) {
    return false;
  }
  const int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) {
    return false;
  }
  scanning = false;
  copyResults(found);
  WiFi.scanDelete();
  return true;
}

bool wifiScanBusy() { return scanning; }

void wifiScanDraw(TFT_eSPI &tft, uint8_t themeIndex) {
  const Theme &theme = themeAt(themeIndex);
  tft.fillScreen(theme.bg);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(theme.fg, theme.bg);
  tft.drawString("WIFI", tft.width() / 2, 6, tft.height() >= 300 ? 4 : 2);

  const int listTop = tft.height() >= 300 ? 40 : 30;
  const int listBottom = buttonY(tft) - 6;
  tft.setTextDatum(TL_DATUM);
  if (scanning) {
    tft.setTextColor(TFT_CYAN, theme.bg);
    tft.drawString("SCANNING", 12, listTop, 2);
  } else if (netCount <= 0) {
    tft.setTextColor(TFT_ORANGE, theme.bg);
    tft.drawString("NO NETS", 12, listTop, 2);
  } else {
    const int rowH = tft.height() >= 300 ? 28 : 22;
    const int maxRows = (listBottom - listTop) / rowH;
    const int rows = netCount < maxRows ? netCount : maxRows;
    int y = listTop;
    for (int i = 0; i < rows; i++) {
      char ssid[33];
      strncpy(ssid, nets[i].ssid, sizeof(ssid) - 1);
      ssid[sizeof(ssid) - 1] = '\0';
      fitSsid(tft, ssid, tft.width() - 96);
      tft.setTextColor(theme.fg, theme.bg);
      tft.drawString(ssid, 12, y, 2);
      char rssi[16];
      snprintf(rssi, sizeof(rssi), "%d dBm", nets[i].rssi);
      tft.setTextDatum(TR_DATUM);
      tft.setTextColor(TFT_CYAN, theme.bg);
      tft.drawString(rssi, tft.width() - 12, y, 2);
      tft.setTextDatum(TL_DATUM);
      y += rowH;
    }
  }

  const int y = buttonY(tft);
  const int h = buttonH(tft);
  const int w = buttonW(tft);
  tft.fillRoundRect(12, y, w, h, 4, TFT_NAVY);
  tft.fillRoundRect(12 + w + 8, y, w, h, 4, theme.accent);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString(scanning ? "WAIT" : "SCAN", 12 + w / 2, y + h / 2, 2);
  tft.setTextColor(theme.bg, theme.accent);
  tft.drawString("BACK", 12 + w + 8 + w / 2, y + h / 2, 2);
}

bool wifiScanHitScan(TFT_eSPI &tft, int x, int y) {
  const int by = buttonY(tft);
  const int h = buttonH(tft);
  const int w = buttonW(tft);
  return x >= 12 && x <= 12 + w && y >= by && y <= by + h;
}

bool wifiScanHitBack(TFT_eSPI &tft, int x, int y) {
  const int by = buttonY(tft);
  const int h = buttonH(tft);
  const int w = buttonW(tft);
  const int bx = 12 + w + 8;
  return x >= bx && x <= bx + w && y >= by && y <= by + h;
}
