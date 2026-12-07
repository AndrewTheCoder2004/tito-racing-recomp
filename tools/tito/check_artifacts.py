"""Verify code-only archives; optionally inspect user-built Windows/APK outputs."""
import argparse
import hashlib
import json
import struct
import zipfile
from pathlib import Path


def pe(path, machine):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 0x3c)[0]
    assert data[offset:offset+4] == b'PE\0\0', path
    actual = struct.unpack_from('<H', data, offset+4)[0]
    assert actual == machine, (path, hex(actual), hex(machine))
    return dict(file=str(path), machine=hex(actual), bytes=len(data))


def apk(path):
    libraries = []
    with zipfile.ZipFile(path) as archive:
        assert archive.testzip() is None, path
        names = archive.namelist()
        assert 'assets/tito/manifest.json' in names
        for name in ('lib/arm64-v8a/libmain.so', 'lib/arm64-v8a/libSDL2.so'):
            data = archive.read(name)
            assert data[:6] == b'\x7fELF\x02\x01', name
            assert struct.unpack_from('<H', data, 18)[0] == 183, name
            phoff = struct.unpack_from('<Q', data, 32)[0]
            phsize, count = struct.unpack_from('<HH', data, 54)
            alignments = []
            for i in range(count):
                header = struct.unpack_from('<IIQQQQQQ', data, phoff+i*phsize)
                if header[0] == 1:
                    offset, address, alignment = header[2], header[3], header[7]
                    assert alignment >= 16384 and offset % 16384 == address % 16384, name
                    alignments.append(alignment)
            assert alignments, name
            libraries.append(dict(file=name, load_alignment=alignments))
    return dict(file=str(path), libraries=libraries)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, help='Optionally inspect four Windows builds')
    parser.add_argument('--android', type=Path, help='Optionally inspect a user-built APK')
    parser.add_argument('--dist', type=Path, default=Path('build/tito/dist'))
    args = parser.parse_args()
    report = {}
    if args.build:
        report['windows'] = [pe(args.build/name/'tito.exe', machine) for name, machine in
                             [('native',0x8664),('windows-x86/Release',0x14c),
                              ('windows-arm64',0xaa64),('windows-arm32',0x1c4)]]
    if args.android:
        report['android'] = apk(args.android)
    if args.dist:
        packages = json.loads((args.dist/'packages.json').read_text())
        assert [item['file'] for item in packages] == ['Tito-C-source.zip'], 'Distribution must be code-only'
        for item in packages:
            path = args.dist/item['file']
            assert hashlib.sha256(path.read_bytes()).hexdigest() == item['sha256'], path
            with zipfile.ZipFile(path) as archive:
                assert archive.testzip() is None, path
                assert len(archive.namelist()) == len(set(archive.namelist())), path
                if path.name == 'Tito-C-source.zip':
                    from package import SOURCE_SUFFIXES
                    assert not any(part in {'build','.gradle','.cxx','local.properties','__pycache__','assets','game','original-docs'}
                                   for name in archive.namelist() for part in Path(name).parts), path
                    assert all(Path(name).suffix.lower() in SOURCE_SUFFIXES for name in archive.namelist()), path
                    assert 'Tito-C-source/generated/tito_program.c' in archive.namelist(), path
                    assert 'Tito-C-source/runtime/tito/tito_main.c' in archive.namelist(), path
                    assert 'A legal copy of the game is required.' in archive.read('Tito-C-source/README.md').decode('utf-8'), path
        report['packages_verified'] = len(packages)
        expected_sums = ''.join(f"{item['sha256']}  {item['file']}\n" for item in packages)
        assert (args.dist/'SHA256SUMS.txt').read_text() == expected_sums
    text = json.dumps(report, indent=2)+'\n'
    (args.dist/'source-package-checks.json').write_text(text)
    print(text)
