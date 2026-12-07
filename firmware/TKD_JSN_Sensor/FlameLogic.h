#pragma once
#include <stdint.h>

// Logika waktu dipisahkan agar bisa diverifikasi tanpa perangkat ESP32.
struct FlameHold {
  bool active = false;
  uint32_t lastActive = 0;
  bool update(uint32_t now, bool levelActive, bool pulse, uint32_t holdMs) {
    if (levelActive || pulse) { active = true; lastActive = now; }
    else if (active && uint32_t(now - lastActive) >= holdMs) active = false;
    return active;
  }
  void reset() { active = false; }
};

// Hasil uji dua kondisi; tidak menganggap HIGH atau LOW pasti berarti api.
inline int dominantFlameLevel(uint32_t low, uint32_t high) {
  uint64_t total = uint64_t(low) + high;
  if (total < 20) return -1;
  if (uint64_t(low) * 100 >= total * 95) return 0;
  if (uint64_t(high) * 100 >= total * 95) return 1;
  return -1;
}

// Evaluasi kondisi pemicu (uji C) setelah baseline B stabil.
// Mendukung deteksi api jarak dekat (dominan >=95%) maupun kedipan api jarak jauh
// di ambang komparator (>=3 pulsa valid atau >=10% sampel pada level lawan baseline).
inline int triggeredFlameLevel(int baselineLevel, uint32_t lowSamples, uint32_t highSamples,
                               uint32_t lowPulsesDelta, uint32_t highPulsesDelta) {
  if (baselineLevel != 0 && baselineLevel != 1) return -1;
  uint64_t total = uint64_t(lowSamples) + highSamples;
  if (total < 20) return -1;
  int dom = dominantFlameLevel(lowSamples, highSamples);
  if (dom >= 0 && dom != baselineLevel) return dom;
  int target = 1 - baselineLevel;
  uint32_t targetSamples = (target == 0) ? lowSamples : highSamples;
  uint32_t targetPulses = (target == 0) ? lowPulsesDelta : highPulsesDelta;
  if (targetPulses >= 3 || uint64_t(targetSamples) * 100 >= total * 10) return target;
  return -1;
}

// Kekuatan sinyal IR per channel searah polaritas aktif (0..4095).
// Jika aktif HIGH (umum di modul 5-ch), ADC lebih besar = IR lebih kuat.
// Jika aktif LOW, ADC lebih kecil = IR lebih kuat (dibalik terhadap 4095).
inline uint16_t flameChannelStrength(uint16_t adc, int activeLevel) {
  uint16_t clamped = adc > 4095 ? 4095 : adc;
  return (activeLevel == 1) ? clamped : uint16_t(4095 - clamped);
}

// Menentukan zona arah api dominan (1..5) berdasarkan bitmask D1..D5 yang aktif
// dan nilai analog A1..A5. Mengembalikan 0 jika tidak ada channel aktif.
// Pada kondisi seri tepat sama, pilih channel yang lebih dekat ke tengah (indeks 2).
inline uint8_t dominantFlameZone(uint8_t activeMask, const uint16_t flameA[5], int activeLevel) {
  uint8_t masked = activeMask & 0x1F;
  if (masked == 0) return 0;

  uint8_t bestZone = 0;
  uint16_t bestStrength = 0;
  int bestCenterDist = 99;

  for (int i = 0; i < 5; i++) {
    if ((masked & (1u << i)) == 0) continue;
    uint16_t strength = flameChannelStrength(flameA[i], activeLevel);
    int dist = (i > 2) ? (i - 2) : (2 - i);
    if (bestZone == 0 || strength > bestStrength ||
        (strength == bestStrength && dist < bestCenterDist)) {
      bestZone = uint8_t(i + 1);
      bestStrength = strength;
      bestCenterDist = dist;
    }
  }
  return bestZone;
}

inline const char* flameZoneName(uint8_t zone) {
  switch (zone) {
    case 1: return "D1 KIRI JAUH";
    case 2: return "D2 KIRI";
    case 3: return "D3 TENGAH";
    case 4: return "D4 KANAN";
    case 5: return "D5 KANAN JAUH";
    default: return "TIDAK ADA";
  }
}

// Label singkat (<= 8 karakter) agar pas di layar OLED 128x64.
inline const char* flameZoneShort(uint8_t zone) {
  switch (zone) {
    case 1: return "D1-KRJH";
    case 2: return "D2-KIRI";
    case 3: return "D3-TGH";
    case 4: return "D4-KNN";
    case 5: return "D5-KNJH";
    default: return "TIDAK";
  }
}

