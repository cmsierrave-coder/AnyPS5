# libSceHttp

## change [sceHttpDbgShowStat]

- [sceHttpDbgShowStat](../../../core/libs/prx/libSceHttp/Export.cpp) (libSceHttp) - the contents of a report on initialized firmware are unverified. A [PS5 Pro payload process on firmware 13.60](https://github.com/boykopovar/AnyPS5/pull/25335#issuecomment-7070747871) showed the memory pool, connection and request sections with no arguments and no stable return value. The host declares the four display exports void and reports its own HTTP state to standard output.

## change [sceHttpDbgShowConnectionStat]

- [sceHttpDbgShowConnectionStat](../../../core/libs/prx/libSceHttp/Export.cpp) (libSceHttp) - the firmware's definition of an active connection is unverified. The host counts live connection handles in the offline backend.

## change [sceHttpDbgShowRequestStat]

- [sceHttpDbgShowRequestStat](../../../core/libs/prx/libSceHttp/Export.cpp) (libSceHttp) - the firmware's definition of a current request is unverified. The host counts live request handles in the offline backend.

## change [sceHttpDbgShowMemoryPoolStat]

- [sceHttpDbgShowMemoryPoolStat](../../../core/libs/prx/libSceHttp/Export.cpp) (libSceHttp) - firmware pool counters after initialization are unverified. The host reports zero used bytes because the guest pools do not back its allocations. Maximum bytes are the sum of the configured sizes of live contexts, saturated at the largest 64-bit unsigned value.
