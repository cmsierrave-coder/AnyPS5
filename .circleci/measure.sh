set -euo pipefail
r=core/libs/prx/libkernel
f=$r/include/Api.hpp
git rev-parse HEAD
for mode in base new; do
 if [[ $mode == base ]]; then git restore --source=0c8c74bee65 -- "$r" core/libs/tests; else git restore -- "$r" core/libs/tests; fi
 mkdir "$mode"
 {
 echo 'rule cc'
 echo '  command = g++ -Icore/libs -std=c++20 -O3 -DNDEBUG -MD -MF $out.d -c $in -o $out'
 echo '  depfile = $out.d'
 echo '  deps = gcc'
 for file in $r/System/src/{SoftwareVersion,ThermalSensors}.cpp $r/Pthread/Posix/{Attr,Barrier,Spinlock}.cpp core/libs/tests/{GuestKernelSpinlockBounds,GuestPthreadBarrier}.cpp; do
 echo "build $mode/$(basename "$file").o: cc $file"
 done
 } >build.ninja
 run(){
 /usr/bin/time -f "MARK $mode $1 wall=%e childRSS=%M" ninja -j4 | tee /tmp/out
 echo "MARK $mode $1 objects=$(grep -c 'g++' /tmp/out)"
 }
 run fresh
 run noop
 if [[ $mode == base ]]; then touch "$f"; else touch "$r/Pthread/include/Barrier.hpp"; fi
 run barrier
 touch "$r/Pthread/Posix/Spinlock.cpp"; run source
 touch "$f"; run public
 for file in $r/System/src/SoftwareVersion.cpp core/libs/tests/GuestKernelSpinlockBounds.cpp; do
 args=(-Icore/libs -std=c++20 -O3 -DNDEBUG)
 echo "MARK $mode $file bytes=$(g++ "${args[@]}" -E -P "$file" | wc -c)"
 for i in 1 2 3; do /usr/bin/time -f "MARK $mode $file $i wall=%e childRSS=%M" g++ "${args[@]}" -c "$file" -o /tmp/probe.o; done
 sha256sum /tmp/probe.o
 done
done
