# Converter

A C++ tool for converting OpenUSD scene geometry to OBJ, originally developed for the Caldera map dataset. The application provides an interactive OpenGL viewer, bounding-box-based region selection, scene statistics export, and camera and player animation exports.

## Build

### Requirements

- Windows 11 (x64).
- Visual Studio with the **Desktop development with C++** workload (tested with Visual Studio 2026, MSVC 19.52, toolset v145).
- CMake (tested with version 4.2).
- Ninja.
- Git.
- Conan 2.
- A graphics device and driver supporting OpenGL 3.3 (tested with an NVIDIA GeForce RTX 4070).

OpenUSD 26.08 and GLFW 3.4 are managed by Conan and declared in `conanfile.txt`. The remaining bundled dependencies are retrieved with the repository's Git submodules.

The [Caldera map dataset](https://github.com/Activision/caldera) is needed when working with that particular scene, but is not required to compile the converter.

### Install Conan

```bat
py -m pip install conan
conan --version
conan profile detect
```

Profile detection is normally required only once.

### Clone the repository

Open the **x64 Native Tools Command Prompt for Visual Studio** and run:

```bat
git clone --recurse-submodules https://github.com/Ragnaro0k/converter
cd converter
```

For an existing repository, initialize or update its submodules if needed:

```bat
git submodule update --init --recursive
```

Run the remaining build commands from the repository root in the same command prompt.

### Install the dependencies

```bat
conan install . --build=never -s build_type=Release -s compiler.cppstd=20 -cc core.graph:compatibility_plugin=conancenter -c tools.cmake.cmaketoolchain:generator=Ninja -of build-native
```

If no compatible binaries are available, installation will fail rather than start an OpenUSD build.

### Configure and compile

```bat
cmake -S . -B build-native -G Ninja -DCMAKE_TOOLCHAIN_FILE=conan_toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-native --parallel
```

The executable is created at `build-native/converter/converter.exe`.

### Run the development build

```bat
call build-native\conanrun.bat
set "PXR_PLUGINPATH_NAME="
build-native\converter\converter.exe
```

The Conan-generated environment script makes the required runtime DLLs available. Clearing `PXR_PLUGINPATH_NAME` for the current command prompt prevents conflicts with plugin registries from other OpenUSD installations.

### Rebuild after source changes

```bat
cmake --build build-native --parallel
```

Repeat dependency installation and configuration when changing the Conan dependencies or build configuration.

## Portable distribution (optional)

A distribution can be prepared from the successfully built Release executable so that it does not depend on the Conan cache at runtime.

From the repository root, collect the runtime dependencies and copy the executable:

```bat
conan install . --build=never -s build_type=Release -s compiler.cppstd=20 -cc core.graph:compatibility_plugin=conancenter -c tools.cmake.cmaketoolchain:generator=Ninja --deployer=runtime_deploy --deployer-folder=dist-native\bin -of build-deploy
copy /Y build-native\converter\converter.exe dist-native\bin\
```

OpenUSD also needs its plugin metadata and resource directories. The runtime deployer may flatten the plugin layout, so preserve the original plugin directory. Use the existing Conan runtime environment to locate the active OpenUSD package:

```bat
call build-native\conanrun.bat
where usd_usd.dll
```

Select the DLL path belonging to the Conan package, and set `USD_PACKAGE` to its package root, the parent directory of the `lib` directory containing the DLL. Replace the example path below with the actual location on your machine:

```bat
set "USD_PACKAGE=C:\path\to\OpenUSD\Conan\package"
robocopy "%USD_PACKAGE%\lib\usd" "dist-native\bin\usd" /E
robocopy "%USD_PACKAGE%\plugin\usd" "dist-native\plugin\usd" /E
```

The intended directory layout is:

```text
dist-native/
  bin/
    converter.exe
    usd_*.dll
    tbb12.dll
    usd/
    ...
  plugin/
    usd/
```

The generated `.lib` files in `dist-native/bin` are only needed for development linking and may be removed from the distribution. Keep the DLLs and plugin resources.

To test the portable distribution, open a fresh regular Command Prompt, navigate to the repository root, and run:

```bat
cd dist-native\bin
set "PATH=%SystemRoot%\System32;%SystemRoot%"
set "PXR_PLUGINPATH_NAME="
set "PYTHONPATH="
converter.exe
```

Verify mesh import, player path import, and exports. The distribution has been tested locally without the Conan runtime environment; testing on a separate Windows machine is recommended before release. The target machine may need the appropriate Microsoft Visual C++ Redistributable.

## Usage

Refer to [user_manual.pdf](user_manual.pdf) for instructions on using the converter.
