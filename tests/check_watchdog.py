"""Run the linked Arduino foreground loop and IWDG driver with modeled registers."""
from struct import pack

from elftools.elf.elffile import ELFFile
from unicorn import (Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE,
                     UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ)
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_SP, UC_ARM_REG_LR,
                               UC_ARM_REG_PC, UC_ARM_REG_PRIMASK)
from check_elf import FLASH, RAM, SRAM2, symbols

KR, PR, RLR, SR = 0x40003000, 0x40003004, 0x40003008, 0x4000300c
CSR = 0x40021094
FEED = (KR, 0xaaaa)


def configuration(ms):
    cycles = min(32000, max(1, ms)) * 32
    prescale = next(p for p in range(7) if cycles <= (4 << p) * 4096)
    return [(KR, 0xcccc), (KR, 0x5555), (PR, prescale),
            (RLR, (cycles - 1) // (4 << prescale)), (KR, 0), FEED]


def check_watchdog(path, ms):
    with path.open('rb') as stream:
        elf = ELFFile(stream)
        sym = symbols(elf)
        segments = [(s['p_vaddr'], s.data()) for s in elf.iter_segments()
                    if s['p_type'] == 'PT_LOAD' and s['p_filesz']]

    def machine(trace, mask=0, busy=None):
        cpu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        for base, size in ((FLASH, 512 * 1024), (RAM, 160 * 1024), (SRAM2, 32768),
                           (KR, 4096), (0x40021000, 4096)):
            cpu.mem_map(base, size)
        for address, data in segments:
            cpu.mem_write(address, data)
        cpu.mem_write(sym['SystemCoreClock'], pack('<I', 1000000))
        cpu.reg_write(UC_ARM_REG_PRIMASK, mask)
        cpu.reg_write(UC_ARM_REG_SP, sym['__StackTop'])
        if busy == 'before':
            cpu.mem_write(SR, pack('<I', 4))

        def write(cpu, access, addr, size, value, context):
            trace.append((addr, value))
            if addr == RLR and busy == 'after':
                cpu.mem_write(SR, pack('<I', 2))

        cpu.hook_add(UC_HOOK_MEM_WRITE, write, begin=KR, end=SR + 4)
        return cpu

    def call(cpu, name, arg=0):
        cpu.reg_write(UC_ARM_REG_R0, arg)
        cpu.reg_write(UC_ARM_REG_LR, FLASH | 1)
        cpu.emu_start(sym[name] | 1, FLASH, count=1000000)
        assert cpu.reg_read(UC_ARM_REG_PC) == FLASH, name
        return cpu.reg_read(UC_ARM_REG_R0)

    # Stub only startup and the initial delay. Trace the real main(), including
    # the serial callback, until entry to the third loop or a simulated stall.
    for stage, stall, busy in ((0, None, None), (0, 'loop', None), (0, 'probeSerial', None),
                               (1, None, None), (2, None, None), (0, None, 'after')):
        trace = []
        cpu = machine(trace, busy=busy)
        for name in ('init', '__libc_init_array', 'armv7m_systick_delay'):
            cpu.mem_write(sym[name] & ~1, b'\x70\x47')  # bx lr
        cpu.mem_write(sym['manualStage'], pack('<I', stage))

        def visit(cpu, address, size, name):
            if name == stall and trace[-1] == name:
                return  # The injected branch keeps executing at the same address.
            trace.append(name)
            if name == 'loop' and trace.count('loop') == 3:
                cpu.emu_stop()

        for name in ('setup', 'loop', 'probeSerial'):
            addr = sym[name] & ~1
            cpu.hook_add(UC_HOOK_CODE, visit, name, begin=addr, end=addr)
        if stall:
            cpu.mem_write(sym[stall] & ~1, b'\xfe\xe7')  # b .
        cpu.emu_start(sym['main'] | 1, FLASH, count=1000000 if busy else 2000)
        start = configuration(ms) if ms else []
        if busy:
            start = start[:-1]
        if stage == 1:
            start = configuration(1000)
        body = ['loop'] + (configuration(1000) if stage == 2 else []) + ['probeSerial']
        feed = [FEED] if ms and not stage and not busy else []
        expected = ['setup'] + start + body + feed + ['loop', 'probeSerial'] + feed + ['loop']
        if stall:
            expected = expected[:expected.index(stall) + 1]
        assert trace == expected, (ms, stage, stall, busy, trace)

    for mask in (0, 1):
        trace = []
        cpu = machine(trace, mask)
        for ms_in in (0, 1, 511, 512, 513, 1024, 1025, 2048, 2049, 4096, 4097,
                      8192, 8193, 16384, 16385, 31999, 32000, 32001, 0xffffffff):
            trace.clear()
            assert call(cpu, 'probeEnable', ms_in) == 0
            assert trace == configuration(ms_in), (ms_in, trace)
            assert cpu.reg_read(UC_ARM_REG_PRIMASK) == mask
        trace.clear()
        call(cpu, 'probeRefresh')
        assert trace == [FEED]
        for busy in ('before', 'after'):
            trace = []
            cpu = machine(trace, mask, busy)
            assert call(cpu, 'probeEnable', 5000) == 0xffffffff
            assert trace == ([(KR, 0xcccc)] if busy == 'before' else configuration(5000)[:-1])
            assert cpu.reg_read(UC_ARM_REG_PRIMASK) == mask

    # Model slow synchronization before and after the writes. No polling
    # with IRQs masked and no premature refresh or configuration.
    trace = []
    cpu = machine(trace)
    # The V3 reported PVU=1 immediately after leaving DFU.
    flags = iter([1, 1, 0, 3, 2, 1, 0])

    def status(cpu, access, addr, size, value, context):
        assert cpu.reg_read(UC_ARM_REG_PRIMASK) == 0
        assert trace and trace[0] == (KR, 0xcccc), 'The LSI must be started before polling'
        cpu.mem_write(SR, pack('<I', next(flags)))
        trace.append('poll')

    cpu.hook_add(UC_HOOK_MEM_READ, status, begin=SR, end=SR)
    assert call(cpu, 'probeEnable', 8000) == 0
    assert trace == [(KR, 0xcccc)] + ['poll'] * 3 + configuration(8000)[1:-1] + ['poll'] * 4 + [FEED]
    # An IWDG forces LSIRDY high even after the last clock consumer releases it.
    cpu.mem_write(CSR, pack('<I', 3))
    call(cpu, 'probeClock')
    assert cpu.mem_read(CSR, 4) == pack('<I', 3)
