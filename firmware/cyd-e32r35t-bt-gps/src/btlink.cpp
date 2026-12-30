#include "btlink.h"

#include <BLEDevice.h>
#include <BluetoothSerial.h>
#include <Preferences.h>

#include <cstring>

namespace {

constexpr size_t kMaxDevices = 8;
constexpr size_t kRxCap = 1024;
constexpr uint32_t kScanMs = 8000;
constexpr uint32_t kReconnectMs = 8000;

BluetoothSerial serialBt;
Preferences prefs;

BtDevice devices[kMaxDevices];
size_t deviceCount = 0;
LinkState state = LinkState::Idle;
LinkKind kind = LinkKind::None;
char peerName[24] = "";
char statusText[28] = "NO PHONE";
uint32_t scanStartedMs = 0;
uint32_t lastReconnectMs = 0;
bool classicReady = false;
bool bleReady = false;
bool haveSaved = false;
BtDevice savedDevice;

uint8_t rxBuf[kRxCap];
volatile size_t rxHead = 0;
volatile size_t rxTail = 0;

GpsFix lnsFix;
volatile bool lnsPending = false;

BLEClient *bleClient = nullptr;
BLEAdvertisedDevice *bleTarget = nullptr;
bool bleConnecting = false;

BLEUUID kNusService("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
BLEUUID kNusTx("6E400003-B5A3-F393-E0A9-E50E24DCCA9E");
BLEUUID kLnsService("00001819-0000-1000-8000-00805F9B34FB");
BLEUUID kLnsLocSpeed("00002A67-0000-1000-8000-00805F9B34FB");

void setStatus(const char *text) {
  strncpy(statusText, text, sizeof(statusText) - 1);
  statusText[sizeof(statusText) - 1] = '\0';
}

void pushByte(uint8_t b) {
  const size_t next = (rxHead + 1) % kRxCap;
  if (next == rxTail) {
    return;
  }
  rxBuf[rxHead] = b;
  rxHead = next;
}

void pushBytes(const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    pushByte(data[i]);
  }
}

bool sameAddr(const char *a, const char *b) { return strcasecmp(a, b) == 0; }

void addDevice(const char *name, const char *addr, LinkKind deviceKind, int rssi) {
  if (addr == nullptr || addr[0] == '\0') {
    return;
  }
  for (size_t i = 0; i < deviceCount; i++) {
    if (sameAddr(devices[i].addr, addr)) {
      if (name && name[0] && devices[i].name[0] == '\0') {
        strncpy(devices[i].name, name, sizeof(devices[i].name) - 1);
      }
      if (deviceKind != LinkKind::None) {
        devices[i].kind = deviceKind;
      }
      devices[i].rssi = rssi;
      return;
    }
  }
  if (deviceCount >= kMaxDevices) {
    return;
  }
  BtDevice &d = devices[deviceCount++];
  memset(&d, 0, sizeof(d));
  strncpy(d.addr, addr, sizeof(d.addr) - 1);
  if (name && name[0]) {
    strncpy(d.name, name, sizeof(d.name) - 1);
  } else {
    strncpy(d.name, addr, sizeof(d.name) - 1);
  }
  d.kind = deviceKind;
  d.rssi = rssi;
}

void savePeer(const BtDevice &device) {
  prefs.begin("cydbtgps", false);
  prefs.putString("name", device.name);
  prefs.putString("addr", device.addr);
  prefs.putUChar("kind", static_cast<uint8_t>(device.kind));
  prefs.end();
  savedDevice = device;
  haveSaved = true;
}

void loadPeer() {
  prefs.begin("cydbtgps", true);
  const String addr = prefs.getString("addr", "");
  const String name = prefs.getString("name", "");
  const uint8_t storedKind = prefs.getUChar("kind", 0);
  prefs.end();
  if (addr.length() < 11) {
    haveSaved = false;
    return;
  }
  memset(&savedDevice, 0, sizeof(savedDevice));
  strncpy(savedDevice.addr, addr.c_str(), sizeof(savedDevice.addr) - 1);
  strncpy(savedDevice.name, name.c_str(), sizeof(savedDevice.name) - 1);
  savedDevice.kind = static_cast<LinkKind>(storedKind);
  haveSaved = savedDevice.kind != LinkKind::None;
}

int32_t readS24(const uint8_t *data) {
  int32_t value = data[0] | (data[1] << 8) | (data[2] << 16);
  if (value & 0x800000) {
    value |= ~0xFFFFFF;
  }
  return value;
}

bool parseLns(const uint8_t *data, size_t len, GpsFix &fix) {
  if (len < 2) {
    return false;
  }
  const uint16_t flags = static_cast<uint16_t>(data[0] | (data[1] << 8));
  size_t offset = 2;
  fix = GpsFix{};
  fix.updatedMs = millis();

  if (flags & (1 << 0)) {
    if (offset + 2 > len) {
      return false;
    }
    const uint16_t speedCms = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
    offset += 2;
    fix.mph = (speedCms / 100.0) * 2.23693629;
  }
  if (flags & (1 << 1)) {
    if (offset + 3 > len) {
      return false;
    }
    offset += 3;
  }
  const uint8_t positionStatus = (flags >> 7) & 0x03;
  if (flags & (1 << 2)) {
    if (offset + 8 > len) {
      return false;
    }
    int32_t latE7 = 0;
    int32_t lonE7 = 0;
    memcpy(&latE7, data + offset, 4);
    memcpy(&lonE7, data + offset + 4, 4);
    offset += 8;
    fix.lat = latE7 / 1e7;
    fix.lon = lonE7 / 1e7;
    fix.valid = positionStatus == 1 || positionStatus == 2;
  }
  if (flags & (1 << 3)) {
    if (offset + 3 > len) {
      return false;
    }
    fix.altitudeM = readS24(data + offset) / 100.0;
    offset += 3;
  }
  if (flags & (1 << 4)) {
    if (offset + 2 > len) {
      return false;
    }
    const uint16_t heading = static_cast<uint16_t>(data[offset] | (data[offset + 1] << 8));
    offset += 2;
    fix.heading = heading / 100.0;
  }
  if (flags & (1 << 5)) {
    if (offset + 1 > len) {
      return false;
    }
    offset += 1;
  }
  return fix.valid || (flags & (1 << 0)) || (flags & (1 << 3));
}

void onNusNotify(BLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
  pushBytes(data, len);
}

void onLnsNotify(BLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
  GpsFix parsed;
  if (parseLns(data, len, parsed)) {
    lnsFix = parsed;
    lnsPending = true;
  }
}

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertised) override {
    LinkKind found = LinkKind::None;
    if (advertised.haveServiceUUID()) {
      if (advertised.isAdvertisingService(kNusService)) {
        found = LinkKind::BleNus;
      } else if (advertised.isAdvertisingService(kLnsService)) {
        found = LinkKind::BleLns;
      }
    }
    const char *name = advertised.haveName() ? advertised.getName().c_str() : "";
    if (found == LinkKind::None && name[0]) {
      if (strcasecmp(name, "ShareGPS") == 0) {
        found = LinkKind::BleNus;
      }
    }
    if (found == LinkKind::None) {
      return;
    }
    addDevice(name, advertised.getAddress().toString().c_str(), found, advertised.getRSSI());
  }
};

ScanCallbacks scanCallbacks;

class ClientCallbacks : public BLEClientCallbacks {
  void onConnect(BLEClient *) override {}
  void onDisconnect(BLEClient *) override {
    if (kind == LinkKind::BleNus || kind == LinkKind::BleLns) {
      state = LinkState::Idle;
      kind = LinkKind::None;
      setStatus("NO PHONE");
    }
  }
};

ClientCallbacks clientCallbacks;

void classicScanCb(BTAdvertisedDevice *device) {
  if (device == nullptr) {
    return;
  }
  addDevice(device->getName().c_str(), device->getAddress().toString().c_str(), LinkKind::ClassicSpp,
            device->haveRSSI() ? device->getRSSI() : 0);
}

bool connectClassic(const BtDevice &device) {
  setStatus("CONNECTING");
  state = LinkState::Connecting;
  uint8_t mac[6] = {0};
  if (sscanf(device.addr, "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &mac[0], &mac[1], &mac[2], &mac[3],
             &mac[4], &mac[5]) != 6) {
    setStatus("BAD ADDRESS");
    state = LinkState::Idle;
    return false;
  }
  if (!serialBt.connect(mac)) {
    setStatus("CONNECT FAIL");
    state = LinkState::Idle;
    return false;
  }
  kind = LinkKind::ClassicSpp;
  state = LinkState::Connected;
  strncpy(peerName, device.name, sizeof(peerName) - 1);
  setStatus("CONNECTED");
  savePeer(device);
  return true;
}

bool connectBle(const BtDevice &device) {
  setStatus("CONNECTING");
  state = LinkState::Connecting;
  if (bleClient == nullptr) {
    bleClient = BLEDevice::createClient();
    bleClient->setClientCallbacks(&clientCallbacks);
  }
  BLEAddress address(device.addr);
  if (!bleClient->connect(address)) {
    setStatus("CONNECT FAIL");
    state = LinkState::Idle;
    return false;
  }
  bleClient->setMTU(185);

  if (device.kind == LinkKind::BleNus) {
    BLERemoteService *service = bleClient->getService(kNusService);
    if (service == nullptr) {
      bleClient->disconnect();
      setStatus("NO NUS");
      state = LinkState::Idle;
      return false;
    }
    BLERemoteCharacteristic *tx = service->getCharacteristic(kNusTx);
    if (tx == nullptr || !tx->canNotify()) {
      bleClient->disconnect();
      setStatus("NO NMEA TX");
      state = LinkState::Idle;
      return false;
    }
    tx->registerForNotify(onNusNotify);
  } else {
    BLERemoteService *service = bleClient->getService(kLnsService);
    if (service == nullptr) {
      bleClient->disconnect();
      setStatus("NO LNS");
      state = LinkState::Idle;
      return false;
    }
    BLERemoteCharacteristic *loc = service->getCharacteristic(kLnsLocSpeed);
    if (loc == nullptr || !loc->canNotify()) {
      bleClient->disconnect();
      setStatus("NO LOCATION");
      state = LinkState::Idle;
      return false;
    }
    loc->registerForNotify(onLnsNotify);
  }

  kind = device.kind;
  state = LinkState::Connected;
  strncpy(peerName, device.name, sizeof(peerName) - 1);
  setStatus("CONNECTED");
  savePeer(device);
  return true;
}

void finishScan() {
  if (bleReady) {
    BLEDevice::getScan()->stop();
  }
  if (classicReady) {
    serialBt.discoverAsyncStop();
  }
  if (state == LinkState::Scanning) {
    state = (kind == LinkKind::None) ? LinkState::Idle : LinkState::Connected;
    setStatus(kind == LinkKind::None ? "NO PHONE" : "CONNECTED");
  }
}

}  // namespace

void btBegin() {
  loadPeer();
  classicReady = serialBt.begin("CYD-GPS", true);
  BLEDevice::init("");
  BLEDevice::setMTU(185);
  bleReady = true;
  BLEScan *scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&scanCallbacks, false);
  scan->setActiveScan(true);
  scan->setInterval(80);
  scan->setWindow(40);
  setStatus(haveSaved ? "RECONNECT" : "NO PHONE");
}

void btStartScan() {
  if (state == LinkState::Connected || state == LinkState::Streaming) {
    btDisconnect();
  }
  deviceCount = 0;
  state = LinkState::Scanning;
  scanStartedMs = millis();
  setStatus("SCANNING");
  if (classicReady) {
    serialBt.discoverAsync(classicScanCb, kScanMs);
  }
  if (bleReady) {
    BLEDevice::getScan()->start(kScanMs / 1000, nullptr, false);
  }
}

void btStopScan() { finishScan(); }

bool btScanning() { return state == LinkState::Scanning; }

size_t btDeviceCount() { return deviceCount; }

bool btDevice(size_t index, BtDevice &out) {
  if (index >= deviceCount) {
    return false;
  }
  out = devices[index];
  return true;
}

bool btConnectIndex(size_t index) {
  BtDevice device;
  if (!btDevice(index, device)) {
    return false;
  }
  finishScan();
  if (device.kind == LinkKind::ClassicSpp) {
    return connectClassic(device);
  }
  return connectBle(device);
}

void btDisconnect() {
  if (kind == LinkKind::ClassicSpp && serialBt.connected()) {
    serialBt.disconnect();
  }
  if ((kind == LinkKind::BleNus || kind == LinkKind::BleLns) && bleClient && bleClient->isConnected()) {
    bleClient->disconnect();
  }
  kind = LinkKind::None;
  state = LinkState::Idle;
  peerName[0] = '\0';
  setStatus("NO PHONE");
}

void btPoll() {
  if (state == LinkState::Scanning && (millis() - scanStartedMs) > (kScanMs + 500)) {
    finishScan();
  }

  if (kind == LinkKind::ClassicSpp) {
    if (!serialBt.connected()) {
      kind = LinkKind::None;
      state = LinkState::Idle;
      setStatus("NO PHONE");
    } else {
      while (serialBt.available() > 0) {
        pushByte(static_cast<uint8_t>(serialBt.read()));
      }
      if (state == LinkState::Connected) {
        state = LinkState::Streaming;
        setStatus("STREAMING");
      }
    }
  }

  if ((kind == LinkKind::BleNus || kind == LinkKind::BleLns) && bleClient && !bleClient->isConnected()) {
    kind = LinkKind::None;
    state = LinkState::Idle;
    setStatus("NO PHONE");
  }

  if (kind == LinkKind::BleNus && state == LinkState::Connected) {
    state = LinkState::Streaming;
    setStatus("STREAMING");
  }
  if (kind == LinkKind::BleLns && lnsPending && state == LinkState::Connected) {
    state = LinkState::Streaming;
    setStatus("STREAMING");
  }

  if (haveSaved && kind == LinkKind::None && state == LinkState::Idle &&
      (millis() - lastReconnectMs) > kReconnectMs) {
    lastReconnectMs = millis();
    if (savedDevice.kind == LinkKind::ClassicSpp) {
      connectClassic(savedDevice);
    } else if (savedDevice.kind == LinkKind::BleNus || savedDevice.kind == LinkKind::BleLns) {
      connectBle(savedDevice);
    }
  }
}

LinkState btState() { return state; }

LinkKind btKind() { return kind; }

const char *btPeerName() { return peerName; }

const char *btStatusText() { return statusText; }

int btReadByte() {
  if (rxTail == rxHead) {
    return -1;
  }
  const uint8_t b = rxBuf[rxTail];
  rxTail = (rxTail + 1) % kRxCap;
  return b;
}

bool btTakeLnsFix(GpsFix &fix) {
  if (!lnsPending) {
    return false;
  }
  fix = lnsFix;
  lnsPending = false;
  return true;
}
