#!/usr/bin/env python3
"""Read a Presto BBC flash catalogue or compare a DFS file against a known copy."""
import argparse
import json
from pathlib import Path
import re
from urllib.parse import urlencode
from urllib.request import Request, urlopen
import zlib


def read_json(url, command=None):
    payload = command.encode('ascii') if command else None
    req = Request(url, data=payload, headers={'Content-Type': 'text/plain'})
    with urlopen(req, timeout=8) as response:
        return json.load(response)


def agent_record(base):
    """Read the last saved/loaded record of the built-in Master game only."""
    status = read_json(base + '/api/status')
    app = status.get('app', {})
    if (status.get('machine') != 'master' or status.get('disc') is not None
            or ''.join(status.get('builtin', '').split()).upper() != 'ELITE'
            or app.get('state') != 'running' or app.get('name') != 'elite-agent'):
        raise ValueError('Requires the running Elite Agent and built-in Master Elite')
    record = bytearray()
    for address, count in [(0x3468, 32), (0x3488, 32), (0x34a8, 20)]:
        result = read_json(base + '/api/command', f'agent peek {address:x} {count}')
        reply = result.get('reply', '')
        if not re.fullmatch(f'AGENT {address:04x}:' + r'( [0-9a-f]{2})+' , reply, re.I):
            raise ValueError('Unexpected agent response')
        chunk = bytes.fromhex(reply.split(':')[1])
        if len(chunk) != count:
            raise ValueError('Incomplete agent response')
        record.extend(chunk)
    name = record[:8].split(b'\r')[0].decode('ascii').strip()
    if not 1 <= len(name) <= 7:
        raise ValueError('No commander name available')
    return 'E.' + name, record[8:]


def elite_info(b):
    a, carry = 73, 0
    for i in range(73, 0, -1):
        total = a + b[i-1] + carry
        carry = total >> 8
        a = (total & 255) ^ b[i]
    if b[74] != (a ^ 0xa9) or b[75] != a or b[15] > 7 or b[0] & 128:
        raise ValueError('Invalid commander record or save in progress')
    pairs = '..LEXEGEZACEBISOUSESARMAINDIREA?ERATENBERALAVETIEDORQUANTEISRION'
    a, m, z = [int.from_bytes(b[k:k+2], 'little') for k in (3, 5, 7)]
    system = None
    for _ in range(256):
        match = (m >> 8, a >> 8) == (b[1], b[2])
        count = 4 if a & 64 else 3
        name = ''
        for i in range(4):
            k = ((z >> 8) & 31) * 2
            if i < count and k:
                name += pairs[k:k+2]
            a, m, z = m, z, (a + m + z) & 65535
        if match:
            system = name.replace('?', '').capitalize()
            break
    return dict(location=system, galaxy=b[15]+1, credits=int.from_bytes(b[9:13], 'big')/10,
                tally=round(int.from_bytes(b[71:73], 'little') + b[50]/256, 1))


def inspect(base, name=None, compare=None, agent=False):
    params = {}
    if agent:
        name, expected = agent_record(base)
        params = {'file': name, 'bytes': len(expected)}
    elif name:
        params = {'file': name}
    url = base + '/api/flash-save' + ('?' + urlencode(params) if params else '')
    result = read_json(url)
    if compare or agent:
        if compare:
            expected = compare.read_bytes()
        ok = (result.get('state') == 'found' and result.get('source') == 'flash'
              and result['file'].upper() == name.upper()
              and result['checked_bytes'] == len(expected)
              and result['crc32'] == f'{zlib.crc32(expected):08x}')
        if agent:
            ok = ok and result['machine'] == 'master' and result['builtin_active'] and result['size'] == 256
            if ok:
                result['matched_commander'] = elite_info(expected)
        result['matches_reference'] = ok
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host', help='Presto host name or IP address')
    parser.add_argument('file', nargs='?', help='DFS file such as $.SCORES')
    parser.add_argument('--compare', type=Path, help='compare file with a local copy')
    parser.add_argument('--agent', action='store_true', help='compare the built-in Master Elite Agent save buffer')
    args = parser.parse_args()
    if (args.agent and (args.file or args.compare)) or (args.compare and not args.file):
        parser.error('Pass a DFS file with --compare, or use --agent alone')
    try:
        result = inspect('http://' + args.host, args.file, args.compare, args.agent)
        print(json.dumps(result, indent=2))
        if result.get('matches_reference') is False:
            raise SystemExit(1)
    except (OSError, ValueError, KeyError) as exc:
        parser.exit(2, f'Could not verify save: {exc}\n')
