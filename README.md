# UnDOS userspace base

This project contains the application SDK, CRT, GUI and audio libraries.
Its Dockerfile builds and checks an SDK image for i386 UnDOS applications.

For standalone CMake development, use the [CLion Docker presets](Docs/CLion.md).
CMake downloads a pinned ABI when the sibling checkout is absent.

The build requires a sibling `undos-abi/` directory, checked out from
`UnDOS-Project/abi`. From the parent directory, run:

```sh
docker build --pull --build-arg TOOLCHAIN_IMAGE=ghcr.io/undos-project/toolchain:latest \
  -t undos-sdk:ci -f userspace-base/Dockerfile .
```

GitHub Actions checks out the public ABI without a separate dependency token.
If the toolchain package is private, grant the userspace-base repository
Actions read access in the package settings. Local builds also need registry
read access. The Dockerfile defaults to the locally built
`gcc-standalone:i686-elf` image if `TOOLCHAIN_IMAGE` is not set.

The workflow publishes `ghcr.io/undos-project/userspace-base`: default-branch
pushes publish the branch tag and `latest`; tag pushes publish the matching
tag. Pull requests and manual runs build the image without publishing it.
Grant consuming repositories Actions read access if the package is private.
