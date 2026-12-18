"""shader_split: 12-byte sized zlib wrapper ({u32 inflated, u32 stored, u32 align4(12 + stored)} before one complete zlib stream, optionally nested and optionally followed by a trailer)
is inflated before the scan (sized_zlib), and other forms are left alone. No game files needed."""
import os
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest.mock import patch

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'dm/gfx/tools'))
_had = os.environ.get('DM_GAME'); os.environ['DM_GAME'] = '0100199023B2E000'   # shader_split loads a profile at import; other tests expect no default game
import shader_split as ss
if _had is None: del os.environ['DM_GAME']
else: os.environ['DM_GAME'] = _had


def wrap(data, *, usz=None, csz=None, bsz=None, trailer=b''):
    z = zlib.compress(data, 9)
    u = len(data) if usz is None else usz
    c = len(z) if csz is None else csz
    b = ((12 + c + 3) & ~3) if bsz is None else bsz
    pad = b'\x00' * max(0, b - (12 + len(z)))
    return struct.pack('<3I', u, c, b) + z + pad + trailer


class SizedZlib(unittest.TestCase):
    def test_single_and_nested_layers_are_inflated(self):
        data = bytes(range(256)) * 20
        self.assertEqual(ss.sized_zlib(wrap(data)), data)
        self.assertEqual(ss.sized_zlib(wrap(wrap(data), trailer=b'tail' * 10)), data)

    def test_other_forms_are_left_alone(self):
        data = b'GLSL' + bytes(64)
        self.assertIsNone(ss.sized_zlib(bytes(16)))
        self.assertIsNone(ss.sized_zlib(data))
        self.assertIsNone(ss.sized_zlib(wrap(data, usz=len(data) + 1)))       # inflated length disagrees
        self.assertIsNone(ss.sized_zlib(wrap(data, usz=0)))                   # zero inflated length
        self.assertIsNone(ss.sized_zlib(wrap(data, bsz=len(wrap(data)) + 4))) # block extends past EOF
        self.assertIsNone(ss.sized_zlib(wrap(data, bsz=len(wrap(data)) - 1))) # unaligned block size
        z = zlib.compress(data)
        bad_csz = struct.pack('<3I', len(data), len(z) + 4, (12 + len(z) + 4 + 3) & ~3) + z + b'junk' + bytes(4)
        self.assertIsNone(ss.sized_zlib(bad_csz))                             # trailing unused bytes inside csz

    def test_scan_reads_nested_inflated_file(self):
        inner = b'\x91\x68\x86\x19' + bytes(64)
        nested = wrap(wrap(inner), trailer=b'\x00' * 40)
        with patch.object(ss, 'glslc_shaders', return_value=[]) as glslc_shaders, tempfile.TemporaryDirectory() as t:
            p = os.path.join(t, 'normal.shbin')
            with open(p, 'wb') as f: f.write(nested)
            ss.scan_file_in((p, 'compiled/shaders/normal.shbin'))
        self.assertEqual([bytes(call.args[0]) for call in glslc_shaders.call_args_list], [inner])


if __name__ == '__main__':
    unittest.main()
