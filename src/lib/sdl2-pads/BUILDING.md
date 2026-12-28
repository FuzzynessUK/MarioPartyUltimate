SDL2.dll here is SDL 2.30.3 (https://github.com/libsdl-org/SDL, zlib licence) with sdl2-pads.patch, an altered version.
To build it: unpack SDL's release-2.30.3 source, `patch -p1 < sdl2-pads.patch` in its folder, then
`cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_STATIC=OFF -DSDL_TEST=OFF -DSDL_LIBC=OFF` and `ninja -C build`
with Visual Studio's compiler. Without a SDL2.dll here the build takes SDL's own.
