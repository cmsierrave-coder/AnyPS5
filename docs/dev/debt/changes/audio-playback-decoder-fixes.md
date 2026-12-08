# libSceAudioOut

## add Functional

- [AudioOut2 short playback](../../../core/libs/prx/libSceAudioOut/src/AudioOut2Context.cpp) - when submissions stop for the host's 40 ms priming interval, the SDL callback mixes the last queued grain and plays a short residual buffer. The interval and the treatment of short queues are host playback policy. Console timing was not measured.

# libSceOpusDec

## add Functional

- [Opus and CELT float decoding](../../../core/libs/prx/libSceOpusDec/include/OpusDecoder.hpp) - the float exports use the bundled [libopus float decoder](https://github.com/xiph/opus/blob/22244de5a79bd1d6d623c32e72bf1954b56235be/include/opus.h), including packet-loss concealment. Float values and clipping behavior have not been compared with the console's AJM-backed decoder.

# libSceAvPlayer

## add Functional

- [Audio on seek](../../../core/libs/prx/libSceAvPlayer/src/Source.cpp) - decoded PCM whose frame straddles the seek target starts at the first sample on or after that target, using the library's millisecond time base. Sample-level console seek behavior and rounding are unmeasured.

# libSceAjm.native

## add Functional

- [Buffered Opus output](../../../core/libs/prx/libSceAjm.native/src/Ajm.cpp) - PCM queued between jobs is emitted in whole interleaved frames, matching the initial Opus write. Console results for a capacity that ends inside a PCM frame are unmeasured.

# libSceAudiodec.native

## add Functional

- [Decoder output validation](../../../core/libs/prx/libSceAudiodec.native/Export.cpp) - output capacity and result structures are checked before consuming decoder input. The existing bad-pointer errors are used for unwritable destinations as a host-safety fallback. The console's handling of read-only output and an output mapping changed during decode is unmeasured.
