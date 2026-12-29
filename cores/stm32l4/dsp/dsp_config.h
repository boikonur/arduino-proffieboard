// Match the Cortex-M4F configuration in the ARM CMSIS 4.5 GCC project.
// The packed SIMD loads use type-punning. Keep the DSP double-precision
// constants and floating-point semantics independent of the sketch flags.
#pragma GCC optimize ("no-strict-aliasing", "no-single-precision-constant", "no-fast-math")
#define ARM_MATH_CM4
#define ARM_MATH_MATRIX_CHECK
#define ARM_MATH_ROUNDING
#define UNALIGNED_SUPPORT_DISABLE
