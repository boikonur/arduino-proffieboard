"""Verify linked Proffieboard images and exercise the real ARM code without a board."""
from struct import pack, unpack, unpack_from
import re
import zlib

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3,
                               UC_ARM_REG_SP, UC_ARM_REG_PC, UC_ARM_REG_LR)

FLASH, RAM, SRAM2 = 0x08000000, 0x20000000, 0x10000000
KEY, STATUS, CONTROL = 0x40022008, 0x40022010, 0x40022014
LOCK = 1 << 31


def symbols(elf):
    return {s.name: s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}


def check_boot(path, board, elf, sym, lines):
    part = '452' if board == 3 else '433'
    # Arduino compiles startup and the boot stub into the temporary core.a.
    # Only the selected assembly unit should be extracted by the linker.
    members = {m[1] for line in lines if (m := re.search(r'core\.a\(([^)]+)\)', line))}
    assert 'boot_stm32l4xx.c.o' in members, path
    startup = {name for name in members if name.startswith('startup_stm32l')}
    assert startup == {f'startup_stm32l{part}xx.S.o'}, (path, startup, part)
    boot = elf.get_section_by_name('.boot')
    assert boot['sh_addr'] == sym['vectors_stm32l4xx'] == FLASH
    assert boot['sh_size'] == 1024 and sym['__isr_vector'] == FLASH + 1024
    dfu, iap = (path.with_suffix(ext).read_bytes() for ext in ('.dfu', '.iap'))
    for image in (dfu, iap):
        assert image[-8:-4] == b'UFD\x10'
        assert unpack('<HHH', image[-16:-10]) == (0xffff, 0x6668, 0x1209)
        assert int.from_bytes(image[-4:], 'little') == (zlib.crc32(image[:-4]) ^ 0xffffffff)
    assert dfu[:1024] == boot.data() and dfu[1024:-16] == iap[:-16]
    sp, reset = unpack_from('<II', dfu)
    assert sp == (0x20028000 if board == 3 else 0x2000c000)
    assert reset == sym['reset_stm32l4xx'] and reset & 1 and FLASH < reset < FLASH + 1024
    app_sp, app_reset = unpack_from('<II', iap)
    assert app_sp == sym['__StackTop'] and app_reset == sym['Reset_Handler']
    assert app_reset & 1 and FLASH + 1024 < app_reset < sym['__FlashImageEnd']
    # Execute the compiled reset stub with ready clocks and synthetic ROM vectors.
    # Deliberately leave RAM unmapped to catch stack use before either handoff,
    # especially when V3's upper SRAM2 is reserved for retained data.
    for dfu_request in (False, True):
        cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        for base, size in ((0, 4096), (FLASH, 512 * 1024), (0x1fff0000, 4096),
                           (0x40000000, 0x23000), (0x48000000, 4096), (0xe000e000, 4096)):
            cpu.mem_map(base, size)
        cpu.mem_write(FLASH, dfu[:-16])
        rom_sp, rom_reset = RAM + 0x2000, 0x1fff0101
        cpu.mem_write(0, pack('<II', rom_sp, rom_reset))
        cpu.mem_write(0x40021000, pack('<I', (1 << 10) | (1 << 1)))  # HSIRDY, MSIRDY
        cpu.mem_write(0x40021090, pack('<I', 1 << 15))  # RTCEN
        cpu.mem_write(0x40002808, pack('<I', int(dfu_request) << 18))  # RTC_CR_BCK
        cpu.mem_write(0xe000ed08, pack('<I', 0xffffffff))  # VTOR sentinel
        cpu.reg_write(UC_ARM_REG_SP, sp)
        target = (rom_reset if dfu_request else app_reset) & ~1
        cpu.emu_start(reset, target, count=500)
        assert cpu.reg_read(UC_ARM_REG_PC) == target
        assert cpu.reg_read(UC_ARM_REG_SP) == (rom_sp if dfu_request else app_sp)
        assert cpu.mem_read(0xe000ed08, 4) == pack('<I', 0 if dfu_request else FLASH + 1024)
        assert cpu.mem_read(0x40010000, 4) == pack('<I', int(dfu_request))  # MEMRMP
        assert cpu.mem_read(0x40002808, 4) == bytes(4)  # consume the DFU request


def check_image(path, board, eeprom=False, retained=False, emulate=False):
    with path.open('rb') as stream:
        elf = ELFFile(stream)
        sym = symbols(elf)
        flash, ram, bank = (512, 160, 32) if board == 3 else (256, 64, 16)
        lines = path.with_suffix('.map').read_text(errors='replace').splitlines()
        check_boot(path, board, elf, sym, lines)
        region, = [line.split() for line in lines if line.startswith('SRAM2 ')]
        assert int(region[1], 16) == SRAM2 and int(region[2], 16) == bank * 1024
        limit = FLASH + (flash - (16 if eeprom or board == 3 else 0)) * 1024
        assert sym['__FlashLimit'] == limit
        assert sym['__FlashImageEnd'] <= sym['__FlashBase'] <= limit
        assert sym['__FlashBase'] % 2048 == 0
        sections = [s for s in elf.iter_sections() if s['sh_flags'] & 2 and s['sh_size']]
        ranges = sorted((s['sh_addr'], s['sh_addr'] + s['sh_size'], s.name) for s in sections)
        for (_, end, name), (start, _, other) in zip(ranges, ranges[1:]):
            assert end <= start, (name, other)
        for start, end, name in ranges:
            assert (FLASH <= start < end <= limit or RAM <= start < end <= sym['__StackLimit']
                    or SRAM2 <= start < end <= SRAM2 + bank * 1024), (name, hex(start))
        use_bank = any(SRAM2 <= start < RAM for start, _, _ in ranges)
        assert sym['__StackTop'] == RAM + (ram - (bank if use_bank else 0)) * 1024
        assert sym['__HeapLimit'] <= sym['__StackLimit'] < sym['__StackTop']
        assert sym['__data2_start__'] >= ((sym['__rodata2_end__'] + 1023) & ~1023)
        if eeprom:
            for name in ('stm32l4_flash_do_erase', 'stm32l4_flash_do_program'):
                assert SRAM2 <= sym[name] < sym['__rodata2_end__']
        if retained:
            assert sym['__backup_start__'] <= sym['counter'] < sym['__backup_end__']
        if emulate:
            exercise(elf, sym, board, flash, ram, bank)


def exercise(elf, sym, board, flash, ram, bank):
    # Emulate memory-mapped registers, never connect to a real flash controller.
    cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    cpu.mem_map(FLASH, flash * 1024)
    cpu.mem_map(RAM, (ram - bank) * 1024)
    cpu.mem_map(SRAM2, bank * 1024)
    cpu.mem_map(0x40022000, 4096)
    cpu.mem_map(0x1fff7000, 4096)
    cpu.mem_write(0x1fff75e0, pack('<H', flash))
    for segment in elf.iter_segments():
        if segment['p_type'] == 'PT_LOAD' and segment['p_filesz']:
            cpu.mem_write(segment['p_vaddr'], segment.data())

    def call(name, *args):
        cpu.reg_write(UC_ARM_REG_SP, sym['__StackTop'])
        cpu.reg_write(UC_ARM_REG_LR, FLASH | 1)
        for reg, value in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), args):
            cpu.reg_write(reg, value)
        cpu.emu_start(sym[name] | 1, FLASH, count=10000)
        assert cpu.reg_read(UC_ARM_REG_PC) == FLASH, name
        return cpu.reg_read(UC_ARM_REG_R0)

    count, first, last = {1: (40, 11, 13), 2: (27, 4, 10), 3: (34, 7, 3)}[board]
    assert call('probeAliases')
    # An impulse at sample 4 rotates by -90 degrees per bin. Q15 scaling
    # divides by 16 and may truncate the result by one least-significant bit.
    samples = RAM + 0x3000
    cpu.mem_write(samples, bytes(16) + pack('<h', 16384) + bytes(46))
    call('probeFFT', samples)
    observed = unpack('<32h', cpu.mem_read(samples, 64))
    expected = (1024, 0, 0, -1024, -1024, 0, 0, 1024) * 4
    assert all(abs(a - b) <= 1 for a, b in zip(observed, expected)), observed
    if board == 3:
        # A nonzero power field alone does not mean the card selected high speed.
        response = RAM + 0x3000
        for current, group, length, accepted in ((200, 0x01, 64, True), (200, 0xa1, 64, True),
                                                 (200, 0x00, 64, False), (200, 0x0f, 64, False),
                                                 (0, 0x01, 64, False), (200, 0x01, 63, False)):
            data = bytearray(64)
            data[:2] = current.to_bytes(2, 'big')
            data[16] = group
            cpu.mem_write(response, bytes(data))
            assert call('stm32l4_sdmmc_high_speed_selected', response, length) == accepted
    assert call('probePin', 0) == 1 << first
    assert call('probePin', count - 1) == 1 << last
    for pin in (count, 255, 0xffffffff):
        assert call('probePin', pin) == 0

    writes = []

    def on_write(cpu, access, addr, size, value, context):
        if addr == KEY:
            writes.append(value)
            if writes[-2:] == [0x45670123, 0xcdef89ab] and failure != 'unlock':
                cpu.mem_write(CONTROL, pack('<I', 0))
        elif addr == CONTROL and value & (1 << 16):
            writes.append('erase')
            page = (value >> 3) & 0xff
            if not failure:
                cpu.mem_write(FLASH + 2048 * page, b'\xff' * 2048)
        elif FLASH <= addr < FLASH + flash * 1024:
            writes.append('program')

    def on_status(cpu, access, addr, size, value, context):
        cpu.mem_write(STATUS, pack('<I', 8 if failure == 'controller' else 0))

    cpu.hook_add(UC_HOOK_MEM_WRITE, on_write)
    cpu.hook_add(UC_HOOK_MEM_READ, on_status, begin=STATUS, end=STATUS)
    lo, hi = sym['__FlashBase'], sym['__FlashLimit']
    src = RAM + 0x3000
    cpu.mem_write(src, b'12345678')
    for program in (0, 1):
        unit = 8 if program else 2048
        invalid = [(lo, 0, src), (lo - unit, unit, src), (hi, unit, src),
                   (lo + 1, unit, src), (hi - unit, unit + 1, src),
                   (lo, 0xfffffff8, src), (0xfffff800, 2048, src)]
        if program:
            invalid += [(lo, 8, 0), (lo, 7, src)]
        failure = None
        writes.clear()
        for addr, length, data in invalid:
            assert not call('probeFlash', addr, length, data, program)
            assert not writes, (addr, length, writes)
        for failure in ('unlock', 'controller', None):
            writes.clear()
            cpu.mem_write(CONTROL, pack('<I', LOCK))
            ok = call('probeFlash', hi - unit, unit, src, program)
            assert ok == (failure is None), (program, failure, writes)
            assert unpack('<I', cpu.mem_read(CONTROL, 4))[0] & LOCK
            expected = ['program', 'program'] if program else ['erase']
            assert writes[2:] == ([] if failure == 'unlock' else expected), writes
    assert bytes(cpu.mem_read(hi - 8, 8)) == b'12345678'

    # The EEPROM backend alone can initialize the tail above the sketch limit.
    # Refuse the very first read if the factory size disagrees with the linker.
    cpu.mem_write(0x1fff75e0, pack('<H', flash // 2))
    writes.clear()
    assert call('probeEeprom', 0, -1) == 255 and not writes
    cpu.mem_write(0x1fff75e0, pack('<H', flash))

    # Failed initialization must leave the bank uncommitted and retryable.
    failure = 'controller'
    writes.clear()
    assert call('probeEeprom', 0, -1) == 255
    assert writes.count('erase') == 1 and 'program' not in writes
    assert unpack('<I', cpu.mem_read(CONTROL, 4))[0] & LOCK
    failure = None
    writes.clear()
    assert call('probeEeprom', 0, 0x53) == 0x53
    assert writes.count('erase') == 4
    assert call('probeEeprom', 1023, 0x42) == 0x42
    assert call('probeEeprom', 0, -1) == 0x53
    assert bytes(cpu.mem_read(hi - 8, 8)) == b'12345678'
    assert unpack('<I', cpu.mem_read(CONTROL, 4))[0] & LOCK
