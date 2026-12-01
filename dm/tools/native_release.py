"""Install the Mac tools pinned by this checkout, or record a verified CI release."""
import argparse
from contextlib import ExitStack
import hashlib
import http.client
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
LOCK = Path('dm/tools/native_tools.lock.json')
TOOLS = {
    'nx_extract': 'dm/tools/nx_extract_bin/nx_extract',
    'dmsh_xlate': 'dm/gfx/tools/dmsh_xlate_bin/dmsh_xlate',
    'spirv-cross': 'dm/gfx/tools/spirv_cross_bin/spirv-cross',
}


class Error(Exception):
    pass


def sha256(path):
    with path.open('rb') as stream:
        digest = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def validate(lock):
    if not isinstance(lock, dict) or not re.fullmatch(r'[a-zA-Z0-9][\w.-]*/[a-zA-Z0-9_][\w.-]*', str(lock.get('repository', '')), re.ASCII):
        raise Error('invalid GitHub repository in native tool lock')
    if 'tag' in lock:
        if 'bootstrap_commit' in lock or not re.fullmatch(r'native-tools-[a-zA-Z0-9._-]+-[0-9a-f]{40}', str(lock['tag'])):
            raise Error('invalid native tool release tag')
    elif not re.fullmatch('[0-9a-f]{40}', str(lock.get('bootstrap_commit', ''))):
        raise Error('native tool lock needs a pinned release or bootstrap commit')
    sums = lock.get('sha256')
    if not isinstance(sums, dict) or sums.keys() != TOOLS.keys() or any(not re.fullmatch('[0-9a-f]{64}', str(v)) for v in sums.values()):
        raise Error('native tool lock must contain one full SHA-256 for each of the three tools')


def ensure(repo=ROOT, emit=print):
    """Hash the installed files first. Verify all replacements before making any executable."""
    try:
        lock = json.loads((repo / LOCK).read_text())
        validate(lock)
        with ExitStack() as cleanup:
            installs = []
            for name, relative in TOOLS.items():
                dst = repo / relative
                want = lock['sha256'][name]
                if not dst.is_symlink() and dst.is_file() and sha256(dst) == want:
                    if not os.access(dst, os.X_OK):
                        dst.chmod(0o755)
                    continue
                if 'tag' in lock:
                    url = f"https://github.com/{lock['repository']}/releases/download/{lock['tag']}/{name}"
                else:
                    url = f"https://raw.githubusercontent.com/{lock['repository']}/{lock['bootstrap_commit']}/{relative}"
                emit(f'Downloading {name} from {url}')
                dst.parent.mkdir(parents=True, exist_ok=True)
                with tempfile.NamedTemporaryFile(dir=dst.parent, prefix=f'.{name}-', delete=False) as out:
                    tmp = Path(out.name)
                    cleanup.callback(tmp.unlink, missing_ok=True)
                    with urllib.request.urlopen(url, timeout=90) as response:
                        shutil.copyfileobj(response, out)
                got = sha256(tmp)
                if got != want:
                    raise Error(f'{name} SHA-256 mismatch: expected {want}, received {got}')
                installs.append((tmp, dst))
            for tmp, dst in installs:
                tmp.chmod(0o755)
                os.replace(tmp, dst)
    except (OSError, ValueError, http.client.HTTPException) as exc:
        raise Error(f'could not install pinned native tools: {exc}') from exc


def pin(repo, repository, tag, assets):
    """Pin the released bytes and refresh only the native entries in the shader tool lock."""
    actual = {name: sha256(assets / name) for name in TOOLS}
    expected = ''.join(f'{actual[name]}  {name}\n' for name in sorted(TOOLS))
    if (assets / 'SHA256SUMS').read_text() != expected:
        raise Error('release SHA256SUMS does not match the three published assets')
    lock = {'repository': repository, 'tag': tag, 'sha256': actual}
    validate(lock)
    chain = repo / 'dm/gfx/tools/dmsh_chain.py'
    source_sha = subprocess.check_output([sys.executable, str(chain), '--xlate-source-sha'], text=True).strip()
    updates = {'dmsh_xlate': actual['dmsh_xlate'][:16], 'spirv-cross': actual['spirv-cross'][:16], 'xlate_source': source_sha}
    path = chain.with_suffix('.lock')
    lines = path.read_text().splitlines(keepends=True)
    for i, line in enumerate(lines):
        key = line.partition('\t')[0]
        if key in updates:
            lines[i] = f'{key}\t{updates.pop(key)}\n'
    if updates:
        raise Error(f'missing shader tool lock entries: {", ".join(updates)}')
    path.write_text(''.join(lines))
    subprocess.run([sys.executable, str(chain), '--header'], check=True)
    (repo / LOCK).write_text(json.dumps(lock, indent=2) + '\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('install', help='verify local copies and download missing or mismatched files')
    write = commands.add_parser('pin', help='record published release assets for this branch')
    write.add_argument('repository')
    write.add_argument('tag')
    write.add_argument('assets', type=Path)
    args = parser.parse_args()
    try:
        if args.command == 'pin':
            pin(ROOT, args.repository, args.tag, args.assets)
        else:
            ensure()
    except (Error, OSError, subprocess.CalledProcessError) as exc:
        sys.exit(f'[RED] {exc}')
