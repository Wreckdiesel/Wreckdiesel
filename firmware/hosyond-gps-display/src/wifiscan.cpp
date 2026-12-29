#include "wifiscan.h"

#include <WiFi.h>

#include <cstdio>
#include <cstring>

namespace {

constexpr int kMaxNets = 12;

struct Net {
  char ssid[33];
  int rssi;
};

Net nets[kMaxNets];
int netCount = 0;
bool scanning = false;
bool started = false;

int scanBtnH(TFT_eSPI &tft) { return tft.height() >= 300 ? 24 : 20; }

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

int wifiPaneWidth(TFT_eSPI &tft) {
  if (tft.width() >= 400) {
    return 156;
  }
  if (tft.width() >= 300) {
    return 118;
  }
  return 92;
}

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

void wifiScanDraw(TFT_eSPI &tft) {
  const int pane = wifiPaneWidth(tft);
  const int btnH = scanBtnH(tft);
  tft.fillRect(0, 0, pane, tft.height(), 0x10A2);
  tft.drawFastVLine(pane - 1, 0, tft.height(), TFT_DARKGREY);

  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x10A2);
  tft.drawString("WIFI", pane / 2, 6, 2);

  const int btnY = 26;
  tft.fillRoundRect(6, btnY, pane - 12, btnH, 4, TFT_NAVY);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.drawString(scanning ? "WAIT" : "SCAN", pane / 2, btnY + btnH / 2, 2);

  int y = btnY + btnH + 8;
  tft.setTextDatum(TL_DATUM);
  if (scanning) {
    tft.setTextColor(TFT_CYAN, 0x10A2);
    tft.drawString("SCANNING", 6, y, 2);
    return;
  }
  if (netCount <= 0) {
    tft.setTextColor(TFT_ORANGE, 0x10A2);
    tft.drawString("NO NETS", 6, y, 2);
    return;
  }

  const int rowH = tft.height() >= 300 ? 28 : 22;
  const int maxRows = (tft.height() - y - 4) / rowH;
  const int rows = netCount < maxRows ? netCount : maxRows;
  for (int i = 0; i < rows; i++) {
    char ssid[33];
    strncpy(ssid, nets[i].ssid, sizeof(ssid) - 1);
    ssid[sizeof(ssid) - 1] = '\0';
    fitSsid(tft, ssid, pane - 12);
    tft.setTextColor(TFT_WHITE, 0x10A2);
    tft.drawString(ssid, 6, y, 2);
    char rssi[12];
    snprintf(rssi, sizeof(rssi), "%d dBm", nets[i].rssi);
    tft.setTextColor(TFT_CYAN, 0x10A2);
    tft.drawString(rssi, 6, y + 12, 1);
    y += rowH;
  }
}

bool wifiScanHitRescan(TFT_eSPI &tft, int x, int y) {
  const int pane = wifiPaneWidth(tft);
  const int btnH = scanBtnH(tft);
  return x >= 6 && x <= pane - 6 && y >= 26 && y <= 26 + btnH;
}
