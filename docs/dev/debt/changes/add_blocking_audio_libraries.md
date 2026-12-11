# libSceAudiodec.native

## change [libSceAudiodec.native pending exports]

- [libSceAudiodec.native pending exports](../../../core/libs/prx/libSceAudiodec.native/Export.cpp) - `sceAudiodecInitialize`, `sceAudiodecTerminate`, `sceAudiodecGetContext`, `sceAudiodecRegisterCodec`, `sceAudiodecUnregisterCodec`, `sceAudiodecCreateDecoderEx`, `sceAudiodecDeleteDecoderEx`, `sceAudiodecClearContextEx`, and the seven decode variants (`Decode2`, `Decode2Ex`, `Decode2WithPriority`, `Decode2WithPriorityEx`, `DecodeEx`, `DecodeWithPriority`, `DecodeWithPriorityEx`) now run against the host `Audiodec::Decoder` backend for AT9 (1), MP3 (2), and M4AAC (3). Priority (20..100) is validated without scheduling, and `Decode2` shares the same float/16-bit decoder path as `Decode`. Unsupported codecs (4, 6, 10, 11, 12 beyond the 11/12 flag shortcut), Ajm/Ajmi service calls, and the write lock on registration remain unimplemented.

# libSceOpusCeltEnc

## change [sceOpusCeltEncCtl, sceOpusCeltMultistreamEncCreate, sceOpusCeltMultistreamEncCtl and sceOpusCeltMultistreamEncCreateEx]

- [sceOpusCeltEncCtl, sceOpusCeltMultistreamEncCreate, sceOpusCeltMultistreamEncCtl and sceOpusCeltMultistreamEncCreateEx](../../../core/libs/prx/libSceOpusCeltEnc/Export.cpp) now dispatch standard libopus encoder CTL requests (4000..4047) via `opus_encoder_ctl` and `opus_multistream_encoder_ctl` and back multistream encoders with `opus_multistream_encoder_create`; unmapped CTL requests (`-1`, `-2`, and unused numbers) still throw through `NotImplemented_nid_no_patch`. Multistream state layout beyond the instance id at +0x00 and marker at +0x98 is not populated, and console parity is unmeasured.

## change [sceOpusCeltEncEncodeWithPriority and sceOpusCeltEncEncodeFloatWithPriority]

- [sceOpusCeltEncEncodeWithPriority and sceOpusCeltEncEncodeFloatWithPriority](../../../core/libs/prx/libSceOpusCeltEnc/Export.cpp) validate priority (20..100) and delegate encoding to `libopus` without AJM priority scheduling; console parity is unmeasured.

# libSceOpusSilkEnc

## change [sceOpusSilkEncCtl and sceOpusSilkEncCancel]

- [sceOpusSilkEncCtl and sceOpusSilkEncCancel](../../../core/libs/prx/libSceOpusSilkEnc/Export.cpp) - `sceOpusSilkEncCtl` now dispatches standard libopus encoder CTL requests (4000..4031) via `opus_encoder_ctl`, while unmapped requests (`-2`, `-1`, `11002`, `11003`) and `sceOpusSilkEncCancel` still throw through `NotImplemented_nid_no_patch`. Console parity is unmeasured.

## change [sceOpusSilkEncEncodeWithPriority, sceOpusSilkEncEncodeFloatWithPriority, sceOpusSilkEncEncodeWithPriorityAndTimeout and sceOpusSilkEncEncodeFloatWithPriorityAndTimeout]

- [sceOpusSilkEncEncodeWithPriority, sceOpusSilkEncEncodeFloatWithPriority, sceOpusSilkEncEncodeWithPriorityAndTimeout and sceOpusSilkEncEncodeFloatWithPriorityAndTimeout](../../../core/libs/prx/libSceOpusSilkEnc/Export.cpp) validate priority (20..100) and delegate to `libopus` without AJM scheduling; the timeout variants encode synchronously for the infinite timeout `0xFFFFFFFF` and throw through `NotImplemented_nid_no_patch` for finite timeouts. Console parity is unmeasured.
