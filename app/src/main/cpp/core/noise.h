#pragma once
// Gradient (Perlin) noise, fBm, ridged noise and Worley noise used by the
// procedural planet generators. All functions are deterministic and seedable.
#include <cmath>
#include <cstdint>

namespace sg {

inline uint32_t ihash3(int x, int y, int z, uint32_t seed) {
  uint32_t h = seed * 747796405u + 2891336453u;
  h ^= (uint32_t)x * 374761393u;
  h = (h ^ (h >> 15)) * 2246822519u;
  h ^= (uint32_t)y * 668265263u;
  h = (h ^ (h >> 13)) * 3266489917u;
  h ^= (uint32_t)z * 2147483629u;
  h = (h ^ (h >> 16)) * 2654435761u;
  return h ^ (h >> 15);
}

inline float noiseFade(float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); }

inline float noiseGrad(uint32_t h, float x, float y, float z) {
  h &= 15u;
  float u = h < 8u ? x : y;
  float v = h < 4u ? y : ((h == 12u || h == 14u) ? x : z);
  return ((h & 1u) ? -u : u) + ((h & 2u) ? -v : v);
}

// Classic 3D gradient noise, output roughly in [-1, 1].
inline float perlin3(float x, float y, float z, uint32_t seed) {
  float fx = std::floor(x), fy = std::floor(y), fz = std::floor(z);
  int xi = (int)fx, yi = (int)fy, zi = (int)fz;
  float xf = x - fx, yf = y - fy, zf = z - fz;
  float u = noiseFade(xf), v = noiseFade(yf), w = noiseFade(zf);
  float n000 = noiseGrad(ihash3(xi, yi, zi, seed), xf, yf, zf);
  float n100 = noiseGrad(ihash3(xi + 1, yi, zi, seed), xf - 1, yf, zf);
  float n010 = noiseGrad(ihash3(xi, yi + 1, zi, seed), xf, yf - 1, zf);
  float n110 = noiseGrad(ihash3(xi + 1, yi + 1, zi, seed), xf - 1, yf - 1, zf);
  float n001 = noiseGrad(ihash3(xi, yi, zi + 1, seed), xf, yf, zf - 1);
  float n101 = noiseGrad(ihash3(xi + 1, yi, zi + 1, seed), xf - 1, yf, zf - 1);
  float n011 = noiseGrad(ihash3(xi, yi + 1, zi + 1, seed), xf, yf - 1, zf - 1);
  float n111 = noiseGrad(ihash3(xi + 1, yi + 1, zi + 1, seed), xf - 1, yf - 1, zf - 1);
  float x00 = n000 + (n100 - n000) * u;
  float x10 = n010 + (n110 - n010) * u;
  float x01 = n001 + (n101 - n001) * u;
  float x11 = n011 + (n111 - n011) * u;
  float y0 = x00 + (x10 - x00) * v;
  float y1 = x01 + (x11 - x01) * v;
  return (y0 + (y1 - y0) * w) * 0.8f;
}

// Fractal Brownian motion, normalised to roughly [-1, 1].
inline float fbm3(float x, float y, float z, int octaves, float gain, uint32_t seed) {
  float sum = 0.0f, amp = 1.0f, norm = 0.0f, f = 1.0f;
  for (int i = 0; i < octaves; i++) {
    sum += amp * perlin3(x * f + 13.1f * (float)i, y * f + 7.7f * (float)i, z * f + 3.3f * (float)i,
                         seed + (uint32_t)i * 101u);
    norm += amp;
    amp *= gain;
    f *= 2.03f;
  }
  return sum / norm;
}

// Ridged multifractal, output in [0, 1] (sharp crests).
inline float ridged3(float x, float y, float z, int octaves, uint32_t seed) {
  float sum = 0.0f, amp = 0.5f, norm = 0.0f, f = 1.0f;
  for (int i = 0; i < octaves; i++) {
    float n = perlin3(x * f + 5.9f * (float)i, y * f + 2.3f * (float)i, z * f + 9.1f * (float)i,
                      seed + (uint32_t)i * 57u);
    n = 1.0f - std::fabs(n * 1.25f);
    if (n < 0.0f) n = 0.0f;
    sum += amp * n * n;
    norm += amp;
    amp *= 0.5f;
    f *= 2.07f;
  }
  return sum / norm;
}

// Worley (cellular) F1 distance, used for crater fields.
inline float worley3(float x, float y, float z, uint32_t seed) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y), zi = (int)std::floor(z);
  float best = 8.0f;
  for (int dz = -1; dz <= 1; dz++)
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        int cx = xi + dx, cy = yi + dy, cz = zi + dz;
        uint32_t h = ihash3(cx, cy, cz, seed);
        float px = (float)cx + (float)(h & 1023u) / 1023.0f;
        float py = (float)cy + (float)((h >> 10) & 1023u) / 1023.0f;
        float pz = (float)cz + (float)((h >> 20) & 1023u) / 1023.0f;
        float ddx = px - x, ddy = py - y, ddz = pz - z;
        float d = ddx * ddx + ddy * ddy + ddz * ddz;
        if (d < best) best = d;
      }
  return std::sqrt(best);
}

}  // namespace sg
