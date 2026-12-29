"""Compile this checkout in an isolated sketchbook. Never upload a sketch."""
import argparse
import csv
from hashlib import sha256
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from elftools.elf.elffile import ELFFile
from check_elf import check_image, FLASH, symbols
from check_watchdog import check_watchdog

TESTS = Path(__file__).resolve().parent
ROOT = TESTS.parent
BOARDS = {1: 'Proffieboard-L433CC', 2: 'ProffieboardV2-L433CC', 3: 'ProffieboardV3-L452RE'}
WATCHDOG = {'off': 0, '4s': 4000, '8s': 8000, '16s': 16000, '32s': 32000}


def check_dsp_sources():
    """Verify the upstream import and ensure every source is built exactly once."""
    root = ROOT / 'system/CMSIS/DSP'
    files = sorted(p.relative_to(root).as_posix() for p in root.rglob('*') if p.is_file())
    digest = sha256()
    for name in files:
        digest.update(name.encode() + b'\0' + sha256((root / name).read_bytes()).digest())
    # See system/CMSIS/README.md for the upstream commit and refresh procedure.
    expected = 'c8834988f7a8421472945505a683d60f4759321ff404426e69eebad1eea4ab50'
    assert digest.hexdigest() == expected, f'Unexpected CMSIS-DSP source digest: {digest.hexdigest()}'
    wrappers = ROOT / 'cores/stm32l4/dsp'
    prefix = '#include "../../../system/CMSIS/DSP/'
    includes = [line.removeprefix(prefix).removesuffix('"') for p in wrappers.iterdir() if p.suffix in ('.c', '.S')
                for line in p.read_text().splitlines() if line.startswith(prefix)]
    assert sorted(includes) == files, 'Check CMSIS-DSP source groups for missing or duplicate files'


def check_board_package():
    check_dsp_sources()
    for folder in ('cores', 'variants', 'system', 'libraries'):
        binaries = [p for p in (ROOT / folder).rglob('*') if p.suffix.lower() in ('.a', '.o', '.obj', '.lib')]
        assert not binaries, f'Unexpected precompiled firmware inputs: {binaries}'
    properties = dict(line.split('=', 1) for line in (ROOT / 'boards.txt').read_text().splitlines()
                      if '=' in line and not line.startswith('#'))
    models = {key.split('.')[0] for key in properties if key.endswith('.name')}
    assert models == set(BOARDS.values()), f'Unexpected Arduino board list: {models}'
    variants = ROOT / 'variants'
    selected = {properties[model + '.build.variant'] for model in models}
    assert len(selected) == len(models)
    assert selected == {p.name for p in variants.iterdir() if p.is_dir()}
    for model in models:
        prefix = model + '.menu.watchdog.'
        choices = [key[len(prefix):] for key in properties
                   if key.startswith(prefix) and '.' not in key[len(prefix):]]
        assert choices == list(WATCHDOG), (model, choices)
        for choice, ms in WATCHDOG.items():
            assert properties[prefix + choice + '.build.watchdog_ms'] == str(ms)
        variant = variants / properties[model + '.build.variant']
        for setting in ('.build.ldscript', '.build.openocdscript'):
            file = variant / properties[model + setting]
            assert file.is_file(), f'{model} references a missing file: {file}'


def boundaries(gcc, out, board):
    """Measure the real script overhead, then vary a RAM initializer by one byte."""
    variant = ['STM32L433CC-Proffieboard', 'STM32L433CC-ProffieboardV2',
               'STM32L452RE-ProffieboardV3'][board - 1]
    script, = (ROOT / 'variants' / variant / 'linker_scripts').glob('*.ld')
    cc = gcc / 'bin' / 'arm-none-eabi-gcc'
    flags = [cc, '-mcpu=cortex-m4', '-mthumb', '-nostdlib']
    cmd = [*flags, '-T', script, '-x', 'assembler', '-', '-o', 'boundary.elf']
    # Fill SRAM1 including the stack. Only an ordinary sketch can use the
    # contiguous alias for one more byte when the dedicated bank is empty.
    general = (128 if board == 3 else 48) * 1024
    bank = (32 if board == 3 else 16) * 1024
    for dedicated in (False, True):
        for extra in (0, 1):
            source = ('.text\n.global Reset_Handler\nReset_Handler: b .\n'
                      '.section .stack,"aw",%nobits\n.space 1024\n'
                      f'.bss\n.space {general - 1024 + extra}\n')
            if dedicated:
                source += '.section .backup,"aw"\n.word 1\n'
            result = subprocess.run(cmd, input=source, cwd=out, text=True, capture_output=True)
            if dedicated and extra:
                assert result.returncode and 'RAM overflow into stack or SRAM2' in result.stderr, result.stderr
            else:
                assert not result.returncode, result.stderr
                with (out / 'boundary.elf').open('rb') as stream:
                    sym = symbols(ELFFile(stream))
                assert sym['__StackLimit'] == 0x20000000 + general + (0 if dedicated else bank) - 1024

    for eeprom in (False, True):
        limit = (496 if board == 3 else 240 if eeprom else 256) * 1024
        marker = '.section .bss.eeprom,"aw",%nobits\n.space 4\n' if eeprom else ''
        for extra in (None, 0, 1):
            size = 8 if extra is None else limit - overhead + extra
            # Bulk padding in flash, leaving the final bytes in the RAM load image.
            tail = 8 + size % 8
            source = ('.text\n.global Reset_Handler\nReset_Handler: b .\n' + marker +
                      f'.data\n.space {tail}\n')
            if size > tail:
                source += f'.section .rodata,"a"\n.space {size - tail}\n'
            result = subprocess.run(cmd, input=source, cwd=out, text=True, capture_output=True)
            if extra == 1:
                assert result.returncode and ('overlaps reserved EEPROM' in result.stderr or
                                              'overflowed' in result.stderr), result.stderr
                continue
            assert not result.returncode, result.stderr
            with (out / 'boundary.elf').open('rb') as stream:
                sym = symbols(ELFFile(stream))
            assert sym['__FlashLimit'] == FLASH + limit
            if extra is None:
                overhead = sym['__FlashImageEnd'] - FLASH - size
            else:
                assert sym['__FlashImageEnd'] == FLASH + limit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gcc', required=True, type=Path, help='xPack Arm GCC root')
    parser.add_argument('--cli', default='arduino-cli')
    parser.add_argument('--config', type=Path, help='CLI configuration with builtin Arduino tools')
    parser.add_argument('--proffieos', type=Path, help='Optional configured ProffieOS sketch folder')
    parser.add_argument('--out', type=Path, default=TESTS / '.build')
    args = parser.parse_args()
    if not __debug__:
        parser.error('Assertions must be enabled')
    check_board_package()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    gcc = args.gcc.resolve()
    cmd = [args.cli, 'compile', '--warnings', 'all', '--jobs', '6',
           '--build-property', f'runtime.tools.arm-none-eabi-gcc.path={gcc}']
    if args.config:
        cmd += ['--config-file', str(args.config.resolve())]
    with tempfile.TemporaryDirectory(prefix='proffie-') as tmp, (out / 'results.csv').open(
            'w', newline='', encoding='utf-8') as report:
        platform = Path(tmp) / 'hardware' / 'local' / 'stm32l4'
        platform.mkdir(parents=True)
        for name in ('boards.txt', 'platform.txt', 'programmers.txt'):
            shutil.copyfile(ROOT / name, platform / name)
        for name in ('cores', 'libraries', 'variants', 'system', 'tools'):
            shutil.copytree(ROOT / name, platform / name)
        env = dict(os.environ, ARDUINO_DIRECTORIES_USER=tmp)
        writer = csv.writer(report)
        writer.writerow(['Board', 'Sketch', 'Overrides', 'Result', 'DFU_payload_B', 'Static_RAM_B', 'DFU_SHA256'])
        for board, model in BOARDS.items():
            tmpdir = Path(tmp) / f'link{board}'
            tmpdir.mkdir()
            boundaries(gcc, tmpdir, board)
            print(f'V{board} linker boundaries passed', flush=True)
            cases = [(TESTS / name, '') for name in ('Smoke', 'Retain', 'BoardChecks', 'LayoutCheck')]
            if board in (2, 3):
                mode = 'usb=cdc_msc_webusb' + (',dosfs=sdmmc1,opt=o2' if board == 3 else '')
                cases.append((platform / 'libraries/I2S/examples/SimpleTone', mode))
            if board == 3:
                cases += [(TESTS / 'Smoke', 'usb=none,dosfs=none,speed=8'),
                          (TESTS / 'BoardChecks', 'dosfs=sdspi'),
                          (platform / 'libraries/EEPROM/examples/eeprom_crc', 'usb=cdc_msc,dosfs=sdmmc,pclk=1')]
            if args.proffieos:
                cases.append((args.proffieos.resolve(), ''))
                if board == 3:
                    cases.append((args.proffieos.resolve(), 'dosfs=sdmmc'))
                    cases.append((args.proffieos.resolve(), 'watchdog=8s'))
            # Cover both MCUs, every timeout and the implicit default.
            modes = {1: ('', '4s'), 2: ('16s',), 3: ('off', '8s', '32s')}
            cases.extend((TESTS / 'Watchdog', 'usb=none' + (',watchdog=' + m if m else ''))
                         for m in modes[board])
            for index, (sketch, opts) in enumerate(cases):
                name = sketch.name
                key = f'v{board}-{index}-{name}'
                folder = out / key
                fqbn = 'local:stm32l4:' + model + (':' + opts if opts else '')
                flags = (['--build-property', 'compiler.cpp.extra_flags=-DTEST_LEGACY_SDSPI']
                         if opts == 'dosfs=sdspi' else [])
                if name == 'Watchdog':
                    # Preserve the C++ entry points for emulation. C drivers still use LTO.
                    flags = ['--build-property', 'compiler.cpp.extra_flags=-fno-lto']
                result = subprocess.run([*cmd, *flags, '--fqbn', fqbn, '--build-path', folder, sketch],
                                        env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                        text=True, errors='replace')
                log = result.stdout
                (out / f'{key}.log').write_text(log, encoding='utf-8')
                assert not ('SRAM2' in log and 'not declared' in log), log[-1500:]
                if name == 'LayoutCheck':
                    assert result.returncode and 'Firmware overlaps reserved EEPROM flash' in log, log[-1500:]
                    writer.writerow([board, name, opts, 'Rejected overlap', '', '', ''])
                else:
                    assert not result.returncode, log[-2000:]
                    path = folder / f'{name}.ino.elf'
                    probe = name == 'BoardChecks'
                    check_image(path, board, eeprom=probe or name == 'eeprom_crc',
                                retained=probe or name == 'Retain', emulate=probe)
                    if name == 'Watchdog':
                        check_watchdog(path, WATCHDOG[opts.partition('watchdog=')[2] or 'off'])
                    dfu = path.with_suffix('.dfu').read_bytes()
                    with path.open('rb') as stream:
                        elf = ELFFile(stream)
                        ram = sum(s['sh_size'] for s in elf.iter_sections()
                                  if s.name in ('.data', '.bss', '.noinit', '.rodata2',
                                                '.data2', '.bss2', '.noinit2', '.backup'))
                        assert len(dfu) - 16 == symbols(elf)['__FlashImageEnd'] - FLASH
                    writer.writerow([board, name, opts, 'Passed', len(dfu) - 16, ram, sha256(dfu).hexdigest()])
                report.flush()
                print(key, 'passed', flush=True)


if __name__ == '__main__':
    main()
