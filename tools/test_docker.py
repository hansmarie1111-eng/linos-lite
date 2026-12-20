#!/usr/bin/env python3
"""BIOS/QEMU boot test inside a Linux container (Docker or WSL).

QEMU often cannot run directly on the host (Windows Smart App Control,
no administrator rights). A Linux container running plain TCG QEMU works
around that: the container only hosts QEMU, which boots the raw MBR
image and shuts down through isa-debug-exit.

Usage:
    py -3 tools/test_docker.py <image> [input-file] [--backend docker|wsl]
                               [--container ubuntu:24.04]

Backends:
    docker  QEMU runs in `docker run -v <repo>:/work <container>`. The
            repository is bind-mounted at /work; qemu-system-x86 is
            installed inside the container on first use.
    wsl     QEMU runs in a WSL2 distro via the /mnt/<drive>/... path;
            qemu-system-x86 is installed on first use.

Exit codes: 0 = all serial markers seen and clean isa-debug-exit,
1 = boot/assertion failure, 2 = backend unavailable (Docker/WSL not
installed or daemon stopped).
"""
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_qemu import EXPECT, SUCCESS_CODE, FAIL_CODE  # noqa: E402

DEFAULT_CONTAINER = 'ubuntu:24.04'
DEFAULT_TIMEOUT = 300  # first run pulls the container image and installs QEMU


def to_wsl_path(path):
    """C:\\a\\b -> /mnt/c/a/b; non-drive paths are returned unchanged."""
    m = re.match(r'([A-Za-z]):[\\/]?(.*)', path)
    if m is None:
        return path
    return '/mnt/{0}/{1}'.format(m.group(1).lower(), m.group(2).replace('\\', '/'))


def build_bash_script(linux_image_path):
    """Install qemu-system-x86 on first use, then exec QEMU with stdio serial.

    QEMU's exit code (isa-debug-exit) becomes the process exit code, so it
    propagates through `docker run` and `wsl -e bash -lc` to the host.
    """
    install = (
        'if ! command -v qemu-system-x86_64 >/dev/null 2>&1; then '
        'export DEBIAN_FRONTEND=noninteractive; '
        'SUDO=; command -v sudo >/dev/null 2>&1 && [ "$(id -u)" != 0 ] && SUDO=sudo; '
        '$SUDO apt-get update -qq </dev/null >/dev/null; '
        '$SUDO apt-get install -y -qq --no-install-recommends qemu-system-x86 '
        '</dev/null >/dev/null; '
        'echo "[setup] installed qemu-system-x86"; '
        'fi'
    )
    qemu = (
        'exec qemu-system-x86_64 -m 256M -no-reboot -display none -serial stdio '
        '-drive file={0},format=raw,if=ide '
        '-device isa-debug-exit,iobase=0xf4,iosize=0x04'
    ).format(linux_image_path)
    return '{0}; {1}'.format(install, qemu)


def read_input(input_file):
    if os.path.exists(input_file):
        with open(input_file, 'r', encoding='utf-8') as f:
            return f.read()
    return ''


def assert_markers(label, result, out):
    ok = True
    for needle in EXPECT:
        if needle in out:
            print('[OK]   saw "{0}"'.format(needle))
        else:
            print('[FAIL] missing "{0}"'.format(needle))
            ok = False
    if result.returncode == SUCCESS_CODE:
        print('[OK]   QEMU exit code {0} (success)'.format(result.returncode))
    else:
        print('[FAIL] QEMU exit code {0} '
              '(expected {1}, failure is {2})'.format(
                  result.returncode, SUCCESS_CODE, FAIL_CODE))
        ok = False
    print('RESULT:', 'PASS' if ok else 'FAIL')
    return ok


def run_backend(cmd, label, input_file, timeout):
    print('Running ({0}): {1}'.format(label, ' '.join(cmd)))
    try:
        result = subprocess.run(
            cmd, input=read_input(input_file), capture_output=True,
            text=True, encoding='utf-8', errors='replace', timeout=timeout,
        )
    except subprocess.TimeoutExpired as exc:
        stdout = exc.stdout or ''
        stderr = exc.stderr or ''
        if isinstance(stdout, bytes):
            stdout = stdout.decode(errors='replace')
        if isinstance(stderr, bytes):
            stderr = stderr.decode(errors='replace')
        print(stdout + stderr)
        print('[FAIL] {0} backend timed out; the kernel did not reach the exit command.'.format(label))
        return 1
    out = (result.stdout or '') + (result.stderr or '')
    print(out)
    return 0 if assert_markers(label, result, out) else 1


def docker_available(docker):
    """Return (status, detail). status: 'ok', 'no-daemon', 'no-docker'."""
    try:
        probe = subprocess.run(
            [docker, 'version', '--format', '{{.Client.Os}}/{{.Server.Os}}'],
            capture_output=True, text=True, timeout=20,
        )
    except (OSError, subprocess.TimeoutExpired):
        return 'no-docker', ''
    client_os, _, server_os = probe.stdout.strip().partition('/')
    if probe.returncode != 0 or server_os not in ('linux', 'windows'):
        return 'no-daemon', probe.stdout.strip() + probe.stderr.strip()
    return 'ok', client_os.lower()


def run_docker(docker, image, input_file, container, timeout):
    repo = os.path.dirname(os.path.dirname(os.path.abspath(image)))
    status, detail = docker_available(docker)
    if status == 'no-docker':
        print('[ERROR] Docker CLI is not on PATH.')
        print('        Install Docker Desktop or the Docker CLI and start the daemon.')
        print('        Without a container runtime this test cannot run; `make test` remains the no-root gate.')
        return 2
    if status == 'no-daemon':
        print('[ERROR] Docker daemon is not reachable (probe: {0})'.format(detail))
        print('        Start Docker Desktop, or: wsl -u docker -e service docker start')
        return 2

    # The Docker Desktop CLI (client os = windows) accepts Windows paths and
    # translates them for the engine; a Linux client needs /mnt/<drive> paths.
    mount = repo if 'windows' in detail else to_wsl_path(repo)
    rel = os.path.relpath(os.path.abspath(image), repo).replace('\\', '/')
    linux_image = '/work/' + rel
    cmd = [docker, 'run', '--rm', '-i',
           '-v', '{0}:/work'.format(mount),
           container, 'bash', '-lc', build_bash_script(linux_image)]
    print('Note: first run pulls {0} and installs qemu-system-x86 inside it.'.format(container))
    return run_backend(cmd, 'docker', input_file, timeout)


def run_wsl(image, input_file, timeout):
    wsl = shutil.which('wsl')
    if wsl is None:
        print('[ERROR] wsl.exe not found; enable WSL2 first:')
        print('        wsl --install   (then reboot and sign in to the distro)')
        return 2
    probe = subprocess.run([wsl, '-l', '-v'], capture_output=True,
                           text=True, encoding='utf-8', errors='replace', timeout=30)
    combined = (probe.stdout or '') + (probe.stderr or '')
    if probe.returncode != 0 or 'not installed' in combined.lower() or 'nicht installiert' in combined.lower():
        print('[ERROR] No WSL distribution is installed on this host.')
        print('        Run `wsl --install`, reboot, then sign in to the default distro.')
        print('        Without WSL, use the docker backend (default) instead.')
        return 2
    linux_image = to_wsl_path(os.path.abspath(image))
    cmd = [wsl, '-e', 'bash', '-lc', build_bash_script(linux_image)]
    print('Note: first run installs qemu-system-x86 in the WSL distro '
          '(needs root or sudo, or run once with: wsl -u root).')
    return run_backend(cmd, 'wsl', input_file, timeout)


def main():
    args = list(sys.argv[1:])
    backend = 'docker'
    container = DEFAULT_CONTAINER
    docker = os.environ.get('DOCKER') or shutil.which('docker') or 'docker'
    timeout = DEFAULT_TIMEOUT
    positional = []
    while args:
        a = args.pop(0)
        if a == '--backend':
            backend = args.pop(0)
        elif a == '--container':
            container = args.pop(0)
        elif a == '--timeout':
            timeout = int(args.pop(0))
        else:
            positional.append(a)
    if len(positional) < 1:
        print('usage: test_docker.py <image> [input-file] [--backend docker|wsl] '
              '[--container IMAGE]')
        return 2
    image = positional[0]
    input_file = positional[1] if len(positional) > 1 else 'tools/test_input.txt'

    if not os.path.exists(image):
        print('[ERROR] image not found: {0}'.format(image))
        print('        Run `make` first to produce build/linos-lite.img.')
        return 1

    if backend == 'docker':
        return run_docker(docker, image, input_file, container, DEFAULT_TIMEOUT)
    if backend == 'wsl':
        return run_wsl(image, input_file, DEFAULT_TIMEOUT)
    print('[ERROR] unknown backend {0}; use docker or wsl'.format(backend))
    return 2


if __name__ == '__main__':
    sys.exit(main())
