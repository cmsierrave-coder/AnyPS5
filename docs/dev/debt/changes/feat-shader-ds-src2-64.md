# shader

## change [DS src2 operations]

- [DS src2 operations](../../../core/shader/recompiler/Translation/src/MemoryInstructions/SharedMemoryInstructions.cpp) (`ds_*_src2_*`, GFX10.1) use the [LLVM GFX10 encodings](https://github.com/llvm/llvm-project/blob/llvmorg-19.1.0/llvm/lib/Target/AMDGPU/DSInstructions.td#L1526-L1555). They read `DS[B]` and then update `DS[A]` with the corresponding LDS operation. `B = A + 4 * sext(offset1[6:0]:offset0)` for every width. Misaligned `A` skips the operation. Misaligned or out-of-bounds `B` reads zero, as [measured on gfx1010](https://github.com/boykopovar/AnyPS5/pull/19452#issuecomment-7108603690) (RX 5700 XT, single-lane wave32). The f32 forms gave the same result as `ds_add/min/max_f32` there. The f64 forms reuse the existing LDS min/max rules and need gfx1013 measurements of NaNs, signed zero and denormals. The `offset1[7]` form and GDS throw.
