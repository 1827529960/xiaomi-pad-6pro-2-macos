# LiuqinGpu

The kernel side of a Metal driver that compiles Metal straight to Adreno instructions (the OnePlus Pad 2 Pro port's TurnipMetal), for `liuqin`'s Adreno 730.

**Not in any image yet.** `board.toml` still builds the `m2v` backend; nothing here has run on a tablet.

- `core/`: buffers, surfaces, queues, events and recovery behind the ten calls of `gpu_abi.h`, from `drivers/soc/gpu/Sm8750Gpu/core` of [yzddmr6/onepluspad-2pro-macos](https://github.com/yzddmr6/onepluspad-2pro-macos) at `c5dee36` (0.15.0), MIT. File names are kept, so a later version can be compared.
- `kit/`: its page tables that take a table page when a map first needs one (`ArmSmmu4KPaged`), MIT.
- `tests/`: its host tests, run by `scripts/check-gpu-core.py --unixnu <UniXNU core>`.

What differs from the source:

| | OnePlus Pad 2 Pro | here |
|---|---|---|
| Kernel page | 4 KiB | 16 KiB: buffers come and go in whole kernel pages, while the SMMU maps 4 KiB granules, so imported memory and surfaces keep 4 KiB offsets and lengths |
| Ring | its own, Gen8 | `NativeAdrenoRing` of the UniXNU core, Gen7, the one the tablet runs; the fence page is handed to the scheduler, a full ring waits for its next completion |
| SMMU | its own programmer | `GpuSpaceBank`: the bank UniXNU's bring-up programmed. The space can be filled before the bank walks it |
| GPU clock | `CP_ALWAYS_ON_COUNTER` 0x8e7 | 0x980 |
| Write-combined kernel buffers | made here | left out: the bring-up owns them |
| Frame trace | `erhai_trace_gpu` | left out |

All programs share one GPU address space, as in the source: the kernel lets a program submit only command buffers of its own, but does not keep a shader from another program's addresses. The `m2v` backend has a table for each process. This has to be settled before the backend changes.
