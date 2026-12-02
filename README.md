# Starfarer Prototype — game eksplorasi luar angkasa native untuk Android

Prototipe 100% native (C++17 + OpenGL ES 3.0 via `NativeActivity`, **tanpa kode Java/Kotlin**) yang meniru
loop inti *No Man's Sky*: planet prosedural, jalan kaki, terbang antarplanet, mining, scanner, survival, warp.

## Cara build

**GitHub Actions (disarankan):** push repo ini ke GitHub (branch `main`/`master`) atau jalankan workflow
*Build Android APK* secara manual. APK debug ada di **Actions → run → Artifacts → `starfarer-debug-apk`**.

**Lokal:** butuh JDK 17, Android SDK 34, NDK `26.1.10909125`, CMake `3.22.1`, dan Gradle 8.7+:

```
gradle assembleDebug                       # semua ABI
gradle assembleDebug -PabiList=arm64-v8a   # lebih cepat, hanya ARM64
```

Uji logika di PC (tanpa GPU): `g++ -std=c++17 -O2 -o sim_test tests/sim_test.cpp app/src/main/cpp/game/*.cpp && ./sim_test`
(file `game/*.cpp` mencakup universe, terrain, world, game).

## Kontrol

| Kontrol | On foot | Di pesawat |
|---|---|---|
| Stick kiri (melayang) | jalan | thrust maju/mundur + strafe |
| Geser layar kanan | melihat sekitar | stick kemudi (pitch/yaw) |
| A | JUMP (tahan = jetpack) | BOOST (pulse drive) |
| B | MINE (tahan, arahkan crosshair ke deposit) | BRAKE |
| C | SCAN | SCAN (survei sistem) |
| D | USE (landmark / naik pesawat) | LAND / LAUNCH / ABORT |
| E | RUN | WARP (butuh 25 Sodium & jarak 8 km dari permukaan) / EXIT saat mendarat |
| INV | buka inventaris; ketuk item untuk memakainya | |
| CAM | ganti kamera orang ketiga (TPP) ↔ orang pertama | ganti kamera chase ↔ kokpit |

Resource: **Oxygen** → life support, **Sodium** → hazard protection + bahan warp, **Carbon** → energi
jetpack/mining beam, **Ferrite** → perbaikan shield.

## Fitur realisme terbaru

* **Kamera TPP/FPP:** default orang ketiga (over-the-shoulder) dengan model astronot yang berjalan, berayun, dan
  menyemburkan api jetpack; di pesawat ada chase camera atau pandangan kokpit. Transisi kamera dihaluskan.
* **Bintang beneran:** 1.330 bintang di langit adalah sistem bintang tetangga yang nyata (galaksi dibuat dari grid
  seed): masing-masing punya kelas (biru/putih/kuning/merah), warna, kecerahan sesuai jarak, glow dan diffraction
  spike. Bintang lokal tampil sebagai matahari dengan glare. Latar belakang berisi ribuan bintang prosedural
  berkelap-kelip dengan variasi magnitudo dan pita galaksi.
* **Warp ke bintang yang dibidik:** arahkan pesawat ke sebuah bintang (kerucut 5°), HUD menampilkan nama dan jaraknya
  dalam tahun cahaya; tombol WARP membawa Anda tepat ke sistem itu. Ada efek streak bintang dan kilatan.
* **Meter kecepatan di atas bar status:** m/s atau km/s, persentase kecepatan cahaya (c), gauge logaritmik sampai c;
  saat warp menampilkan kelipatan c (hingga 50.000x).
* **Awan dinamis** pada planet beratmosfer dan halo atmosfer dari luar angkasa.

## Arsitektur

```
app/src/main/cpp
├─ core/      mathx.h (Vec3/Vec3d/Quat/Mat4/Frustum/RNG), noise.h (Perlin, fBm, ridged, Worley)
├─ game/      universe  : seed galaksi → sistem bintang → planet/bulan → fungsi medan & palet bioma
│             terrain   : quadtree cube-sphere LOD, patch 16x16 + skirt, budget waktu per frame
│             world     : entitas permukaan (resource, flora, fauna) & POI via hash lattice 3D
│             game      : state ON_FOOT/IN_SHIP, fisika, survival, scanner, mining, warp, kamera
├─ render/    renderer (sky/terrain/ocean/atmosfer/beam/partikel), meshes (mesh prosedural), hud
└─ platform/  main (EGL + lifecycle + loop), touch (multi-touch controller), log
```

Poin teknis utama:

* **Stabilitas koordinat:** posisi sistem disimpan dalam `double` (origin = bintang). Render *camera-relative*:
  setiap objek dikurangi posisi kamera dalam double baru di-cast ke float; mesh patch memakai origin lokal
  sendiri. Hasilnya tidak ada jitter walau terbang ratusan km.
* **Transisi mulus tanpa loading:** planet jauh = bola imposter; saat mendekat terrain LOD di-stream bertahap
  (patch dasar siap → baru ditampilkan). Kamera berinterpolasi (blend 0,9 dtk) saat naik/turun pesawat.
  Planet selalu memakai fungsi tinggi yang sama di semua LOD sehingga mendarat tidak “pop”.
* **Semesta deterministik:** semua dari satu seed (`kUniverseSeed` di `platform/main.cpp`); tidak ada data tersimpan.
* **Pipeline CI:** job `host-tests` menjalankan tes simulasi headless, lalu job `build-apk` membangun APK
  dengan cache Gradle + NDK/CMake dan meng-upload `.apk` sebagai artifact.

## Perbedaan jujur dibanding No Man's Sky penuh

Dirancang agar stabil di mobile dan bisa dibuild di GitHub Actions, sehingga disederhanakan:

* **Kecepatan cahaya:** satu sistem dipadatkan menjadi ±600 km, jadi kecepatan pesawat di dalam sistem hanya
  sekitar 0,009% c (28 km/s). Kecepatan di atas c hanya ada pada animasi warp antarbintang; meter c dihitung
  dari kecepatan nyata dengan c = 299.792.458 m/s. Jarak antarbintang (±4 ly per sel) tidak ditempuh secara fisik.
* **Skala planet** 1,5–4,2 km radius (NMS: puluhan–ratusan km); jarak antarplanet 60–100 km dengan pulse drive.
* **Planet statis** (tidak berotasi/mengorbit), jadi **tidak ada siklus siang-malam**; sisi malam permanen ada
  di sisi planet yang membelakangi bintang. Player memulai di sisi siang.
* **Medan** berupa heightfield (tanpa gua, overhang, atau terraforming/voxel). Mesh dibuat di thread utama
  dengan budget ±3 ms/frame, bukan thread pekerja/GPU compute.
* **Tabrakan** pemain hanya dengan permukaan terrain/air; flora, batu, dan bangunan tidak solid.
* **Air** adalah bola datar (bisa diarungi; oksigen menipis); tidak ada bawah laut. Lava mematikan secara visual saja.
* **Fauna** hanya berjalan memutar (tanpa AI, tanpa agresi); tidak ada Sentinel, musuh, atau pertempuran ruang angkasa.
* **Ekonomi/crafting**: hanya 4 resource, 16 slot, tanpa crafting, trading, base building, atau upgrade.
* **Galaksi** diakses lewat warp ke sistem tetangga (walk pseudo-acak dari seed), tanpa peta galaksi/portal.
* **Grafis**: pencahayaan Lambert + ambient, kabut eksponensial, langit prosedural di shader; tanpa shadow map,
  PBR, volumetric cloud, atau scattering atmosfer fisik. HUD memakai font bitmap 5x7 huruf kapital.
* **Audio, save game, dan UI menu** belum ada.
* Kode **belum diuji di perangkat fisik**: logika inti diuji headless di PC (`tests/sim_test.cpp`), kode GL/Android
  hanya diperiksa sintaksnya terhadap header stub. Bila ada error kompilasi/runtime di CI atau perangkat,
  log `logcat -s Starfarer` membantu mendiagnosis shader/EGL.
