# CMSIS-DSP sources

The [ARM CMSIS 4.5.0 source tree](https://github.com/ARM-software/CMSIS_4/tree/f25cf2c15304ad872a5b9761651d3f57d6202906/CMSIS/DSP_Lib/Source)
supplies the 271 C files and one assembly file under [DSP](DSP).
The import preserves the upstream bytes and license notices, including line endings.
The existing `arm_math.h`, `arm_common_tables.h` and `arm_const_structs.h` match this release.

Arduino compiles [one C file per DSP category](../../cores/stm32l4/dsp) to limit the number
of compiler and archiver invocations. Each group includes the corresponding upstream
sources and [Cortex-M4F settings](../../cores/stm32l4/dsp/dsp_config.h).
The assembly wrapper marks two Thumb function symbols so GCC can link bit reversal
from C. All inputs are local. Ordinary builds need no CMSIS download or import step.

## Checking or updating the import

1. In a separate checkout of `ARM-software/CMSIS_4`, export the upstream files into an empty staging directory.

   ```sh
   git archive --format=tar -o dsp.tar f25cf2c15304ad872a5b9761651d3f57d6202906 CMSIS/DSP_Lib/Source
   mkdir staging
   tar -xf dsp.tar -C staging
   ```

2. Compare the `.c` and `.S` files under `staging/CMSIS/DSP_Lib/Source` with `DSP/`, keeping the relative paths. For a version update, check the matching headers, license and compiler settings. Keep local adjustments in the wrappers. Update the source link and group includes as needed.
3. [check_dsp_sources](../../tests/run.py) checks that the groups cover each file once. It hashes the sorted relative paths (UTF-8, slash separators), each followed by a zero byte and the raw SHA-256 digest of that file. Update the expected digest only after verifying the new upstream tree. Run the [regression suite](../../tests/README.md) to exercise a Q15 FFT including the assembly step.
