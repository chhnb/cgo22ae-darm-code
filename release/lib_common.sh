#!/usr/bin/env bash
# Common pure-Bash helpers for release/run_table1.sh, run_table2.sh, run_all.sh.

median_stream() {
  sort -g | awk '
    { a[++n] = $1 }
    END {
      if (n == 0) exit 1
      if (n % 2 == 1) printf "%.6f\n", a[(n + 1) / 2]
      else printf "%.6f\n", (a[n / 2] + a[n / 2 + 1]) / 2.0
    }'
}

geomean_stream() {
  awk '
    $1 + 0 > 0 { s += log($1); n++ }
    END {
      if (n == 0) printf "N/A\n"
      else printf "%.4f\n", exp(s / n)
    }'
}

ratio_val() {
  awk -v a="$1" -v b="$2" 'BEGIN { if (a+0 > 0 && b+0 > 0) printf "%.4f\n", a / b; else printf "\n" }'
}

strip_for_llvm12() {
  local src="$1" dst="$2"
  sed -E 's/-G1-ni:/-ni:/g; s/\bpoison\b/undef/g; s/ mustprogress//g' "$src" > "$dst"
}

restore_g1_for_rocm63() {
  local src="$1" dst="$2"
  sed -E '/^target datalayout/ { /-G1/! s/-ni:/-G1-ni:/; }' "$src" > "$dst"
}

# Link ROCm 6.3.4 device bitcode if IR declares @__ocml_* or @__ockl_*
link_ocml_rocm63_if_needed() {
  local rocm63="$1" in_ll="$2" out_bc="$3" log_file="$4"
  if ! grep -qE '^declare .*@__oc(ml|kl)_' "$in_ll"; then
    echo "$in_ll"
    return 0
  fi
  local bc_dir="$rocm63/amdgcn/bitcode"
  [ -d "$bc_dir" ] || bc_dir="$rocm63/lib/llvm/lib/clang/18/lib/amdgcn/bitcode"
  local bcs=()
  for f in ocml.bc ockl.bc oclc_daz_opt_off.bc oclc_finite_only_off.bc \
           oclc_unsafe_math_off.bc oclc_correctly_rounded_sqrt_on.bc \
           oclc_wavefrontsize64_on.bc oclc_isa_version_906.bc; do
    [ -f "$bc_dir/$f" ] && bcs+=("$bc_dir/$f")
  done
  "$rocm63/llvm/bin/llvm-link" "$in_ll" -only-needed "${bcs[@]}" -o "$out_bc" >"$log_file" 2>&1
  echo "$out_bc"
}

# Lower IR to gfx906 code object (.hsaco) via ROCm 6.3.4 llc + ld.lld
lower_rocm63_hsaco() {
  local rocm63="$1" in_ll="$2" out_dir="$3" tag="$4" opt_lvl="${5:--O3}" add_g1="${6:-1}"
  local llc_in="$out_dir/$tag.llc.ll"
  if [ "$add_g1" = "1" ]; then
    restore_g1_for_rocm63 "$in_ll" "$llc_in"
  else
    cp "$in_ll" "$llc_in"
  fi
  local linked
  linked="$(link_ocml_rocm63_if_needed "$rocm63" "$llc_in" "$out_dir/$tag.linked.bc" "$out_dir/$tag.linkbc.log")"
  "$rocm63/llvm/bin/llc" "$opt_lvl" \
    -mtriple=amdgcn-amd-amdhsa -mcpu=gfx906 \
    -mattr=+sramecc,-xnack --amdhsa-code-object-version=5 \
    -filetype=obj "$linked" -o "$out_dir/$tag.dev.o" >"$out_dir/$tag.llc.log" 2>&1
  "$rocm63/llvm/bin/ld.lld" -flavor gnu --no-undefined -shared \
    -o "$out_dir/$tag.hsaco" "$out_dir/$tag.dev.o" >"$out_dir/$tag.lld.log" 2>&1
}

# Bundle device .hsaco into host HIP executable via ROCm 6.3.4
bundle_and_link_hip() {
  local rocm63="$1" co="$2" main_cu="$3" inc_dir="$4" out_dir="$5" tag="$6"
  local opt_lvl="$7" extra_host_flags="$8" extra_link_objs="$9" extra_link_libs="${10}"
  local hipfb="$out_dir/$tag.hipfb"
  local host_o="$out_dir/$tag.host.o"
  local exe="$out_dir/exe_$tag"

  "$rocm63/llvm/bin/clang-offload-bundler" \
    -type=o -bundle-align=4096 \
    -targets=host-x86_64-unknown-linux,hipv4-amdgcn-amd-amdhsa--gfx906 \
    -input=/dev/null -input="$co" -output="$hipfb" >"$out_dir/$tag.bundle.log" 2>&1

  # shellcheck disable=SC2086
  "$rocm63/llvm/bin/clang++" -x hip --cuda-host-only --offload-arch=gfx906 \
    --rocm-path="$rocm63" -I"$rocm63/include" -I"$inc_dir" -D__HIP_PLATFORM_AMD__ \
    "$opt_lvl" -std=c++17 $extra_host_flags \
    -Xclang -fcuda-include-gpubinary -Xclang "$hipfb" \
    -c "$main_cu" -o "$host_o" >"$out_dir/$tag.host.log" 2>&1

  # shellcheck disable=SC2086
  "$rocm63/llvm/bin/clang++" "$opt_lvl" $extra_host_flags "$host_o" $extra_link_objs \
    -L"$rocm63/lib" -Wl,-rpath,"$rocm63/lib" -lamdhip64 -lm $extra_link_libs \
    -o "$exe" >"$out_dir/$tag.link.log" 2>&1
}

# Compile HIP device source to LLVM 12 IR via ROCm 4.2 clang++
compile_rocm42_ir() {
  local rocm42="$1" gcc14_fix="$2" cu_file="$3" inc_dir="$4" out_ll="$5" log_file="$6"
  shift 6
  local raw_ll="${out_ll%.ll}.raw.ll"
  "$rocm42/llvm/bin/clang++" -x hip --cuda-device-only --offload-arch=gfx906 \
    --rocm-path="$rocm42" --rocm-device-lib-path="$rocm42/amdgcn/bitcode" \
    -I"$rocm42/hip/include" -I"$rocm42/include" -I"$inc_dir" \
    -D__HIP_PLATFORM_AMD__ -O3 -std=c++17 -include "$gcc14_fix" \
    "$@" -S -emit-llvm "$cu_file" -o "$raw_ll" >"$log_file" 2>&1
  strip_for_llvm12 "$raw_ll" "$out_ll"
}
