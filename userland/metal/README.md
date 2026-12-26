# TurnipMetal for `liuqin`

A Metal driver that compiles Metal straight to Adreno instructions, for `liuqin`'s Adreno 730: the user-space half of what `drivers/LiuqinGpu` is in the kernel.

**Off by default; ran the desktop for the first time on 2026-12-27** (start 21 in `reports/ram-starts.md`). `board.toml` builds the `m2v` backend. This driver is loaded only with `gpu-turnip=1`, from an image that was packed with it (below).

From [yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos) at `c5dee36` (0.15.0), `userland/metal` and `tests/metal`. Its [docs/METAL.en.md](https://github.com/yzddmr6/onepluspad-2pro-macos/blob/c5dee36/docs/METAL.en.md) explains the design. File names are kept, so a later version can be compared.

Taken since, ahead of a full update to 0.17.0: `eb3a33f6` (texture reads no longer marked as non-uniform; a blur that reads ran at an eighth of the speed), `511603dd` (Mesa 0022: a blur with many samples stays out of memory, 26 to 0.39 ms there), `b1485f8b` (Mesa 0020: red and blue changed places where a pass does not draw), `836d820c` and `3536b8cd` (Mesa 0021: depth and stencil in two textures), `503fbf41` and `ed6fe82f` (structures and barriers without private memory), `6ea5f11d`, `20397bc6`, `cb23dd67`. The times are the source's, on its Adreno 830.

- `driver/`: Metal's side, on the system's own base classes (`_MTLDevice` and others).
- `backend/`: Adreno's side. Mesa's Turnip as a library, with the patches in `mesa/`.
- `compiler/`: `libAdrenoCompiler.dylib`, which macOS's Metal compiler service loads: AIR, NIR, machine code.
- `shader_abi.h`: what the compiler and the driver agree on. The kernel's calls are in `drivers/LiuqinGpu/core/gpu_abi.h`.
- `tests/`: below.

## What differs from the source

| | OnePlus Pad 2 Pro | here |
|---|---|---|
| Chip | Adreno 830, `0x44050001` | Adreno 730, `0x07030002`; Mesa has its hardware's differences |
| How a frame gets to the panel | The display controller reads the compositor's surface, compressed | The panel shows one place in memory, on its side. A thread in WindowServer (`backend/screen.cc`) takes each frame from the display driver, waits for the job that draws it, and turns it with a compute shader (`turn()` in `backend/builtin_shaders.cc`) |
| Compressed surfaces | The compositor's | None (`SurfacePixels.h`): the CPU copies a frame when the GPU cannot, and reads plain rows |
| Build | Linux, their own toolchain | A Mac with Xcode, `scripts/build-turnip-metal.py` |

The display driver hands frames out with `patches/gopframebuffer/0002`; what the GPU refuses or fails to turn, it copies with the CPU, as before.

## Build and pack

On a Mac; `scripts/build-turnip-metal.py --help` lists the tools. Mesa and LLVM are fetched the first time, pinned in `build/sources.json`.

```bash
python3 scripts/build-turnip-metal.py WORK
```

`LIUQIN_TURNIP_METAL=WORK/TurnipMetal.bundle` in the environment of `scripts/package.sh` puts the result into the image, in `/Library/GPUBundles` beside the `m2v` plug-in. The kernel names the one macOS loads.

## Tests

- `scripts/check-metal-driver.py`: waits between encoders, the end of command buffers, events, pipeline variants, the conformance program's own parts.
- `tests/backend/run.py` (`METAL_MESA_SOURCE`, a Mesa checkout, and `OUT`): the backend against a kernel in memory, and the turning shader, whose every pixel is compared in the three frame formats.
- `tests/compiler/check_libraries.py`, on the Mac that built the driver: compiles every function of Metal libraries for the tablet's GPU. Of the 25,570 vertex, fragment and compute functions in macOS 27.3's libraries (`26C5035r`) 21,423 compile, all 33 of SkyLight's among them. The rest want tiles, ray tracing, instructions of newer Apple GPUs, or something the compiler service puts in before. For the libraries of macOS 26.5 the Adreno 830 gives the same answers but for 16 functions that build ray tracing structures. One function (`MIBox_Transpose` of MPSImage) fails Mesa's own check of its registers, on both GPUs.
- `tests/driver_contract.py`, with the shared cache of macOS 27.3 (`26C5035r`) and the linked `TurnipMetal`: every method the system's Metal requires of the driver's objects is there, inherited, or refused by name, with the argument types the system uses, and everything the driver imports exists.
- The rest of `tests/compiler` came along and was not run here.
- `tests/conformance`: 201 cases for the tablet. Not run here.

## Licences

BSD-2-Clause-Patent (`LICENSE`), except the Mesa patches and the files marked MIT, which have Mesa's licence. Three of the patches name their sources: `0006` from [lenzhang/UniXNU-xiaomipad8pro](https://github.com/lenzhang/UniXNU-xiaomipad8pro) (Leo Zhang), `0007` and `0010` from [Droid-VM/UniXNU](https://github.com/Droid-VM/UniXNU) (HuJK), and `0007` also from [Thxsry/unixnu-elden](https://github.com/Thxsry/unixnu-elden). The compiler contains the bitcode reader of LLVM 21.1.8 (Apache-2.0 WITH LLVM-exception), unchanged.
