```sh
cmake -S llvm -B build -DCMAKE_BUILD_TYPE=Release -DLLVM_TARGETS_TO_BUILD='AMDGPU;X86' -DLLVM_INCLUDE_TESTS=ON -DDARM_WITH_HIGHS=ON -DHIGHS_DIR="$HIGHS_DIR"
cmake --build build --target opt FileCheck DispatchPointTests --parallel
build/unittests/Transforms/CFMelder/DispatchPointTests
python3 scripts/v7/verify.py --v7 build/bin/opt --suite filecheck --out "$RESULTS/tests"
python3 scripts/v7/verify.py --v7 build/bin/opt --inputs "$INPUTS_JSON" --g4 --jobs 8 --out "$RESULTS/gates"
build/bin/opt -cfmelder -verify -S "$INPUT_LL" -o "$RESULTS/v7.ll"
scripts/rocm_compile_asm.sh "$RESULTS/v7.ll" "$RESULTS/v7.s" --hsaco-out "$RESULTS/v7.hsaco"
python3 scripts/v7/benchmark.py build --inputs "$BENCH_INPUTS_JSON" --out "$RESULTS" --eval "$BENCH_SOURCES" --common-opt build/bin/opt --v7 build/bin/opt --darm "$DARM_OPT"
python3 scripts/v7/benchmark.py gpu --inputs "$BENCH_INPUTS_JSON" --out "$RESULTS" --eval "$BENCH_SOURCES" --runners "$BENCH_RUNNERS" --fixtures "$BENCH_FIXTURES_JSON" --gpu-lock "$GPU_LOCK"
python3 scripts/v7/benchmark.py summarize --inputs "$BENCH_INPUTS_JSON" --out "$RESULTS" --eval "$BENCH_SOURCES"
```
