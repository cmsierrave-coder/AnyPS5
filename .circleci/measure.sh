set -eo pipefail
f=core/libs/prx/libkernel/include/Api.hpp
for mode in base new; do
 if [[ $mode == base ]]; then git restore --source=0c8c74bee65 -- "$f"; else git restore -- "$f"; fi
 printf '#include "prx/libkernel/include/Api.hpp"\n' >/tmp/api.cpp
 for file in /tmp/api.cpp core/libs/prx/libkernel/Pthread/Posix/Attr.cpp; do
 args=(-Icore/libs -O3 -DNDEBUG -std=c++20)
 echo "MARK $mode $file bytes=$(g++ "${args[@]}" -E -P "$file" | wc -c)"
 for i in 1 2 3; do /usr/bin/time -f "MARK $mode $file $i wall=%e childRSS=%M" g++ "${args[@]}" -c "$file" -o /tmp/test.o || break; done
 done
done
g++ -std=c++20 -Icore/libs -fsyntax-only /tmp/api.cpp
g++ -std=c++20 -x c++ -fsyntax-only core/libs/prx/libkernel/Pthread/include/Barrier.hpp
