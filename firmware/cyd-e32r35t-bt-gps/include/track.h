#pragma once

#include <cstddef>
#include <cstdint>

enum class TrackSaveResult { Saved, NoCard, Empty, Failed };

void trackBegin(bool sdOk);
void trackAdd(double lat, double lon, uint32_t nowMs);
size_t trackCount();
bool trackPoint(size_t index, double &lat, double &lon);
bool trackLast(double &lat, double &lon);
TrackSaveResult trackSave(bool sdOk);
const char *trackSaveText(TrackSaveResult result);
