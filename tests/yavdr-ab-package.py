#!/usr/bin/env python3
"""Build a local test package using an exact yaVDR binary package template."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile


def run(*args):
    return subprocess.check_output(args, text=True).strip()


def field(deb, key):
    return run('dpkg-deb', '-f', str(deb), key)


def digest(path, algorithm):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, algorithm).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('original', type=Path)
    ap.add_argument('built', type=Path)
    ap.add_argument('output', type=Path)
    ap.add_argument('--version', required=True)
    ap.add_argument('--original-version', required=True)
    args = ap.parse_args()
    if os.geteuid() != 0:
        ap.error('run in an isolated root build container to preserve package ownership')
    for deb in (args.original, args.built):
        if field(deb, 'Package') != 'vdr-plugin-vaapivideo' or field(deb, 'Architecture') != 'amd64':
            ap.error('unexpected package identity')
        if 'vdr-abi-2.8.4-0yavdr' not in field(deb, 'Depends'):
            ap.error('unexpected VDR ABI')
    if field(args.original, 'Version') != args.original_version:
        ap.error('unexpected original version')
    subprocess.run(['dpkg', '--compare-versions', args.version, 'gt', args.original_version], check=True)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    lib = Path('usr/lib/vdr/plugins/libvdr-vaapivideo.so.14')
    notice = Path('usr/share/doc/vdr-plugin-vaapivideo/ab-build-copyright')
    probe = Path('usr/bin/vaapivideo-probe')
    with tempfile.TemporaryDirectory() as tmp:
        root, built, verify = (Path(tmp) / n for n in ('root', 'built', 'verify'))
        run('dpkg-deb', '-R', str(args.original), str(root))
        run('dpkg-deb', '-x', str(args.built), str(built))
        for path in (root / lib, built / lib):
            if not path.is_file() or path.is_symlink():
                ap.error('unexpected plugin library')
        for name in ('preinst', 'postinst', 'prerm', 'postrm', 'conffiles'):
            if not (root / 'DEBIAN' / name).is_file():
                ap.error('yaVDR template lacks ' + name)
        # Keep yaVDR's control files, config and maintainer scripts, but upgrade
        # the complete upstream runtime (library, probe and plugin translations).
        translations = sorted(path.relative_to(built) for path in
                              (built / 'usr/share/locale').glob('*/LC_MESSAGES/vdr-vaapivideo.mo'))
        if not translations:
            ap.error('built package lacks plugin translations')
        runtime = [lib, probe, *translations]
        for path in runtime:
            source, target = built / path, root / path
            if not source.is_file() or source.is_symlink() or target.is_symlink():
                ap.error('unexpected runtime file: ' + str(path))
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
            target.chmod(source.stat().st_mode & 0o777)
        if (root / notice).exists():
            ap.error('unexpected copyright path collision')
        shutil.copyfile(built / notice.parent / 'copyright', root / notice)
        (root / notice).chmod(0o644)
        control = root / 'DEBIAN/control'
        text = control.read_text()
        text, count = re.subn(r'(?m)^Version: [^\n]+', lambda _: 'Version: ' + args.version, text)
        if count != 1:
            ap.error('missing version')
        deps = ', '.join(dict.fromkeys(x.strip() for deb in (args.original, args.built)
                                       for x in field(deb, 'Depends').split(',') if x.strip()))
        text, count = re.subn(r'(?m)^Depends: [^\n]*(?:\n[ \t][^\n]*)*', lambda _: 'Depends: ' + deps, text)
        if count != 1:
            ap.error('missing dependencies')
        control.write_text(text)
        md5 = root / 'DEBIAN/md5sums'
        entries = md5.read_text().splitlines()
        changed = {*map(str, runtime), str(notice)}
        entries = [line for line in entries if line.split(maxsplit=1)[-1] not in changed]
        entries.extend(f'{digest(root / p, "md5")}  {p}' for p in (*runtime, notice))
        md5.write_text('\n'.join(entries) + '\n')
        subprocess.run(['md5sum', '-c', 'DEBIAN/md5sums'], cwd=root, check=True, stdout=subprocess.DEVNULL)
        run('dpkg-deb', '--build', str(root), str(args.output))
        run('dpkg-deb', '-R', str(args.output), str(verify))
        subprocess.run(['diff', '-r', '--no-dereference', str(root), str(verify)], check=True)
        for path in runtime:
            if digest(verify / path, 'sha256') != digest(built / path, 'sha256'):
                ap.error('runtime mismatch: ' + str(path))
    print('YAVDR_AB_PACKAGE=PASS')


if __name__ == '__main__':
    main()
