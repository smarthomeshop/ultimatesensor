"""Offline gate. Usage: python verify_selftest_images.py MANIFEST_STEM FACTORY_BIN OTA_BIN"""
from pathlib import Path
import hashlib
import json
import sys


def verify(profile, factory, ota):
    if not ota or not factory.endswith(ota):
        raise ValueError("The OTA application differs from the USB application")
    begin = b'{"type":"begin","profile":"'
    if ota.count(begin) != 1 or b'SHS_TEST/1 ' not in ota or b'{"type":"result"' not in ota:
        raise ValueError("Missing or ambiguous USB test in the application")
    s = ota[ota.index(begin):].split(b'\0', 1)[0].decode('utf-8')
    announcement = json.loads(s)
    if announcement['profile'] != profile:
        raise ValueError("Incorrect hardware or network profile")
    ids = [t if isinstance(t, str) else t['id'] for t in announcement['tests']]
    if not ids or len(ids) != len(set(ids)) or not 1 <= announcement['timeout'] <= 60:
        raise ValueError("Invalid self-test declaration")
    if b'{"type":"test"' not in ota:
        raise ValueError("Missing checks")
    return dict(profile=profile, tests=ids, begin_bytes=len(s.encode())+11,
                timeout=announcement['timeout'], offset=len(factory)-len(ota),
                ota_sha256=hashlib.sha256(ota).hexdigest(),
                factory_sha256=hashlib.sha256(factory).hexdigest())


if __name__ == '__main__':
    print(json.dumps(verify(sys.argv[1], Path(sys.argv[2]).read_bytes(), Path(sys.argv[3]).read_bytes())))
