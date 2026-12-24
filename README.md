# Simple Baby Making

An SKSE plugin for pregnancy, child appearance and Hearthfire adoption in Skyrim Special Edition.

## Build the DLL

Use a 64-bit MSVC developer shell, CMake 3.25 or newer, Ninja and C++23. Check out [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG) 16.7.0 or newer with its submodules, including OpenVR. Install its dependencies with vcpkg using the x64-windows-static-md triplet.

Set COMMONLIB_ROOT to the CommonLibSSE-NG checkout and VCPKG_ROOT to the vcpkg checkout. In PowerShell, run

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DSBM_COMMONLIB_DIR=$env:COMMONLIB_ROOT" "-DSBM_VCPKG_DIR=$env:VCPKG_ROOT" "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static-md
cmake --build build --target SimpleBabyMaking --parallel 2
```

Install the matching runtime archive and put the resulting SimpleBabyMaking.dll in SKSE/Plugins. Enable SimpleBabyMaking.esp. The archive provides the companion plugin, meshes, textures and dialogue. Configure the mod in SKSE/Plugins/SimpleBabyMaking.ini or through SKSE Menu Framework.

## Credits and license

Copyright (C) 2026 Saruzoru. The source is licensed under the [GNU GPL](LICENSE). CommonLibSSE-NG is maintained by alandtse and contributors. The OStim interface declarations are adapted from [VersuchDrei/OStimNG](https://github.com/VersuchDrei/OStimNG) under the GPL v3. The source license does not cover Bethesda game assets or other installed mods.
