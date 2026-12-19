#!/usr/bin/env python3
"""Prepare checksum-pinned Elite; optional offline input: SPECTRUM_ELITE_FILE."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
CONFIG = json.loads((ROOT / 'test-assets/elite48/provenance.json').read_text())
DEST = ROOT / 'test-assets/elite48/ELITE.SNA'

def verify(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() == CONFIG['sha256']

def download(pending):
    # Some servers return an error page with HTTP 200. Retry the entire
    # transfer and validation, alternating hosts even on a bad ZIP or digest.
    archive = pending.with_suffix('.zip')
    urls = (CONFIG['download'], CONFIG['fallback']) * 2
    for attempt, url in enumerate(urls, 1):
        if attempt > 1:
            time.sleep(2 ** (attempt - 2))
        try:
            subprocess.run(['curl', '-fsSL', '--connect-timeout', '10', '--max-time', '45',
                            '--max-filesize', '1048576', '-H', 'Cache-Control: no-cache',
                            url, '-o', str(archive)], check=True)
            with zipfile.ZipFile(archive) as z:
                matches = [i for i in z.infolist() if Path(i.filename).name.upper() == 'ELITE.SNA']
                if len(matches) != 1 or matches[0].file_size != CONFIG['bytes']:
                    raise RuntimeError('Unexpected Elite archive contents')
                data = z.read(matches[0])
            if hashlib.sha256(data).hexdigest() != CONFIG['sha256']:
                raise RuntimeError('Elite snapshot SHA-256 mismatch')
        except (subprocess.CalledProcessError, zipfile.BadZipFile, zlib.error, RuntimeError, EOFError) as error:
            print(f'Spectrum Elite attempt {attempt}/{len(urls)} at {url}: {error}', file=sys.stderr)
            continue
        pending.write_bytes(data)
        return
    raise RuntimeError('Could not fetch a verified Spectrum Elite snapshot. '
                       'For offline builds, set SPECTRUM_ELITE_FILE to the pinned ELITE.SNA.')


def main():
    if DEST.exists():
        if not verify(DEST):
            raise RuntimeError('Existing Elite snapshot differs from the pinned image; not overwritten')
        print('Spectrum Elite snapshot verified')
        return
    DEST.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DEST.parent) as directory:
        pending = Path(directory) / 'ELITE.SNA'
        offline = os.environ.get('SPECTRUM_ELITE_FILE')
        if offline:
            shutil.copyfile(offline, pending)
        else:
            download(pending)
        if not verify(pending):
            raise RuntimeError('Elite snapshot SHA-256 mismatch')
        pending.replace(DEST)
    print('Spectrum Elite snapshot fetched and verified')

if __name__ == '__main__':
    try:
        main()
    except Exception as error:
        raise SystemExit('Spectrum dependency error: ' + str(error))
