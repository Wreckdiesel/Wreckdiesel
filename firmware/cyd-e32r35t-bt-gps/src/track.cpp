#include "track.h"

#include <Arduino.h>
#include <SD.h>
#include <TinyGPSPlus.h>

#include <cmath>
#include <cstdio>

namespace {

constexpr size_t kMaxPoints = 800;
constexpr double kMinMoveM = 8.0;
constexpr uint32_t kMinIntervalMs = 2000;
constexpr char kCsvPath[] = "/track.csv";
constexpr char kGpxPath[] = "/track.gpx";

struct TrackPoint {
  int32_t latE7;
  int32_t lonE7;
};

TrackPoint points[kMaxPoints];
size_t count = 0;
size_t start = 0;
bool haveLast = false;
double lastLat = 0;
double lastLon = 0;
uint32_t lastAddMs = 0;

size_t slot(size_t index) { return (start + index) % kMaxPoints; }

void pushPoint(int32_t latE7, int32_t lonE7) {
  if (count < kMaxPoints) {
    points[slot(count)] = {latE7, lonE7};
    count++;
    return;
  }
  points[start] = {latE7, lonE7};
  start = (start + 1) % kMaxPoints;
}

void loadCsv() {
  if (!SD.exists(kCsvPath)) {
    return;
  }
  File file = SD.open(kCsvPath, FILE_READ);
  if (!file) {
    return;
  }
  char line[48];
  while (file.available()) {
    const size_t n = file.readBytesUntil('\n', line, sizeof(line) - 1);
    line[n] = '\0';
    if (n == 0 || line[0] == 'l') {
      continue;
    }
    double lat = 0;
    double lon = 0;
    if (sscanf(line, "%lf,%lf", &lat, &lon) != 2) {
      continue;
    }
    pushPoint(static_cast<int32_t>(lround(lat * 1e7)), static_cast<int32_t>(lround(lon * 1e7)));
    lastLat = lat;
    lastLon = lon;
    haveLast = true;
  }
  file.close();
}

bool writeCsv() {
  SD.remove(kCsvPath);
  File file = SD.open(kCsvPath, FILE_WRITE);
  if (!file) {
    return false;
  }
  file.println("lat,lon");
  for (size_t i = 0; i < count; i++) {
    double lat = 0;
    double lon = 0;
    trackPoint(i, lat, lon);
    file.printf("%.7f,%.7f\n", lat, lon);
  }
  file.close();
  return SD.exists(kCsvPath);
}

bool writeGpx() {
  SD.remove(kGpxPath);
  File file = SD.open(kGpxPath, FILE_WRITE);
  if (!file) {
    return false;
  }
  file.println("<?xml version=\"1.0\" encoding=\"UTF-8\"?>");
  file.println("<gpx version=\"1.1\" creator=\"cyd-e32r35t-bt-gps\">");
  file.println("<trk><name>CYD phone GPS track</name><trkseg>");
  for (size_t i = 0; i < count; i++) {
    double lat = 0;
    double lon = 0;
    trackPoint(i, lat, lon);
    file.printf("<trkpt lat=\"%.7f\" lon=\"%.7f\"></trkpt>\n", lat, lon);
  }
  file.println("</trkseg></trk></gpx>");
  file.close();
  return SD.exists(kGpxPath);
}

}  // namespace

void trackBegin(bool sdOk) {
  count = 0;
  start = 0;
  haveLast = false;
  if (sdOk) {
    loadCsv();
  }
}

void trackAdd(double lat, double lon, uint32_t nowMs) {
  if (haveLast) {
    const double moved = TinyGPSPlus::distanceBetween(lastLat, lastLon, lat, lon);
    if (moved < kMinMoveM && (nowMs - lastAddMs) < kMinIntervalMs) {
      return;
    }
    if (moved < 2.0) {
      return;
    }
  }

  pushPoint(static_cast<int32_t>(lround(lat * 1e7)), static_cast<int32_t>(lround(lon * 1e7)));
  lastLat = lat;
  lastLon = lon;
  haveLast = true;
  lastAddMs = nowMs;
}

size_t trackCount() { return count; }

bool trackPoint(size_t index, double &lat, double &lon) {
  if (index >= count) {
    return false;
  }
  const TrackPoint &p = points[slot(index)];
  lat = p.latE7 / 1e7;
  lon = p.lonE7 / 1e7;
  return true;
}

bool trackLast(double &lat, double &lon) {
  if (!haveLast) {
    return false;
  }
  lat = lastLat;
  lon = lastLon;
  return true;
}

TrackSaveResult trackSave(bool sdOk) {
  if (!sdOk) {
    return TrackSaveResult::NoCard;
  }
  if (count == 0) {
    return TrackSaveResult::Empty;
  }
  if (!writeCsv() || !writeGpx()) {
    return TrackSaveResult::Failed;
  }
  return TrackSaveResult::Saved;
}

const char *trackSaveText(TrackSaveResult result) {
  switch (result) {
    case TrackSaveResult::Saved:
      return "SAVED";
    case TrackSaveResult::NoCard:
      return "NO SD CARD";
    case TrackSaveResult::Empty:
      return "NO TRACK";
    case TrackSaveResult::Failed:
      return "SAVE FAILED";
  }
  return "SAVE FAILED";
}
