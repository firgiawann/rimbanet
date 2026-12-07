#include "../FlameLogic.h"
#include <cassert>
#include <cstdio>
int main() {
  FlameHold f;
  assert(!f.update(0, false, false, 2000));
  assert(f.update(10, true, false, 2000));
  assert(f.update(2009, false, false, 2000));
  assert(!f.update(2010, false, false, 2000));
  assert(f.update(3000, false, true, 2000));
  assert(f.update(4000, false, true, 2000));
  assert(!f.update(6000, false, false, 2000));
  f.reset();
  assert(!f.active);
  assert(f.update(UINT32_MAX - 999, true, false, 2000));
  assert(f.update(999, false, false, 2000));
  assert(!f.update(1000, false, false, 2000));
  assert(dominantFlameLevel(0, 0) == -1);
  assert(dominantFlameLevel(0, 19) == -1);
  assert(dominantFlameLevel(95, 5) == 0);
  assert(dominantFlameLevel(5, 95) == 1);
  assert(dominantFlameLevel(50, 50) == -1);
  // Uji deteksi pemicu jarak dekat (dominan >=95%) dan kedipan jarak jauh (>=3 pulsa atau >=10% sampel)
  assert(triggeredFlameLevel(-1, 95, 5, 0, 0) == -1);
  assert(triggeredFlameLevel(1, 98, 2, 1, 0) == 0);   // baseline HIGH(1), api dekat LOW(0) stabil
  assert(triggeredFlameLevel(1, 5, 495, 4, 0) == 0);  // baseline HIGH(1), api jauh berkedip 4 pulsa LOW
  assert(triggeredFlameLevel(1, 60, 440, 1, 0) == 0); // baseline HIGH(1), api jauh >=10% sampel LOW
  assert(triggeredFlameLevel(1, 2, 498, 1, 0) == -1); // noise tunggal (<3 pulsa dan <10% sampel) ditolak
  assert(triggeredFlameLevel(0, 490, 10, 0, 3) == 1); // baseline LOW(0), api jauh berkedip 3 pulsa HIGH

  // Uji fungsi 5-channel (flameChannelStrength, dominantFlameZone, label zona)
  assert(flameChannelStrength(3000, 1) == 3000);
  assert(flameChannelStrength(3000, 0) == 1095);
  assert(flameChannelStrength(5000, 1) == 4095);
  assert(flameChannelStrength(5000, 0) == 0);

  const uint16_t aZero[5] = {100, 200, 300, 200, 100};
  assert(dominantFlameZone(0, aZero, 1) == 0);
  assert(dominantFlameZone(0b00001, aZero, 1) == 1); // hanya D1 aktif

  // Multi-channel aktif polaritas HIGH: pemenang nilai analog terbesar (D4 = 3800)
  const uint16_t aHigh[5] = {200, 1500, 2200, 3800, 100};
  assert(dominantFlameZone(0b01110, aHigh, 1) == 4);

  // Multi-channel aktif polaritas LOW: pemenang analog terkecil (D2 = 400 -> strength 3695)
  const uint16_t aLow[5] = {3900, 400, 1200, 2900, 3950};
  assert(dominantFlameZone(0b01110, aLow, 0) == 2);

  // Tie-break: kekuatan identik antara D1 (dist=2) dan D3 (dist=0) -> pilih D3 (tengah)
  const uint16_t aTie[5] = {3000, 100, 3000, 100, 3000};
  assert(dominantFlameZone(0b10101, aTie, 1) == 3);

  assert(flameZoneName(0)[0] == 'T');
  assert(flameZoneName(3)[3] == 'T');
  assert(flameZoneShort(5)[0] == 'D');
  puts("PASS: flame hold, retrigger, rollover, two-condition dominance, distant flicker, 5-channel zone logic");
}
