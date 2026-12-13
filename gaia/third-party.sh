#!/usr/bin/env bash
# Writes what a Gaia release zip carries about the code others wrote:
#
#   <out>/LICENSE                    this repository's own licence
#   <out>/THIRD-PARTY-NOTICES.txt    every component compiled into the zip:
#                                    version, licence, which licenses/ file
#   <out>/licenses/<name>.txt        each component's licence text, or the
#                                    statement its source makes
#
# for one kind of zip (cpu, cuda, vulkan or rocm), from gaia/third-party.txt
# and this source tree. It fails if a file, an excerpt's first or last line,
# a version or a submodule the list names is not in the tree as stated, or a
# toolkit header the list names is not in the job's toolkit, so the notices
# cannot silently go stale.
#
#   gaia/third-party.sh <cpu|cuda|vulkan|rocm> <out>
set -euo pipefail

fail() { echo "third-party.sh: $*" >&2; exit 1; }

[ $# -eq 2 ] || fail "usage: gaia/third-party.sh <cpu|cuda|vulkan|rocm> <out>"
target=$1
out=$2
case $target in
  cpu|cuda|vulkan|rocm) ;;
  *) fail "unknown kind of zip: $target (cpu, cuda, vulkan or rocm)" ;;
esac
[ ! -e "$out" ] || fail "$out already exists"

cd "$(git rev-parse --show-toplevel)"
table=gaia/third-party.txt
[ -f "$table" ] || fail "$table is missing"

SD_BASE=$(sed -n 's/^Upstream base: `\(.*\)`$/\1/p' GAIA.md)
[ -n "$SD_BASE" ] || fail "GAIA.md names no upstream base"
SD_COMMIT=$(git rev-parse HEAD)
CUDA_ROOT=${CUDA_ROOT:-/usr/local/cuda}
export SD_BASE SD_COMMIT CUDA_ROOT

# $NAME in a value, from the environment; an unset one fails
expand() {
  local s=$1 r='\$([A-Z_][A-Z0-9_]*)' name
  while [[ $s =~ $r ]]; do
    name=${BASH_REMATCH[1]}
    [ -n "${!name:-}" ] || fail "$name is not set (needed for: $1)"
    s=${s/"\$$name"/"${!name}"}
  done
  printf '%s' "$s"
}

# the excerpt of a file from the first line holding one text to the next
# line holding another, both included
excerpt() {
  awk -v from="$2" -v to="$3" '
    !on && index($0, from) { on = 1 }
    on { print; if (index($0, to)) { found = 1; exit } }
    END { exit found ? 0 : 1 }' "$1"
}

# a file's leading comment: one /* */ block or one run of // lines
leading() {
  awk '
    state == 0 && /^[ \t]*$/ { next }
    state == 0 && /^#pragma once/ { next }
    state == 0 && /^[ \t]*\/\*/ { state = 1 }
    state == 0 && /^[ \t]*\/\// { state = 2 }
    state == 0 { exit }
    state == 1 { print; if (/\*\//) exit; next }
    state == 2 { if (/^[ \t]*\/\//) { print; next } exit }' "$1"
}

mkdir -p "$out/licenses"
cp LICENSE "$out/LICENSE"
entries=$(mktemp)
trap 'rm -f "$entries"' EXIT
count=0

# one licenses/ file; the same name twice is a fault in the list
place() {
  [ ! -e "$out/licenses/$1" ] || fail "two components write licenses/$1"
  cat > "$out/licenses/$1"
  [ -s "$out/licenses/$1" ] || fail "licenses/$1 came out empty"
}

stanza() {
  [ -n "$name" ] || return 0
  [ -n "$licence" ] || fail "$name: no licence line"
  [ -n "$in" ] || fail "$name: no in line"
  if [ "$targets" != all ] && [[ ",$targets," != *",$target,"* ]]; then
    return 0
  fi
  local v="" file text src from to rest dest alts must alt found p t spdx="" lic
  local texts=()
  if [ -n "$version" ]; then
    v=$(expand "$version")
  fi
  if [ -n "$check" ]; then
    file=${check%% | *}
    text=${check#* | }
    [ -f "$file" ] || fail "$name: $file is missing"
    grep -qF -- "$text" "$file" || fail "$name: $file no longer holds \"$text\" (the version in the list is stale)"
  fi
  if [ -n "$pin" ]; then
    p=$(git ls-tree HEAD -- "$pin" | awk '$2 == "commit" { print $3 }')
    [ -n "$p" ] || fail "$name: $pin is not a submodule of this tree"
    v="${v:+$v, }git submodule $pin at $p"
  fi
  for rest in "${files[@]}"; do
    src=${rest%% -> *}
    dest=${rest##* -> }
    [ -f "$src" ] || fail "$name: $src is missing"
    place "$dest" < "$src"
    texts+=("licenses/$dest (the whole of $src)")
  done
  for rest in "${excerpts[@]}"; do
    dest=${rest##* -> }
    rest=${rest% -> *}
    src=${rest%% | *}
    rest=${rest#* | }
    from=${rest%% | *}
    to=${rest#* | }
    [ -f "$src" ] || fail "$name: $src is missing"
    { printf 'From %s, as written there:\n\n' "$src"
      excerpt "$src" "$from" "$to" || fail "$name: $src has no lines from \"$from\" to \"$to\""
    } | place "$dest"
    texts+=("licenses/$dest (from $src)")
  done
  for rest in "${heads[@]}"; do
    dest=${rest##* -> }
    rest=${rest% -> *}
    alts=${rest%% | *}
    must=${rest#* | }
    found=""
    while [ -n "$alts" ]; do
      alt=${alts%% ; *}
      [ "$alt" = "$alts" ] && alts="" || alts=${alts#* ; }
      p=$(expand "$alt")
      if [ -f "$p" ]; then found=$alt; break; fi
    done
    [ -n "$found" ] || fail "$name: none of ${rest%% | *} is in the toolkit"
    p=$(expand "$found")
    leading "$p" | grep -qF -- "$must" || fail "$name: the leading comment of $p does not hold \"$must\""
    spdx=$(leading "$p" | sed -n 's/.*SPDX-License-Identifier:[ ]*//p' | sed -n '1p')
    { printf 'From the build toolkit'"'"'s %s, its leading comment:\n\n' "$found"
      leading "$p"
    } | place "$dest"
    texts+=("licenses/$dest (from the toolkit's $found)")
  done
  for src in "${nones[@]}"; do
    [ -e "$src" ] || fail "$name: $src is missing"
    texts+=("none: $src states no licence")
  done
  [ ${#texts[@]} -gt 0 ] || fail "$name: no file, lines, head or none line"
  # @SPDX@: what a toolkit header's own SPDX line says, as that version says it
  lic=${licence//@SPDX@/${spdx:-no SPDX identifier, see its text}}
  count=$((count + 1))
  {
    printf '%d. %s\n' "$count" "$name"
    [ -z "$v" ] || printf '   Version:  %s\n' "$v"
    printf '   Licence:  %s\n' "$lic"
    printf '   Text:     %s\n' "${texts[0]}"
    for t in "${texts[@]:1}"; do printf '             %s\n' "$t"; done
    printf '   In:       %s\n' "$in"
    [ -z "$note" ] || printf '   Note:     %s\n' "$note"
    printf '\n'
  } >> "$entries"
}

reset() {
  name="" targets=all version="" check="" pin="" licence="" in="" note=""
  files=() excerpts=() heads=() nones=()
}

reset
while IFS= read -r line || [ -n "$line" ]; do
  case $line in
    '#'*) continue ;;
    '') stanza; reset; continue ;;
  esac
  key=${line%%: *}
  value=${line#*: }
  [ "$key" != "$line" ] || fail "$table: a line with no key: $line"
  case $key in
    name) name=$value ;;
    targets) targets=$value ;;
    version) version=$value ;;
    version-check) check=$value ;;
    pin) pin=$value ;;
    licence) licence=$value ;;
    in) in=$value ;;
    note) note=$value ;;
    file) files+=("$value") ;;
    lines) excerpts+=("$value") ;;
    head) heads+=("$value") ;;
    none) nones+=("$value") ;;
    *) fail "$table: unknown key $key" ;;
  esac
done < "$table"
stanza

case $target in
  cpu) kind="a processor zip: ggml's processor variants, no GPU backend." ;;
  cuda) kind="a CUDA zip: ggml's CUDA backend (libggml-cuda.so, ggml's own code) and the CUDA code of libstable-diffusion.so. No NVIDIA library is in it: the CUDA runtime, cuBLAS and the driver come from the machine or Gaia's runtimes, under NVIDIA's terms." ;;
  vulkan) kind="a Vulkan zip: ggml's Vulkan backend (libggml-vulkan.so, ggml's own code, its shaders compiled in). The Vulkan loader and drivers are not in it: they come from the machine." ;;
  rocm) kind="a ROCm zip: ggml's HIP backend (libggml-hip.so, ggml's own code) and the HIP code of libstable-diffusion.so. HIP, hipBLAS and rocBLAS are not in it: they come from the machine." ;;
esac

{
  printf 'THIRD-PARTY NOTICES\n\n'
  printf 'This zip is stable-diffusion.cpp as built by Gaia'"'"'s fork\n'
  printf '(https://github.com/BudEcosystem/stable-diffusion.cpp, branch gaia) at commit\n'
  printf '%s, upstream %s with Gaia'"'"'s patches.\n' "$SD_COMMIT" "$SD_BASE"
  printf 'It is %s\n\n' "$kind"
  printf 'stable-diffusion.cpp is under the MIT licence (LICENSE). The zip also holds the\n'
  printf 'code below, written by others and compiled into its files. Each entry gives\n'
  printf 'its version, its licence as its source states it, and the file under licenses/\n'
  printf 'that holds its licence text or the statement its source makes. Written by\n'
  printf 'gaia/third-party.sh from gaia/third-party.txt and the source tree at that commit.\n\n'
  cat "$entries"
} > "$out/THIRD-PARTY-NOTICES.txt"

echo "third-party.sh: $count components for a $target zip in $out"
