# zLegit

## Konteks penggunaan

saya punya server saya owner dan memperolehkan cheat karena temanya server nya itu cheat itu full punya saya dan sudah ada aturan cheat allow karena HvH<br>
cheat allow !

## Tentang proyek

Proyek C++ ini memiliki dua bagian: DLL `zLegit` dan executable `zInject`. Kode UI memakai Dear ImGui, sedangkan integrasi Minecraft memakai JNI. TriggerBot hanya menarget player; fitur Auto-hit End Crystals menyerang crystal yang sedang ditunjuk crosshair dan dapat digunakan terpisah dari Crystal Optimizer.

Target yang dikonfigurasi saat ini adalah Windows x64 dan Minecraft 1.21.11. Pemetaan kelas mencakup Mojmap, Fabric Intermediary, dan mapping obfuscated. Proyek menggunakan API Windows, sehingga build Linux/macOS maupun cross-build Linux-ke-Windows dengan MinGW belum dikonfigurasi atau diuji.

## Dependensi build

- Windows 10/11 x64
- Visual Studio 2022 dengan workload **Desktop development with C++**, MSVC v143, dan Windows 10 SDK
- JDK 21 x64 untuk header JNI

Path header JNI menggunakan `JAVA_HOME`, bukan path instalasi JDK yang tetap.

## Build di Windows

Buka **Developer PowerShell for VS 2022** dari root repository, lalu build kedua solution dalam konfigurasi `Release|x64`:

```powershell
msbuild .\zLegit\zLegit\zLegit.sln /m /p:Configuration=Release /p:Platform=x64
msbuild .\zLegit\zInject\zInject.sln /m /p:Configuration=Release /p:Platform=x64
```

Atau buka solution masing-masing di Visual Studio dan pilih konfigurasi **Release** serta platform **x64**. Kedua proyek menaruh hasil build di `zLegit\bin\`.

GitHub Actions menjalankan build Release x64 pada runner Windows saat ada push ke `main` atau secara manual. Semua hasil build yang ada di `zLegit/bin/` diunggah sebagai artifact `zLegit-windows-x64` pada halaman run.

## Fabric AutoCrystal

Mod client Fabric terpisah untuk Minecraft 1.21.11 ada di [`zLegit/fabric`](zLegit/fabric/README.md); mod ini tidak menggantikan DLL native. Fitur AutoCrystal diadaptasi dari referensi `freeopensource` berdasarkan izin LOL V2. Atribusi: LOL.
