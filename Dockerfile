ARG TOOLCHAIN_IMAGE=gcc-standalone:i686-elf
FROM ${TOOLCHAIN_IMAGE} AS sdk-build
WORKDIR /src
COPY userspace-base/cmake/ userspace-base/cmake/
COPY userspace-base/SDK/ userspace-base/SDK/
COPY userspace-base/CRT/ userspace-base/CRT/
COPY undos-abi/ undos-abi/
RUN cmake -S userspace-base/SDK -B /sdk-build \
       -DCMAKE_TOOLCHAIN_FILE=/src/userspace-base/SDK/UnDOS-toolchain.cmake \
       -DCMAKE_BUILD_TYPE=Release -DUNDOS_SDK_PREFIX=/opt/undos-sdk \
    && cmake --build /sdk-build --target sdk --parallel 4 \
    && python3 /opt/undos-sdk/share/undos/check-sdk.py --sdk /opt/undos-sdk

FROM ${TOOLCHAIN_IMAGE}
COPY --from=sdk-build /opt/undos-sdk /opt/undos-sdk
ENV UNDOS_SDK_ROOT=/opt/undos-sdk
ENV PATH="/opt/undos-sdk/bin:${PATH}"
ENV CMAKE_TOOLCHAIN_FILE=/opt/undos-sdk/share/cmake/UnDOS/UnDOS-toolchain.cmake
WORKDIR /work
CMD ["cmake", "--help"]
