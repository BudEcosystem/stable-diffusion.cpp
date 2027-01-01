# Gaia's releases of stable-diffusion.cpp

Each `gaia-*` tag is published by `.github/workflows/gaia-release.yml` (see
GAIA.md, "Releases"). This file records, per release, what each zip is, how
it was built, the libraries it asks for, and its size and sha256. The sizes
and digests below were read from the published release (its body and
`SHA256SUMS`, written by the release job) and checked against the zips
downloaded back from GitHub with `sha256sum -c SHA256SUMS`; none was typed.
Gaia's recipe rows pin a zip by its url, size and digest, and the tag is the
fork pin.

## The Vulkan zips of -4 and -5 cannot be built again (1 January 2027)

The Vulkan zips of `-4` and `-5` were built with LunarG's Vulkan SDK
1.3.296.0. LunarG no longer serves it: the download answers 404 and its Linux
list now starts at 1.4.304.0. So no Vulkan zip of this fork can be built today
from `-5`'s inputs, and running the release workflow again at the `-4` or `-5`
tag fails in `vulkan-x64` before it builds. The published zips are unaffected
and stay as they are. Where the `-4` entry below calls 1.3.296.0 "the oldest
LunarG still serves", that was true on its date.

From `-6` on, `vulkan-x64` takes 1.4.328.1, the version upstream's own Windows
build pins: `vulkansdk-linux-x86_64-1.4.328.1.tar.xz`, 327881416 bytes,
sha256 `241e75b56c91c0d210ed07a7c638ec05a3e5b0e4c66ba9f0ba0f102d823ad6bf`,
both computed from the tarball as downloaded.

- Its `glslc` asks for `GLIBC_2.29` and `GLIBCXX_3.4.26`, and no library in
  its `lib` for more than `GLIBC_2.30`, so it runs in the Ubuntu 22.04
  container. The job's check of the glibc floor is unchanged.
- The shaders are not the same set. Going by the extension names its
  file holds, the new `glslc` also knows integer dot product, bf16,
  cooperative matrix 2 and one of the two fp8 forms (e4m3), which the probe of
  1.3.296.0's answered no to (see `-4`); the build log's `supported by glslc` lines say which were built.
  A card whose driver offers one of these may run different shaders from
  `-5`'s, so `-6`'s Vulkan zip needs its own run on a card.

## gaia-master-1079-a3c49b1-5 (14 December 2026)

- Release: https://github.com/BudEcosystem/stable-diffusion.cpp/releases/tag/gaia-master-1079-a3c49b1-5
- Tag commit: `cc1b877fd7cf74857d30a501a37575a31ac32b18` (`sd-server --version`
  says `stable-diffusion.cpp version gaia-master-1079-a3c49b1-5, commit cc1b877`
  in every job). Annotated tag object `7f3fdc4cad0ce7ecbdc66431dca28c18b21efa89`.
- Workflow run: https://github.com/BudEcosystem/stable-diffusion.cpp/actions/runs/49199640719
  (every job and the release passed on the first run of this tag; the branch
  build of the same commit, run 49181746836, passed first).
- Patch-stack base and patches: unchanged from `-4` (upstream `master-1079-a3c49b1`,
  the six patches of GAIA.md's table, the same submodule pins). The only change
  is Gaia's own files: the workflow and `gaia/third-party.sh` with its list
  `gaia/third-party.txt`.

### Why -5: the licence texts

The `-4` zips carried only stable-diffusion.cpp's and ggml's licences
(`stable-diffusion.cpp.txt`, `ggml.txt`), while their files also hold code
others wrote. Every `-5` zip carries, beside the same files as `-4`:

- `LICENSE`, this repository's own;
- `THIRD-PARTY-NOTICES.txt`: each component compiled into that zip, its
  version, its licence as its source states it, and the file in `licenses/`
  holding its text (or the statement its source makes, where the tree holds no
  licence file);
- `licenses/`: one text per component.

`gaia/third-party.sh` writes them in each job, before the build, from
`gaia/third-party.txt` and the tree; it fails the job if a file, an excerpt, a
version or a submodule the list names is missing or stale, or a toolkit header
it names is not in that job's toolkit. Every zip lists stable-diffusion.cpp,
ggml (with the YaRN code in it), libwebp, libwebm, Oniguruma, utf8proc,
nlohmann/json, cpp-httplib, stb_image, stb_image_write, stb_image_resize,
miniz, the zip library, Darts-clone, the code adapted from PyTorch,
SentencePiece and llama.cpp, and the tokenizer vocabularies (no licence stated
in the source). The CUDA zips add CUTLASS, SageAttention, FlashAttention and
the CUDA toolkit's headers compiled into device code (the fp16/bf16 headers'
NVIDIA notice, CUB, libcu++); the Vulkan zip adds Vulkan-Hpp and SPIRV-Headers
from the Vulkan SDK; the ROCm zip adds the HIP headers. A GPU backend library
is ggml's own code under ggml's licence. No CUDA, ROCm or Vulkan library is in
any zip (as `-4`).

### The zips

The sizes and digests are those of the release body and `SHA256SUMS` the
release job wrote, checked against the zips downloaded back from GitHub with
`sha256sum -c SHA256SUMS` (every zip `OK`). Every asset's url is
`https://github.com/BudEcosystem/stable-diffusion.cpp/releases/download/gaia-master-1079-a3c49b1-5/<asset>`.
Each zip holds every file name of its `-4` counterpart and adds only
`LICENSE`, `THIRD-PARTY-NOTICES.txt` and the `licenses/` texts (`unzip -Z1`
of both, compared).

| Job | Asset | Size (bytes) | sha256 | Newest GLIBC_ / GLIBCXX_ asked | Texts in `licenses/` |
|---|---|---|---|---|---|
| linux-x86_64 (processor) | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-22.04-x86_64.zip` | 26837118 | `854098c8f2a4671527ac6c0980bf9a8ee969dad9e1755cbf6b7d4e200de49344` | 2.34 / 3.4.30 | 21 |
| cuda-x64 | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-22.04-x86_64-cuda-12.8.zip` | 166139550 | `1a30f5d14ae35494338553420751f723ed83ddd2051e5e917866b7dc9e46fdc8` | 2.34 / 3.4.30 | 27 |
| vulkan-x64 | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-22.04-x86_64-vulkan.zip` | 37202045 | `dce849b98b6539ff834aa81d17b51e74e40a15e797b02aa033a7b8d79d9c5205` | 2.34 / 3.4.30 | 23 |
| rocm-x64 | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-22.04-x86_64-rocm-10.0.zip` | 255681170 | `5c75afe46b5ec57b007e1f78f996e20f5e6a6a946bd386df839fd5299fa22612` | 2.34 / 3.4.30 | 22 |
| cuda-arm64 | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-24.04-aarch64-cuda-13.4.zip` | 225235749 | `e9a01dcda74dd1e4cf36b33db95720043e45f92b7a815fd7faf7221e8e8daf60` | 2.38 / 3.4.32 | 27 |
| cpu-arm64-v8.0 (processor) | `sd-gaia-master-1079-a3c49b1-5-bin-Linux-Ubuntu-24.04-aarch64.zip` | 23571504 | `cc6de3cafd8e0bd2a95557be1b305908faca804baee0cd429c864342ff7accb9` | 2.38 / 3.4.32 | 21 |

### What each zip asks for

Read with `readelf` over every file of the downloaded zips: each shared
object's needs are `-4`'s exactly, file by file (the newest GLIBC_ and
GLIBCXX_ version, the symbols at that version and the libraries asked from
outside the zip), so `-4`'s "What each zip asks for" holds for `-5`
unchanged, and the x86_64 zips stay at the glibc 2.35 floor. No file under
`licenses/` is an ELF file.

## gaia-master-1079-a3c49b1-4 (11 December 2026)

- Release: https://github.com/BudEcosystem/stable-diffusion.cpp/releases/tag/gaia-master-1079-a3c49b1-4
- Tag commit: `f9baee572a322ef8c2aa8e23bb1d842f424ff37f` (`sd-server --version`
  says `stable-diffusion.cpp version gaia-master-1079-a3c49b1-4, commit f9baee5`
  in every job). Annotated tag object `6d5298a807aae9ba9b3db346580982c098805a3e`.
- Workflow run: https://github.com/BudEcosystem/stable-diffusion.cpp/actions/runs/48758927829
- Patch-stack base and patches: unchanged from `-3` (upstream `master-1079-a3c49b1`,
  the six patches of GAIA.md's table, the same submodule pins). The only change
  is the workflow: every x86_64 zip is built in an Ubuntu 22.04 root.

### Why -4: the glibc floor

The x86_64 zips of `-3` were built on Ubuntu 24.04 and ask for `GLIBC_2.38`
(glibc 2.38's headers turn `strtol`, `strtoll`, `strtoul`, `strtoull` and
`sscanf` into their C23 `__isoc23_*` entry points) and `GLIBCXX_3.4.32` (GCC
13's `std::ios_base_library_init`), so on Ubuntu 22.04 (glibc 2.35,
`GLIBCXX_3.4.30`), the floor Gaia promises, they do not start. In `-4`:

- linux-x86_64, vulkan-x64 and rocm-x64 build in an `ubuntu:22.04` container
  (GCC 11.4, glibc 2.35), cuda-x64 in `nvidia/cuda:12.8.2-devel-ubuntu22.04`
  (the same CUDA 12.8.2 as `-3`).
- Ubuntu 22.04 has no `glslc` and only Vulkan 1.3.204 headers, so vulkan-x64
  takes the headers, `glslc` and SPIRV-Headers from LunarG's Vulkan SDK
  1.3.296.0 (the oldest LunarG still serves; 24.04's 1.3.275 is no longer
  offered), its tarball checked against LunarG's published sha256. Its `glslc`
  probe gives the same shader features as `-3`'s Ubuntu 24.04 `glslc` 2023.8
  (cooperative matrix yes; integer dot product, bf16, fp8/fp4, cooperative
  matrix 2 no), so the same shaders are built.
- ROCm 10.0.0 from the same wheels, the same 23 GPU targets.
- Each x86_64 job now fails if any file asks for a `GLIBC_` version newer than
  2.35 (`GLIBC_FLOOR` in the workflow).
- The x86_64 zips' names say `Ubuntu-22.04` (the root they were built in); the
  aarch64 zips keep `Ubuntu-24.04`.
- The aarch64 jobs are unchanged and still build on Ubuntu 24.04: they ask for
  `GLIBC_2.38` and `GLIBCXX_3.4.32`, which the GB10's Ubuntu 24.04 has.

### The zips

The sizes and digests are those of the release body and `SHA256SUMS` the
release job wrote, checked against the zips downloaded back from GitHub with
`sha256sum -c SHA256SUMS` (every zip `OK`). Every asset's url is
`https://github.com/BudEcosystem/stable-diffusion.cpp/releases/download/gaia-master-1079-a3c49b1-4/<asset>`.
Each zip holds the same file names as its `-3` counterpart.

| Job | Asset | Size (bytes) | sha256 | Newest GLIBC_ / GLIBCXX_ asked |
|---|---|---|---|---|
| linux-x86_64 (processor) | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-22.04-x86_64.zip` | 26818072 | `e1a8d28c8aa7f9c21aeb691ace129fef4bb9f86eaefbe3c454fa7f0740920b71` | 2.34 / 3.4.30 |
| cuda-x64 | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-22.04-x86_64-cuda-12.8.zip` | 166106776 | `b3cf56a34a2200b604b50f27b74efe0b95af8ec92e37889c36100d916cee0940` | 2.34 / 3.4.30 |
| vulkan-x64 | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-22.04-x86_64-vulkan.zip` | 37181386 | `985e82af89d4e9ce6e9a5abe73f98605355f2bed651d60eba29f6546e0ee8b38` | 2.34 / 3.4.30 |
| rocm-x64 | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-22.04-x86_64-rocm-10.0.zip` | 255661464 | `089057a525e755224072513c6ff1974c990baf4d032a481040a204ff4f7934bc` | 2.34 / 3.4.30 |
| cuda-arm64 | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-24.04-aarch64-cuda-13.4.zip` | 225181700 | `53d3dccc1dd1c99cd3bb2edc63ad9fc2473652a966dc6d3ebf137c9bf7d97e7e` | 2.38 / 3.4.32 |
| cpu-arm64-v8.0 (processor) | `sd-gaia-master-1079-a3c49b1-4-bin-Linux-Ubuntu-24.04-aarch64.zip` | 23552465 | `750d4e71fdcf2a9c158c56fe0bd955b9b1595fbcecb6e2de2f13d50c3f397c0f` | 2.38 / 3.4.32 |

### What each zip asks for

The newest versions above were read with `readelf --version-info` over every
file of the downloaded zips. The libraries asked from outside the zip are
those of `-3` (its "What each zip asks for" table holds for `-4` unchanged): no
zip carries a CUDA, ROCm or Vulkan runtime; cuda-x64 asks for libcuda.so.1,
libcudart.so.12, libcublas.so.12 and libcublasLt.so.12, cuda-arm64 the same
with `.13`, vulkan-x64 libvulkan.so.1, rocm-x64 libamdhip64.so.7,
libhipblas.so.3 and librocblas.so.5, beside libc, libm, libgcc_s,
libstdc++, libgomp and the loader. The CUDA device code (`cuobjdump`), the 23
AMD GPU targets and the ARMv8.0 checks read in the tag's jobs are those of
`-3`.

The x86_64 programs started on an Ubuntu 22.04 root: the processor, Vulkan
and ROCm jobs ran their `sd-server --version` inside the `ubuntu:22.04`
container (libc6 2.35-0ubuntu3.19, per the jobs' apt logs) before packing,
and the CUDA job inside `nvidia/cuda:12.8.2-devel-ubuntu22.04` (its libc6
version is not in the log). None of the `-4` zips has yet been run on its
device.

## gaia-master-1079-a3c49b1-3 (16 November 2026)

- Release: https://github.com/BudEcosystem/stable-diffusion.cpp/releases/tag/gaia-master-1079-a3c49b1-3
- Tag commit: `7d36e560288afea7f948114b5049895cd0ac2c35` (`sd-server --version`
  says `stable-diffusion.cpp version gaia-master-1079-a3c49b1-3, commit 7d36e56`
  in every job). Annotated tag object `74794a78fe59274a685a8b86ee38efd46620507c`.
- Workflow run: https://github.com/BudEcosystem/stable-diffusion.cpp/actions/runs/43812480937
  (every job and the release passed on the first run of this tag).
- Patch-stack base: upstream `master-1079-a3c49b1`, with the six patches of
  GAIA.md's table (`fe1341d`, `34a81ce`, `9ced7a3`, `a52a37a`, `63701a6`,
  `e8831ef`) unchanged from `gaia-master-1079-a3c49b1-1` and `-2`; above them
  only Gaia's own files (`GAIA.md`, `gaia/`, this workflow). Submodules as
  upstream pins them at a3c49b1: ggml `d803c238`, thirdparty/libwebp
  `0c9546f7`, thirdparty/libwebm `5bf12267`, thirdparty/cutlass `ad7b2f5e`.

### The zips

All six are flat zips (`zip -j` of `build/bin`), the layout of the processor
zip Gaia already fetches: `sd-server`, `sd-cli`, `libstable-diffusion.so`,
`libggml.so*`, `libggml-base.so*` (ggml 0.27.0), one `libggml-cpu-<variant>.so`
per processor class, `libwebp.so*`, `libwebpmux.so*`, `libsharpyuv.so*`,
`libwebm.so`, `ggml.txt`, `stable-diffusion.cpp.txt`; a GPU zip adds its
backend library. Every job built on Ubuntu 24.04 (glibc 2.39) with upstream's
`ubuntu-latest-cmake` options: `-DSD_BUILD_SHARED_LIBS=ON -DGGML_NATIVE=OFF
-DSD_BUILD_SHARED_GGML_LIB=ON -DGGML_BACKEND_DL=ON -DGGML_CPU_ALL_VARIANTS=ON
-DSD_SERVER_BUILD_FRONTEND=OFF -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON
-DCMAKE_INSTALL_RPATH=$ORIGIN`, Release.

Every asset's url is
`https://github.com/BudEcosystem/stable-diffusion.cpp/releases/download/gaia-master-1079-a3c49b1-3/<asset>`.

| Job | Asset | Size (bytes) | sha256 |
|---|---|---|---|
| linux-x86_64 (processor) | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-x86_64.zip` | 27583050 | `093b02b899a94017cd5a99e7feb6d01eccebf4120e843f06a248a97b7c94a6d6` |
| cuda-x64 | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-x86_64-cuda-12.8.zip` | 166260553 | `9d495cd041a0451eb6f62e0d71210d5be9b836911cc1ecd53d76377809d9136b` |
| cuda-arm64 | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-aarch64-cuda-13.4.zip` | 225168635 | `e7bd610dca0d4f96f0ea41aa95dc17f0393b95dd09a93d2c229e154b56170456` |
| cpu-arm64-v8.0 (processor) | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-aarch64.zip` | 23552446 | `8ae1d30dc3880e98522c36405020efa4b8a0fb27e5e1a5111668caddaac184e0` |
| vulkan-x64 | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-x86_64-vulkan.zip` | 37951498 | `b6808eb855e80f3d4cb71298e480a669baa87778072805ba45b0cab4a1867f97` |
| rocm-x64 | `sd-gaia-master-1079-a3c49b1-3-bin-Linux-Ubuntu-24.04-x86_64-rocm-10.0.zip` | 256591400 | `0237d09ed6177186631c9b5b9eeeb090c82cfd5027f41edb7d734e7048098da5` |

### What each zip asks for

Read with `readelf -d` over every file (the job logs, and the downloaded zips).
Besides each other's files, every zip asks for libc.so.6, libm.so.6,
libgcc_s.so.1, libstdc++.so.6, libgomp.so.1 and the loader
(ld-linux-x86-64.so.2 or ld-linux-aarch64.so.1), which are in the `system`
list of Gaia's sd.cpp recipe. Beyond those:

| Job | Libraries from outside the zip | Where Gaia gets them |
|---|---|---|
| linux-x86_64 | none | - |
| cpu-arm64-v8.0 | none | - |
| cuda-x64 | libcuda.so.1; libcudart.so.12, libcublas.so.12, libcublasLt.so.12 | the driver; the runtime `cudart-12.8-x64` (llama.cpp b11200's CUDA 12.8 runtime, built from the same `nvidia/cuda:12.8.2` image) |
| cuda-arm64 | libcuda.so.1; libcudart.so.13, libcublas.so.13, libcublasLt.so.13 | the driver; the runtime `cudart-llama-b11200-13.4-arm64` (built from the same `nvidia/cuda:13.4.1` image) |
| vulkan-x64 | libvulkan.so.1 | the machine's Vulkan loader, which finds the machine's drivers |
| rocm-x64 | libamdhip64.so.7, libhipblas.so.3, librocblas.so.5 | the machine's ROCm (the same three the llama.cpp b11200 `ubuntu-rocm-10.0-x64` row asks the machine for; on the Strix Halo's Ubuntu 26.10 they come from the archive's ROCm 10.0, HALO-DISCOVERY §3.1) |

NCCL is off in both CUDA builds (`-DGGML_CUDA_NCCL=OFF`, as llama.cpp's
release builds), so no zip asks for libnccl. `libstable-diffusion.so` carries
its own CUDA kernels (CUTLASS INT8 GEMM, CuTe attention) and asks for the
driver, libcudart and libcublas itself (`readelf -d`: libcuda.so.1,
libcudart.so.1x, libcublas.so.1x; `libggml-cuda.so` adds libcublasLt.so.1x), so
`sd-server` needs the CUDA runtime laid beside it even to print its version.
The ROCm `libstable-diffusion.so` likewise asks for libamdhip64.so.7 and
libhipblas.so.3.

### CUDA

- cuda-x64: CUDA 12.8.2 (`nvidia/cuda:12.8.2-devel-ubuntu24.04`, the image
  llama.cpp b11200's `ubuntu-cuda-12.8-x64` is built in), so a driver that
  states CUDA 12.8 or later runs it. `CMAKE_CUDA_ARCHITECTURES=75-real;80-real;86-real;89-real;90;120-real`.
  `cuobjdump` on `libggml-cuda.so`: SASS sm_75, sm_80, sm_86 (the RTX 3080),
  sm_89, sm_90, sm_120a (ggml turns 12x into its 12xa targets), PTX
  compute_90, which the driver compiles for any newer device (10.x, 11.x,
  12.1). `libstable-diffusion.so`: the same SASS with sm_120 in place of
  sm_120a, PTX compute_90.
- cuda-arm64: CUDA 13.4.1 (`nvidia/cuda:13.4.1-devel-ubuntu24.04` on GitHub's
  `ubuntu-24.04-arm` runner, sbsa; the image of llama.cpp b11200's
  `ubuntu-cuda-13.4-arm64`), a driver stating CUDA 13.4 or later.
  `CMAKE_CUDA_ARCHITECTURES=75-real;80-real;86-real;89-real;90;100-real;110-real;120-real;121-real`.
  `cuobjdump` on `libggml-cuda.so`: SASS sm_75, sm_80, sm_86, sm_89, sm_90
  (Grace Hopper), sm_100 (Grace Blackwell), sm_110 (Thor), sm_120a, sm_121a
  (the GB10), PTX compute_90. This replaces the GB10-only source build
  (compute 12.1 alone): the same zip serves every NVIDIA aarch64 machine of
  compute 7.5 or later.

### The ARMv8.0 processor zip

The aarch64 processor zip holds every ggml processor variant of a Linux
aarch64 build: `armv8.0_1`, `armv8.2_1` (dot product), `armv8.2_2` (+FP16),
`armv8.2_3` (+SVE), `armv8.6_1` (+I8MM), `armv8.6_2` (+SVE2), `armv9.2_1`,
`armv9.2_2` (+SME). ggml's loader scores each against the processor's own
feature bits at run time and loads the best it can run, down to `armv8.0_1`.
Everything loaded whatever the processor (sd-server, sd-cli,
libstable-diffusion, libggml, libggml-base, WebP, WebM and `armv8.0_1`) is
compiled with `-march=armv8-a`. The job checks it: `objdump -d` finds 0 dot
product, int8/bf16 matrix, SVE or half-precision arithmetic instructions in
each of those files, and on an emulated Cortex-A53 (`qemu-aarch64 -cpu
cortex-a53`) `sd-server --list-devices` printed
`load_backend: loaded CPU backend from .../libggml-cpu-armv8.0_1.so` and
`CPU	ARMv8 Processor rev 4 (v8l)`. A Gaia row for it therefore needs no
`cpu_features` condition. GCC 14, because GCC 13 does not know the `sme`
feature of the armv9.2 variants.

### Vulkan

vulkan-x64: upstream's `ubuntu-latest-cmake-vulkan` job (`-DSD_VULKAN=ON`)
in an `ubuntu:24.04` container, with Ubuntu 24.04's `libvulkan-dev`, `glslc`
and `spirv-headers`. One `libggml-vulkan.so` for any Vulkan GPU (AMD, NVIDIA,
Intel); the shaders are compiled into it.

### ROCm and the GPU targets

rocm-x64: ROCm 10.0.0 from AMD's wheels (`rocm[libraries,devel]==10.0.0`
from `https://stable.repo.amd.com/rocm/whl-next/`, TheRock), as upstream
sd.cpp's `ubuntu-latest-rocm` job and llama.cpp b11200's `ubuntu-24-rocm` job
install theirs, `-DSD_HIPBLAS=ON -DHIP_PLATFORM=amd`, the HIP compiler the
wheels' `hipconfig -l` names.

The GPU target list is
`gfx908;gfx90a;gfx942;gfx950;gfx1010;gfx1011;gfx1012;gfx1030;gfx1031;gfx1032;gfx1033;gfx1034;gfx1035;gfx1036;gfx1100;gfx1101;gfx1102;gfx1103;gfx1150;gfx1151;gfx1152;gfx1200;gfx1201`,
and `libggml-hip.so` holds code for each of the 23 (its `amdgcn-amd-amdhsa--gfx*`
bundle names, read in the job). Why this list:

- amd-1's G4 has not recorded a gfx list of its own (HALO-DISCOVERY.md G4
  names rows, not targets). What amd-1 did measure is the Strix Halo's GPU,
  gfx1151 (KFD `gfx_target_version 110501`, HALO-DISCOVERY §1), and the ROCm
  row it measured serving there: llama.cpp b11200's
  `llama-b11200-bin-ubuntu-rocm-10.0-x64.tar.gz`, 86 of 86 cases, the row G4
  puts first (HALO-DISCOVERY §3.1, §6 step 5).
- This list is that row's own target list, as llama.cpp b11200's release
  workflow (`.github/workflows/release.yml`, job `ubuntu-24-rocm`) builds it,
  and the list HALO-DISCOVERY §3.1 read out of that row's `libggml-hip.so`.
  It holds gfx1151, so the zip serves the Halo, and it is a vendor's release
  list rather than one box's value.
- ROCm 10.0.0 for the same reason: it is that row's ROCm and the ROCm of the
  Halo's Ubuntu 26.10, and the zip asks the machine for the same three
  libraries that row does.

Upstream sd.cpp's own Linux list at a3c49b1 (`build.yml`,
`ubuntu-latest-rocm`, ROCm 10.1.0) also has gfx900, gfx906, gfx90c and
gfx1153. They are left out to stay with the row measured on the Halo; they
can be added in a later tag if a Gaia row needs them.

### Not verified here

The zips were built and checked in CI (identity, device code, libraries,
the ARMv8.0 floor). The cuda-x64 zip was run on an RTX 3080 (compute 8.6) for
FORK1 (externals plan, FORK1-REPORT.md). None of the others has been run on
its GPU yet: cuda-arm64 on the GB10, vulkan-x64 and rocm-x64 on the Strix Halo
(amd-1's HALO-DISCOVERY §6 step 8), cpu-arm64-v8.0 on a real ARMv8.0 board.
