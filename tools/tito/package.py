"""Package Tito C sources and build tools without game assets or binaries."""
import argparse
import hashlib
import json
import zipfile
from pathlib import Path


SOURCE_SUFFIXES = {'.c', '.h', '.py', '.md', '.txt', '.json', '.cmake',
                   '.gradle', '.properties', '.in', '.js', '.html', '.xml', '.java'}
EXCLUDED = {'build', '.gradle', '.cxx', '__pycache__', 'local.properties', 'assets'}


def tree(directory, prefix):
    for file in sorted(directory.rglob('*')):
        if (file.is_file() and file.suffix.lower() in SOURCE_SUFFIXES
                and not EXCLUDED.intersection(file.relative_to(directory).parts)):
            yield file, f'{prefix}/{file.relative_to(directory).as_posix()}'


def archive(output, name, entries):
    path = output/f'{name}.zip'
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as out:
        for source, relative in entries:
            out.write(source, f'{name}/{relative}')
    return dict(file=path.name, bytes=path.stat().st_size,
                sha256=hashlib.sha256(path.read_bytes()).hexdigest())


def package(args):
    root = Path(__file__).resolve().parents[2]
    generated = args.generated.resolve()
    if not (generated/'tito_program.c').is_file():
        raise FileNotFoundError(generated/'tito_program.c')
    args.output.mkdir(parents=True, exist_ok=True)
    docs = [(root/'runtime/tito/README.md', 'README.md'),
            (root/'runtime/tito/BUILD_STATUS.md', 'BUILD_STATUS.md')]
    entries = list(tree(generated,'generated'))
    for folder in ('runtime/tito','tools/tito'):
        entries += list(tree(root/folder,folder))
    entries += docs
    reports = [archive(args.output,'Tito-C-source',entries)]
    (args.output/'packages.json').write_text(json.dumps(reports,indent=2)+'\n')
    (args.output/'SHA256SUMS.txt').write_text(''.join(f"{r['sha256']}  {r['file']}\n" for r in reports))
    print(json.dumps(reports,indent=2))


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--generated', type=Path, default=Path('build/tito/generated'))
    ap.add_argument('--output', type=Path, default=Path('build/tito/dist'))
    package(ap.parse_args())
