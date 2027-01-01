# Gaia's fork of stable-diffusion.cpp

This branch (`gaia`) is upstream [leejet/stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp)
at a released tag, plus a short stack of small patches that Gaia's `sd.engine`
needs. Each patch is one commit, written in upstream's own style, additive (a
request that does not use the new field or option behaves byte for byte as
upstream), and could be offered upstream as it stands.

Upstream base: `master-1079-a3c49b1`

## The patches

In order, on top of the base. The commit ids are those of the tag
`gaia-master-1079-a3c49b1-1` (patch 7's that of `-6`); a rebase rewrites the ids, so the subject line is
the stable name of a patch.

| # | Commit | Subject | What it adds | The Gaia need it serves |
|---|---|---|---|---|
| 1 | `fe1341d` | `feat(server): add --path-free-generation-info to keep file-system paths out of generation records` | A server start option: every absolute path, or one that climbs out with `..`, under a `path`/`*_path` key of `generation_info` (API answers and the image text chunk) is written relative to its folder (a LoRA as the path it is requested by) or as a bare file name. | Answers no longer name files of the machine; Gaia's front stops rewriting records (`info.rs`; the sd surface plan, SD2, finding 6). |
| 2 | `34a81ce` | `fix(server): restore the OpenAI edit init-image policy from #2167` | #2167's rule, dropped by #2198: on `/v1/images/edits`, a model without reference conditioning, or a request with a mask or a `strength`, takes the first upload as `init_image`; families declaring a reference preset count as reference-conditioned. | UNet img2img and inpaint edits through the OpenAI route stop silently ignoring their picture (finding 5). |
| 3 | `9ced7a3` | `feat(server): switch ADetailer per request on the OpenAI and native routes` | An `adetailer` request field (on/off) beside `ad_prompt`, `ad_negative_prompt`, `extra_ad_args`, on `/v1/images/generations`, `/v1/images/edits` and `/sdcpp/v1/img_gen`; `true` without `--ad-model` is a parameter error. | A detector copy no longer details every picture; a request chooses (`adetailer: false` was refused with cause `engine`). |
| 4 | `a52a37a` | `feat(server): answer background "transparent" with alpha or a clear refusal` | `background: "transparent"` on the OpenAI routes and `/sdcpp/v1/img_gen`: families whose decoder yields alpha (4 image channels: Qwen Image Layered, Qwen Image 2.1, Ming-Image) return RGBA; every other family is refused by name. `sd_ctx_supports_alpha_output()` in the C API. | Transparent pictures served where the engine draws them, refused by name elsewhere, never a silent opaque picture. |
| 5 | `63701a6` | `feat(server): accept PhotoMaker ID images and PuLID ID embeddings per request` | Request fields `pm_id_images`, `pm_id_embed`, `pm_style_strength`, `pulid_id_embedding`, `pulid_id_weight`; embeddings pass as bytes (C API `id_embed_data`/`id_embedding_data`); the weights stay start-time and their absence is a parameter error. | Identity inputs per request instead of a start-time folder the server never read (sd surface plan 3.8, 3.12). |
| 6 | `e8831ef` | `feat(server): add the /sdcpp/v1/vid_upscale job route` | RelayVSR and SeedVR2 upscaling as a `vid_upscale` job (`--vid-upscale-model`, `--vid-upscale-vae`), through `run_video_upscale()`, which `sd-cli -M vid_upscale` now shares. | Video upscaling through the server instead of a one-shot runner (sd surface plan 3.12, SD17). |
| 7 | `7d4db4f` | `feat(core): list the PCI bus id of a Vulkan device in --list-devices` | A third, tab-separated column of `--list-devices` (`sd_list_devices()`): the PCI bus id of a Vulkan device whose driver reports one. CUDA and HIP devices are not asked, since asking opens a context on every card. | Gaia places a copy on the card it chose on a machine with two AMD cards of one model, where name and order cannot tell them apart (AM8e). |

## Moving to a new upstream release

```sh
git fetch upstream --tags
gaia/rebase.sh --check <new tag>   # optional trial: which patches conflict, gaia untouched
gaia/rebase.sh <new tag>
```

`gaia/rebase.sh` runs `git rebase --onto <new tag> <old base tag> gaia`, with the
old base read from the line above. When a patch conflicts it stops and names
that patch and its files: resolve them in the patch's own spirit, `git add`,
`git rebase --continue`, and run `gaia/rebase.sh <new tag>` again. Once the
stack stands on the new tag the script checks that every submodule is
initialised and pinned exactly as upstream pins it, and records the new base
in this file in its own commit.

Then:

1. Build (`cmake -B build -DCMAKE_BUILD_TYPE=Release` plus the backend flags
   Gaia's recipe uses) and run what tests upstream has.
2. Exercise each patch against a running `sd-server` as its commit message
   describes.
3. Update the commit ids in the table above, tag the tip
   `gaia-<new tag>-<serial>` (serial from 1 for each base), and push the branch
   and the tag to `origin` only.

When upstream adopts a patch (or fixes the same thing its own way), drop the
patch during the rebase (`git rebase --skip` at its conflict) and take it out
of the table.

## Releases

`.github/workflows/gaia-release.yml` is Gaia's own workflow. A push to `gaia`
builds every zip Gaia's sd.engine fetches and checks that each `sd-server
--version` names the pushed commit; a pushed `gaia-*` tag does the same and,
once every zip has built, publishes them, their `SHA256SUMS` and a body that
lists each zip's size and sha256 as the tag's GitHub release. The zips are the
Linux x86_64 processor zip, CUDA 12.8 on x86_64, CUDA 13.4 on aarch64, the
aarch64 processor zip (ARMv8.0 floor), Vulkan on x86_64 and ROCm 10.0 on
x86_64, each built with upstream's `ubuntu-latest-cmake` options and the web
frontend off, so their files carry the names upstream's own release zips use.
A zip asks for the glibc of the root it is built in, and its name says which:
the x86_64 zips build in Ubuntu 22.04 (glibc 2.35, the floor Gaia promises;
the job fails if any file asks for a newer `GLIBC_` version), the aarch64
zips on Ubuntu 24.04. Every zip carries the licence text of everything
compiled into it: `LICENSE` (this repository's), `THIRD-PARTY-NOTICES.txt`
(each component, its version, its licence and its text's file) and
`licenses/`, written in each job by `gaia/third-party.sh` from
`gaia/third-party.txt` and the tree; the job fails if a file, excerpt,
version or submodule the list names is missing or stale, so a component
added to the build is added to that list. `RELEASES.md` records, per release, every zip's size and
digest, the CUDA architectures, the AMD GPU targets and where that list comes
from, and the libraries each zip asks the machine or Gaia's runtimes for.
From `gaia-master-1079-a3c49b1-6` on, the Vulkan zip is built with LunarG's
Vulkan SDK 1.4.328.1; `-5`'s was built with 1.3.296.0, which LunarG no longer
serves. So `-6`'s Vulkan zip differs from `-5`'s by its headers and its
`glslc` as well as by patch 7, and both have to be proved on a card.
Gaia's recipe reads its urls, sizes and digests from the published release;
nothing is typed, and no device ever compiles stable-diffusion.cpp. Upstream's
`build.yml` is left as upstream has it.

## The rule

A Gaia change goes in as a new patch: its own commit, on top of the stack, in
upstream's style, touching upstream code only as far as the change needs.
Gaia's own files (`GAIA.md`, `RELEASES.md`, `gaia/`, `.github/workflows/gaia-release.yml`) are never mixed into a patch, and a patch
never mixes a Gaia-only behaviour into upstream code. Never push to upstream
from this clone; the fork's remote is `origin`.
