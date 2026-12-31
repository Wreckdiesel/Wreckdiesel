#pragma once

#include <cstddef>
#include <cstdint>

#include "gpsfix.h"

enum class LinkKind { None, ClassicSpp, BleNus, BleLns };
enum class LinkState { Idle, Scanning, Connecting, Connected, Streaming };

struct BtDevice {
  char name[24];
  char addr[18];
  LinkKind kind;
  int rssi;
};

void btBegin();
void btStartScan();
void btStopScan();
bool btScanning();
size_t btDeviceCount();
bool btDevice(size_t index, BtDevice &out);
bool btConnectIndex(size_t index);
void btDisconnect();
void btPoll();
LinkState btState();
LinkKind btKind();
const char *btPeerName();
const char *btStatusText();
int btReadByte();
bool btTakeLnsFix(GpsFix &fix);
