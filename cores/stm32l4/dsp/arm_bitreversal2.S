// The upstream GCC branch labels both functions without a symbol type.
// Mark their Thumb entry points for calls from LTO-compiled transforms.
.thumb
.type arm_bitreversal_16, %function
.type arm_bitreversal_32, %function
#include "../../../system/CMSIS/DSP/TransformFunctions/arm_bitreversal2.S"
