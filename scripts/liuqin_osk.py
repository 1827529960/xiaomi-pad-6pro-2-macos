"""Build the job that shows macOS's on-screen keyboard while neither the keyboard cover nor another keyboard is there (userland/osk).

It turns the system's own Accessibility Keyboard on and off, in the login window and in the user's session. The settings call it uses is
private to the system's accessibility code, hence the entitlements, which UniversalAccessControl.app has too: the first is asked for by
the call that starts the keyboard's program, the second is for writing com.apple.universalaccess. In start 14 the job had only the first;
the program ran and showed no keyboard."""
from pathlib import Path
import plistlib
import shutil
import subprocess

SOURCE = Path(__file__).resolve().parents[1] / 'userland/osk'
LABEL = 'org.unixnu.osk'


def stage(work, binaries, agents, page_size, target='arm64e-apple-macos27.0'):
    """Put the signed program into binaries and its plist into agents."""
    binary = Path(binaries) / 'unixnu-osk'
    entitlements = Path(work) / 'osk.entitlements.plist'
    entitlements.write_bytes(plistlib.dumps({'com.apple.private.accessibility.visuals': True,
                                              'com.apple.private.security.storage.universalaccess': True}))
    subprocess.run(['xcrun', '--sdk', 'macosx', 'clang', '-target', target, '-Wall', '-Wextra', '-Werror', '-O2', '-fobjc-arc',
                    '-fblocks', '-Wl,-fatal_warnings', SOURCE / 'unixnu-osk.m', '-framework', 'Foundation', '-framework', 'CoreFoundation',
                    '-framework', 'IOKit', '-o', binary], check=True)
    binary.chmod(0o755)
    subprocess.run(['codesign', '--force', '--sign', '-', '--pagesize', str(page_size), '--identifier', LABEL,
                    '--entitlements', entitlements, binary], check=True)
    subprocess.run(['codesign', '--verify', '--strict', binary], check=True)
    plist = SOURCE / f'{LABEL}.plist'
    job = plistlib.loads(plist.read_bytes())
    if job['Label'] != LABEL or job['ProgramArguments'] != [f'/private/var/ngpu/bin/{binary.name}']:
        raise SystemExit(f'{plist}: unexpected label or program')
    shutil.copyfile(plist, Path(agents) / plist.name)
    (Path(agents) / plist.name).chmod(0o644)
