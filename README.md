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
| E | RUN | WARP ke bintang yang dibidik (10 Sodium, jarak 8 km dari permukaan) / EXIT saat mendarat |
| INV | buka inventaris; ketuk item untuk memakainya | |
| CAM | ganti kamera orang ketiga (TPP) ↔ orang pertama | ganti kamera chase ↔ kokpit |
| TIME | ganti kecepatan waktu x1 / x60 / x600 / x3600 | sama |
| SND | suara hidup/mati | sama |
| GXY | (tersembunyi) | lompatan antargalaksi ke galaksi yang dibidik |

Resource: **Oxygen** → life support, **Sodium** → hazard protection + bahan warp, **Carbon** → energi
jetpack/mining beam, **Ferrite** → perbaikan shield.

## Fitur realisme terbaru

* **Langit siang diperbaiki:** sebelumnya di planet beratmosfer tipis ±35% langit luar angkasa dan bintang tetap
  tembus saat siang. Sekarang langit siang menutup penuh dan bintang muncul saat senja/malam atau di luar atmosfer.
* **Astronot baru:** model berpermukaan halus (helm dengan visor emas, panel dada, tangki oksigen, sarung tangan,
  sepatu bot) dengan ayunan tangan dan kaki, lengan membidik saat mining, dan api jetpack. Model ini dibuat
  prosedural di kode (tanpa file aset eksternal).
* **Kamera TPP/FPP** dengan tombol CAM (juga chase camera atau kokpit di pesawat).
* **Gerak planet dan bintang memakai jam dunia nyata:** posisi orbit dan rotasi dihitung dari waktu UTC perangkat
  (rotasi 3–12 jam, orbit Kepler-like 20 jam sampai beberapa hari, bulan terkunci pasang surut). Siang-malam nyata
  terjadi karena planet berputar; tombol TIME mempercepat x60, x600, x3600. Pemain, pesawat yang mendarat, entitas,
  dan awan ikut berputar bersama planet; bintang di langit bergerak relatif terhadap tanah.
* **Perjalanan kecepatan cahaya nyata:** arahkan pesawat ke sebuah bintang (kerucut 5°), tekan WARP: kelipatan c
  naik sampai jutaan kali, bintang bergeser dengan paralaks sesungguhnya selama 15–25 detik, lalu Anda tiba di sistem
  itu. Biaya 10 Sodium.
* **Alam semesta tak terbatas:** galaksi dialamatkan dengan koordinat 64-bit (praktis >10^50 galaksi), tiap galaksi
  berisi tak terhingga sel bintang (koordinat int32 per sumbu, ±8x10^28 sistem). Semuanya dihasilkan prosedural dari
  seed, tidak ada yang disimpan. Galaksi tetangga terlihat sebagai spiral/barred/elips/tak beraturan berukuran besar di
  langit; bidik satu dan tekan tombol GXY (50 Sodium) untuk lompatan antargalaksi (kelipatan c hingga 10^12 atau lebih).
* **Bintang beneran:** 1.330 bintang tetangga nyata (kelas, warna, kecerahan sesuai jarak, glow dan spike),
  ribuan bintang latar berkelap-kelip, serta pita galaksi.
* **Asteroid dan debu:** 2–6 asteroid per sistem (radius 250–700 m) yang bisa didarati dan ditambang, serta debu
  angkasa yang diam di ruang sehingga melesat saat Anda terbang cepat.
* **Suara prosedural (AAudio):** mesin pesawat, pulse drive, angin, jetpack, mining beam, ambient luar angkasa,
  langkah kaki, scan, pickup, notifikasi, naik/turun pesawat, lepas landas, mendarat, suara warp, kerusakan.
  Tombol SND untuk mute.
* **Meter kecepatan di atas bar status** (m/s atau km/s, persen c, gauge logaritmik, kelipatan c saat warp), jam UTC,
  serta tata letak HUD yang dirapikan.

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
* **Gerak planet** memang mengikuti jam nyata, tetapi tanpa simulasi gravitasi N-body: orbit adalah lingkaran Kepler-like
  sederhana, dan kecepatan rotasi/orbit dipilih supaya terlihat dalam sesi bermain (rotasi 3–12 jam, bukan 24 jam).
  Gerak proper bintang tetangga nyata sangat kecil sehingga tidak disimulasikan; yang terlihat adalah paralaks saat Anda
  bepergian.
* **Kecepatan cahaya:** perjalanan antarbintang berkecepatan jutaan kali c adalah "warp drive" fiksi, bukan fisika
  relativitas nyata; waktu perjalanan dipadatkan ke 15–25 detik. Jarak antarbintang memakai sel ±4 ly dan galaksi
  ±2 juta ly, bukan data astronomi nyata.
* **Karakter astronot** dibuat prosedural di kode karena sandbox tidak punya akses internet untuk mengunduh model
  3D; memasang model glTF/FBX buatan artis memerlukan menambahkan loader dan file aset.
* **"Triliunan galaksi"** artinya ruang alamat yang praktis tak terbatas; galaksi hanya dihasilkan saat didekati dan
  isinya (sistem, planet) dihasilkan prosedural, bukan hasil simulasi ilmiah.
* **Medan** berupa heightfield (tanpa gua, overhang, atau terraforming/voxel). Mesh dibuat di thread utama
  dengan budget ±3 ms/frame, bukan thread pekerja/GPU compute.
* **Tabrakan** pemain hanya dengan permukaan terrain/air; flora, batu, dan bangunan tidak solid.
* **Air** adalah bola datar (bisa diarungi; oksigen menipis); tidak ada bawah laut. Lava mematikan secara visual saja.
* **Fauna** hanya berjalan memutar (tanpa AI, tanpa agresi); tidak ada Sentinel, musuh, atau pertempuran ruang angkasa.
* **Ekonomi/crafting**: hanya 4 resource, 16 slot, tanpa crafting, trading, base building, atau upgrade.
* **Galaksi** diakses lewat warp ke sistem tetangga (walk pseudo-acak dari seed), tanpa peta galaksi/portal.
* **Grafis**: pencahayaan Lambert + ambient, kabut eksponensial, langit prosedural di shader; tanpa shadow map,
  PBR, volumetric cloud, atau scattering atmosfer fisik. HUD memakai font bitmap 5x7 huruf kapital.
* **Save game dan menu** belum ada. Suara disintesis real-time (bukan rekaman), dan butuh Android 8.0+ (minSdk 26).
* Kode **belum diuji di perangkat fisik**: logika inti diuji headless di PC (`tests/sim_test.cpp`), kode GL/Android
  hanya diperiksa sintaksnya terhadap header stub. Bila ada error kompilasi/runtime di CI atau perangkat,
  log `logcat -s Starfarer` membantu mendiagnosis shader/EGL.
