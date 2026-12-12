set -euo pipefail
r=core/relinker
d=$r/domain/include/domain
t=$d/Types.hpp
c=$r/codegen
src=$c/src/x86/X64InstructionDecoder.cpp
targets=(decoder_length_tests length_changing_rewriter_tests)
git restore --source=0c8c74bee653afb1629b534bf93bb570fe5ed951 -- "$r"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DANYPS5_RELINKER_ONLY=ON -DBUILD_TESTING=ON
run(){
 /usr/bin/time -f "MARK $mode $1 wall=%e childRSS=%M" ninja -C build -j4 "${targets[@]}" | tee /tmp/res
 echo "MARK $mode $1 objects=$(grep -c 'Building CXX' /tmp/res) links=$(grep -c Linking /tmp/res)"
}
for mode in base new; do
 if [[ $mode == new ]]; then git restore -- "$r"; ninja -C build -t clean "${targets[@]}"; fi
 run fresh
 run noop
 flags=(-std=c++20 -O3 -DNDEBUG -I$r/domain/include -I$c/include)
 for h in $c/include/codegen/{CodegenTypes,CodegenException,IInstructionScanner,x86/{LengthChangingFixups,StubBodyBuilder,Amd64OnlySubstitutionTypes}}.hpp "$t"; do
 g++ "${flags[@]}" -x c++ -fsyntax-only "$h"
 done
 for file in "$src" $c/src/x86/{AndnLowering,LengthChangingFixups}.cpp; do
 echo "MARK $mode $file bytes=$(g++ "${flags[@]}" -E -P "$file" | wc -c) deps=$(g++ "${flags[@]}" -M "$file" | tr ' ' '\n' | grep -c '^/')"
 for i in 1 2 3; do /usr/bin/time -f "MARK $mode $file $i wall=%e childRSS=%M" g++ "${flags[@]}" -c "$file" -o /tmp/unit.o; done
 echo "MARK $(stat -c%s /tmp/unit.o) $(sha256sum /tmp/unit.o) templates=$(nm -C /tmp/unit.o | grep -c '<')"
 g++ "${flags[@]}" -ftime-report -c "$file" -o /tmp/unit.o 2>&1 | grep -E 'phase parsing|phase opt|template instantiation|TOTAL'
 done
 touch "$t"; run types
 touch "$src"; run source
 if [[ $mode == new ]]; then touch "$d/AddressTypes.hpp"; run aliases; fi
 ctest --test-dir build --no-tests=error -R '^(decoder_length|length_changing_rewriter)$' --output-on-failure
 awk -F '\t' '$4 ~ /_tests$/ {print "LINK ms",$4,$2-$1}' build/.ninja_log
done
g++ "${flags[@]}" -x c++ -fsyntax-only "$d/AddressTypes.hpp"
ninja -C build -j4 andn_lowering_tests mulx_lowering_tests amd64_only_converter_tests
ctest --test-dir build --no-tests=error -R '^(andn_lowering|mulx_lowering|amd64_only_converter)$' --output-on-failure
