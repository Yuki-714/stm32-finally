"""Download official Android SDK packages; verify published SHA-1 before extraction.

Usage: python tools/bootstrap-sdk.py [SDK_ROOT]
Requires Python 3, Java 17+, and access to dl.google.com. No global PATH changes.
"""
from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
from pathlib import Path
import shutil
import sys
import urllib.request
import zipfile

urllib.request.install_opener(urllib.request.build_opener())

root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(os.environ['LOCALAPPDATA']) / 'CarRemoteBuild' / 'sdk'
cache = root.parent / 'downloads'
cache.mkdir(parents=True, exist_ok=True)
root.mkdir(parents=True, exist_ok=True)
packages = [
    ('platform-35_r02.zip', '0bb560a90a7a2cbd0dd8348224d518b638fe7949', 'android-35', 'platforms/android-35'),
    ('build-tools_r35_windows.zip', 'af059bb67cf7786f45ee0db85e2d24985df1b4b6', 'android-15', 'build-tools/35.0.0'),
]

def install(package):
    name, expected, extracted, destination = package
    target = root / destination
    if target.exists():
        print(f'Already installed: {target}', flush=True)
        return
    archive = cache / name
    if not archive.exists() or hashlib.sha1(archive.read_bytes()).hexdigest() != expected:
        print(f'Downloading {name}', flush=True)
        with urllib.request.urlopen('https://dl.google.com/android/repository/' + name, timeout=60) as source, archive.open('wb') as output:
            shutil.copyfileobj(source, output)
    if hashlib.sha1(archive.read_bytes()).hexdigest() != expected:
        raise RuntimeError(f'Checksum mismatch: {name}')
    with zipfile.ZipFile(archive) as z:
        for entry in z.infolist():
            parts = Path(entry.filename).parts
            if not parts or parts[0] != extracted:
                raise RuntimeError(f'Unexpected SDK archive path: {entry.filename}')
            output_path = target.joinpath(*parts[1:])
            output_path.resolve().relative_to(target.resolve())
            if entry.is_dir():
                output_path.mkdir(parents=True, exist_ok=True)
            else:
                output_path.parent.mkdir(parents=True, exist_ok=True)
                with z.open(entry) as source, output_path.open('wb') as output:
                    shutil.copyfileobj(source, output)
    print(f'Installed: {target}', flush=True)

with ThreadPoolExecutor(max_workers=2) as pool:
    list(pool.map(install, packages))
print('SDK ready:', root)
