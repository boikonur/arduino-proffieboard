"""Exercise the platform launchers with a fake dfu-util. No hardware required."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
VID, PID = '0x1209', '0x6668'
SCAN = ['-l', '-d', ',0483:df11', '-a', '0']
FOUND = 'Found DFU: [0483:df11] ver=2200, devnum=9, cfg=1, intf=0, path="1-1", alt=0, name="@Internal Flash"'
BOARD = FOUND.replace('@Internal Flash', '@Internal Flash  /0x08000000/0256*0002Kg')
NOISE = 'Cannot open DFU device 0483:df11\nFound Runtime: [0483:df11]\nFound DFU: [abcd:1234]'
PROGRESS = 'Download\t[                         ]   0%  0 bytes\rDownload\t[=========================] 100%  4 bytes'

# Windows needs a native executable to test exit codes and argument boundaries.
CS = r"""
using System;
using System.IO;
class FakeDfu {
    static int Main(string[] args) {
        string log = Environment.GetEnvironmentVariable("FAKE_LOG");
        bool first = !File.Exists(log);
        File.AppendAllText(log, String.Join("\t", args) + "\n");
        bool scan = args[0] == "-l";
        Console.WriteLine(Environment.GetEnvironmentVariable(scan ?
            (first ? "FIRST_SCAN" : "NEXT_SCAN") : "PROGRESS"));
        int result = Int32.Parse(Environment.GetEnvironmentVariable(scan ? "SCAN_RC" : "WRITE_RC"));
        if (result != 0) Console.Error.WriteLine("mock error " + result);
        return result;
    }
}
"""
SH = r"""#!/bin/bash
if [[ -f "$FAKE_LOG" ]]; then listing="$NEXT_SCAN"; else listing="$FIRST_SCAN"; fi
(IFS=$'\t'; echo "$*") >> "$FAKE_LOG"
if [[ "$1" == -l ]]; then
    echo "$listing"
    rc=$SCAN_RC
else
    echo "$PROGRESS"
    rc=$WRITE_RC
fi
if [[ "$rc" != 0 ]]; then echo "mock error $rc" >&2; fi
exit "$rc"
"""


def make_fake(tmp):
    if os.name == 'nt':
        source = tmp / 'fake.cs'
        source.write_text(CS)
        exe = tmp / 'dfu-util.exe'
        csc = Path(os.environ['SystemRoot']) / 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
        subprocess.run([csc, '/nologo', f'/out:{exe}', source], check=True)
    else:
        exe = tmp / 'dfu-util'
        exe.write_text(SH)
        exe.chmod(0o755)
    return exe


def check(tmp, command, image, rc, scans, writes, message, *, first=BOARD, next_scan=BOARD,
          scan_rc=0, write_rc=0, extra_env=None, fast=False):
    log = tmp / 'args.log'
    log.unlink(missing_ok=True)
    env = dict(os.environ, FAKE_LOG=str(log), FIRST_SCAN=first, NEXT_SCAN=next_scan,
               SCAN_RC=str(scan_rc), WRITE_RC=str(write_rc), PROGRESS=PROGRESS)
    env.update(extra_env or {})
    # Arduino discovery processes can outlive the CLI and lock their working directory on Windows.
    result = subprocess.run(command, cwd=ROOT if extra_env else tmp, env=env, text=True, errors='replace',
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
    assert result.returncode == rc and message in result.stdout, (command, result.returncode, result.stdout)
    transfer = ['-d', f'{VID}:{PID},0x0483:0xdf11', '-a', '0', '-s', '0x08000000:fast:leave' if fast else '0x08000000:leave', '-D', str(image)]
    actual = [line.split('\t') for line in log.read_text().splitlines()] if log.exists() else []
    if writes and actual:
        assert Path(actual[-1][-1]) == image, actual
        actual[-1][-1] = str(image)  # CLI paths may mix \ and / on Windows.
    assert actual == [SCAN] * scans + [transfer] * writes, (actual, command, result.stdout)


def mock_image(v3):
    # Representative boot vectors only. No executable firmware.
    stack = '00800220' if v3 else '00c00020'
    return bytes.fromhex(stack + '43000008') + bytes(1040)


def check_suffix(tmp, tool):
    # Exercise the Arduino post-build command on a disposable file. No USB access.
    image = tmp / 'suffix & test.dfu'
    payload = mock_image(True)[:-16]
    image.write_bytes(payload)
    subprocess.run([tool, '-v', VID, '-p', PID, '-d', '0xffff', '-a', image],
                   check=True, timeout=10)
    data = image.read_bytes()
    assert data[:-16] == payload, 'Unexpected DFU size or changed payload'
    assert data[-16:-10] == bytes.fromhex('ffff 6866 0912'), 'Wrong device, PID or VID'
    assert data[-8:-4] == b'UFD\x10', 'Invalid DFU suffix signature or length'
    assert int.from_bytes(data[-4:], 'little') == (zlib.crc32(data[:-4]) ^ 0xffffffff), 'Invalid DFU CRC'
    print(f'{tool.name}: verified payload, identifiers, signature and CRC', flush=True)


def launchers(tmp, fake):
    image = tmp / 'board & test (v3)!.ino.dfu'
    image.write_bytes(mock_image(True))
    for osdir in ('linux', 'macosx', 'windows'):
        folder = tmp / osdir
        folder.mkdir()
        shutil.copy2(fake, folder)
        source = ROOT / 'tools' / osdir
        if osdir == 'windows':
            if os.name != 'nt':
                continue
            shutil.copy2(source / 'dfu-progress.ps1', folder)
            script = shutil.copy2(source / 'stm32l4-upload.bat', folder)
            command = ['cmd.exe', '/d', '/v:off', '/c', 'call', script]
        else:
            script = shutil.copy2(source / 'stm32l4-upload', folder)
            # Use the packaged shebang and execute bit on POSIX, as Arduino does.
            command = [script]
            if os.name == 'nt':
                command = [Path(os.environ['ProgramFiles']) / 'Git/bin/bash.exe', Path(script).as_posix()]
        cmd = [*command, VID, PID, image]
        check(tmp, cmd, image, 0, 1, 1, '100%', first=BOARD + '\n' + BOARD.replace('alt=0', 'alt=1'))
        check(tmp, cmd, image, 0, 2, 1, '#', first=NOISE, next_scan=BOARD.replace('df11', 'DF11'))
        check(tmp, cmd, image, 7, 1, 1, 'mock error 7', write_rc=7)
        check(tmp, cmd, image, 9, 1, 0, 'mock error 9', scan_rc=9)
        check(tmp, cmd, image, 1, 1, 0, 'multiple', first=BOARD + '\n' + BOARD.replace('devnum=9', 'devnum=8'))
        check(tmp, cmd, image, 1, 11, 0, 'timed out', first=NOISE, next_scan=NOISE)
        check(tmp, [*cmd[:-1], tmp / 'missing.dfu'], image, 2, 0, 0, 'existing DFU image')
        print(f'{osdir}: 7 launcher cases passed', flush=True)


def arduino_recipes(tmp, fake, cli, config):
    # Only the mock exists in this isolated platform. Never touch a serial port.
    root = tmp / 'hardware' / 'isolated' / 'stm32l4'
    tools = root / 'tools' / 'windows'
    tools.mkdir(parents=True)
    for name in ('boards.txt', 'platform.txt', 'programmers.txt'):
        shutil.copy2(ROOT / name, root)
    for name in ('dfu-progress.ps1', 'stm32l4-upload.bat'):
        shutil.copy2(ROOT / 'tools' / 'windows' / name, tools)
    shutil.copy2(fake, tools)
    image = tmp / 'input & dir (!)%OS%' / 'Smoke.ino.dfu'
    image.parent.mkdir()
    shutil.copy2(fake, tools / 'proffie-dfu.exe')
    cmd = [cli, 'upload', '--discovery-timeout', '50ms', '--upload-property',
           'upload.use_1200bps_touch=false', '--input-dir', image.parent, ROOT / 'tests/Smoke']
    if config:
        cmd.extend(['--config-file', config.resolve()])
    env = {'ARDUINO_DIRECTORIES_USER': str(tmp)}
    for model in ('Proffieboard-L433CC', 'ProffieboardV2-L433CC', 'ProffieboardV3-L452RE'):
        v3 = 'V3' in model
        listing = BOARD if v3 else BOARD.replace('0256*', '0128*')
        image.write_bytes(mock_image(v3))
        for extra in ([], ['--programmer', 'dfu']):
            recipe = [*cmd, '--fqbn', 'isolated:stm32l4:' + model, *extra]
            check(tmp, recipe, image, 0, 1, 1, '100%', first=listing, extra_env=env, fast=v3)
            # The launcher preserves 7. Arduino CLI reports that status and returns 1.
            check(tmp, recipe, image, 1, 1, 1, 'exit status 7', write_rc=7, first=listing, extra_env=env, fast=v3)
        print(f'{model}: 4 Windows upload and programmer cases passed', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cli', help='Also test Windows Arduino CLI recipes')
    parser.add_argument('--config', type=Path, help='Arduino CLI configuration')
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError('Assertions must be enabled')
    with tempfile.TemporaryDirectory(prefix='DFU tools (test) ') as directory:
        tmp = Path(directory)
        fake = make_fake(tmp)
        launchers(tmp, fake)
        if sys.platform == 'darwin':
            check_suffix(tmp, ROOT / 'tools/macosx/dfu-suffix')
        if args.cli and os.name == 'nt':
            arduino_recipes(tmp, fake, args.cli, args.config)


if __name__ == '__main__':
    main()
