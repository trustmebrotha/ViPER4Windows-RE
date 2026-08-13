# ViPER4Windows-RE — build dengan engine ViPERDSP v6.46 (fork RE)

Repo ini = ViPER4Windows (likelikeslike) dengan:
1. Submodule ViPERDSP DIGANTI → ViPERDSP-RE v6.46 (semua tuning: Spatial, HD,
   FieldSurround v9, Reverb VIPER ASLI, Psychoacoustic Bass, EqualLoudness,
   staging agresif + soft ceilings anti-ducking)
2. APO di-patch: param upstream PARAM_* diterjemahkan ke kParam* engine RE
   (param_bridge.h, 246 entry — unmapped diabaikan aman)
3. API alias process()/DispatchCommand()/resetAllEffects() sudah ada di engine

## Build (Windows, sesuai README upstream)
- Visual Studio 2022 + C++ desktop workload
- Flutter SDK 3.11+
- Inno Setup 6
```
make driver      # APO DLL saja
make installer   # APO + Flutter UI + installer
```
APO VCXPROJ sudah meng-compile ViPERDSP source (folder ViPERDSP/viper) —
pastikan param_bridge.h ikut (sudah di ViPER4WindowsAPO/).

## Verifikasi cepat engine (Linux, optional)
```
x86_64-w64-mingw32-g++ -O2 -std=c++17 -shared -o v4a_windows.dll \
  -I ViPERDSP -I ViPERDSP/include -I ViPERDSP/viper \
  -include cstdint -include optional -include atomic -include cstring \
  -DM_PI=3.14159265358979323846 \
  $(find ViPERDSP/viper -name "*.cpp") ViPERDSP/viper/utils/pffft.c \
  -static-libgcc -static-libstdc++
```
