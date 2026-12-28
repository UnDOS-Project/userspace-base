# CLion

Start Docker in Linux-container mode and pull
`ghcr.io/undos-project/toolchain:latest`. In CLion's Toolchains settings, create
a Docker toolchain named `UnDOS Toolchain` with that image, container CMake and
Make, and `i686-elf-gcc` / `i686-elf-g++`.
Presets select an existing toolchain; they cannot create it.
Open this repository, enable `debug` or `release`, and build its preset.
The build preset stages the SDK at `build/clion-<config>/sdk`.
The generated i386 ELFs cannot run on the host.

CMake uses a sibling `undos-abi` checkout if present. Otherwise, it downloads
the pinned `UnDOS-Project/abi` archive into the build tree. Initial configuration
needs GitHub network access. Set `UNDOS_ABI_SOURCE_DIR` for an explicit checkout.

To update downloaded dependencies, run:

```sh
cmake -P cmake/UpdateDependencies.cmake
```

Review `cmake/DependenciesLock.cmake` and reload CMake. Local checkouts are not
changed. Pull the image again to update the compiler; select an image digest
in CLion for reproducible builds.

Application developers use `ghcr.io/undos-project/userspace-base:latest`
instead; its installed SDK is at `/opt/undos-sdk`.
