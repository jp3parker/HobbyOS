"""Small content-preserving file operations shared by the build scripts."""
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import sys

if sys.version_info < (3, 8):
    raise SystemExit('HobbyOS build scripts require Python 3.8 or newer.')

ROOT = Path(__file__).resolve().parents[1]
MARKER = '.hobbyos-generated'

def setting(name, default):
    return Path(os.environ.get(name, str(default))).resolve()

def own_directory(path):
    path = Path(path).resolve()
    if path == ROOT or path in ROOT.parents:
        raise ValueError(f'Refusing generated directory at {path}')
    defaults = {ROOT / '.build', ROOT / 'sysroot', ROOT / 'isodir'}
    if path.exists() and not (path / MARKER).exists() and any(path.iterdir()) and path not in defaults:
        raise ValueError(f'Refusing unowned nonempty directory {path}; use an empty output directory')
    path.mkdir(parents=True, exist_ok=True)
    write_if_changed(path / MARKER, b'HobbyOS generated directory\n')
    return path

def write_if_changed(path, data):
    path = Path(path)
    if path.exists() and path.read_bytes() == data:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix='.' + path.name, dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary): os.unlink(temporary)
    return True

def copy_if_changed(source, destination):
    return write_if_changed(destination, Path(source).read_bytes())

def write_json(path, value):
    return write_if_changed(path, (json.dumps(value, sort_keys=True, indent=2) + '\n').encode())

def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def tool_identity(command):
    args = shlex.split(command)
    executable = shutil.which(args[0]) if args else None
    if not executable:
        raise ValueError(f'Missing tool: {command}. Run make doctor for setup guidance.')
    version = subprocess.check_output(args + ['--version'], stderr=subprocess.STDOUT, timeout=10).decode(errors='replace').splitlines()[0]
    metadata = Path(executable).stat()
    return {'command': command, 'path': str(Path(executable).resolve()), 'version': version,
            'mtime_ns': metadata.st_mtime_ns, 'size': metadata.st_size}
