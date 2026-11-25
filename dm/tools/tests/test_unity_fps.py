"""Unity's frame-rate settings, found through the engine's internal-call table (dm/tools/unity_fps.py), on synthetic code, no game files: Unity 6000's layout (the QualitySettings
global read directly, levels of 1 << 8 bytes), Unity 2021's (a thunk to the targetFrameRate setter, QualitySettings from the managers array, levels of 0xa8 bytes by madd), a getter
it cannot read, names with no function table after them, and a main without the table; Unity 2019.4's registration from code (a name registered with two
functions gives none) with a framed manager getter, and Unity 2017.4's managers-array lookup."""
import struct
import sys
import unittest
from typing import Any
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from nso_asm import ADRP, ADDI, LDRX, B
import unity_fps

RET = 0xd65f03c0
TEXT, RO, DATA, END = 0x8000, 0x8000, 0xa000, 0xc000
MOD0, DYN, RELA, STRINGS, NAMES = 0x40, 0x9000, 0x9100, 0x8800, 0xa100
TFR_G, QS_G, CTX = 0xa800, 0xa808, 0xa900   # the targetFrameRate global, the QualitySettings global, the managers array
OTHER, REAL = 'UnityEngine.Application::get_targetFrameRate', 'UnityEngine.Internal::SetTargetFrameRate'


def str_w0(n, off): return 0xB9000000 | (off // 4) << 10 | n << 5
def ldrsw(t, n, off): return 0xB9800000 | (off // 4) << 10 | n << 5 | t
def ldr_w(t, n, off): return 0xB9400000 | (off // 4) << 10 | n << 5 | t
def add_lsl(d, n, m, s): return 0x8B000000 | m << 16 | s << 10 | n << 5 | d
def madd(d, n, m, a): return 0x9B000000 | m << 16 | a << 10 | n << 5 | d
def smaddl(d, n, m, a): return 0x9B200000 | m << 16 | a << 10 | n << 5 | d
def movz(d, v): return 0x52800000 | v << 5 | d
def bl(frm, to): return 0x94000000 | (((to - frm) >> 2) & 0x3FFFFFF)
def ldr_idx(t, n, m): return 0xF860D800 | m << 16 | n << 5 | t   # ldr xT, [xN, wM, sxtw #3]
def ldrsw_idx(t, n, m): return 0xB8A07800 | m << 16 | n << 5 | t   # ldrsw xT, [xN, xM, lsl #2]
def add_reg(d, n, m): return 0x8B000000 | m << 16 | n << 5 | d
def ldrx_idx(t, n, m): return 0xF8607800 | m << 16 | n << 5 | t    # ldr xT, [xN, xM, lsl #3]
def cmp_imm(n, imm): return 0xF100001F | (imm << 10) | (n << 5)
def strx0(n): return 0xF9000000 | (n << 5)
def str_s0(n, off=0): return 0xBD000000 | (off // 4) << 10 | (n << 5)
def blr(r): return 0xD63F0000 | (r << 5)
def scvtf(d, n): return 0x1E220000 | (n << 5) | d                  # scvtf sD, wN
def movz_hi(d, v): return 0x52A00000 | (v << 5) | d                # movz wD, #v, lsl #16
def fmov_s(d, n): return 0x1E270000 | (n << 5) | d                 # fmov sD, wN
def fdiv_s(d, n, m): return 0x1E201800 | (m << 16) | (n << 5) | d  # fdiv sD, sN, sM


def setter(at): return [ADRP(8, at, TFR_G), str_w0(8, TFR_G & 0xfff), RET]


def getter6000(at): return [ADRP(8, at, QS_G), LDRX(8, 8, (QS_G & 0xfff) // 8), ldrsw(9, 8, 0x64), LDRX(8, 8, 0x20 // 8), add_lsl(8, 8, 9, 8), ldr_w(0, 8, 0x88), RET]


def context(at):   # GetManagerFromContext(K) at at + 8: mov w0, #11; b there; adrp x8; add x8, x8, #lo; ldr x0, [x8, w0, sxtw #3]; ret
    return [movz(0, 11), B(at + 4, at + 8), ADRP(8, at + 8, CTX), ADDI(8, 8, CTX & 0xfff), ldr_idx(0, 8, 0), RET]


def context2019(at):   # Unity 2019.4 (Pokémon Brilliant Diamond): a framed getter, stp; mov x29, sp; mov w0, #11; bl H; ldp; ret, with H as in context
    return [0xA9BF7BFD, 0x910003FD, movz(0, 11), bl(at + 12, at + 24), 0xA8C17BFD, RET, ADRP(8, at + 24, CTX), ADDI(8, 8, CTX & 0xfff), ldr_idx(0, 8, 0), RET]


def context2017(at):   # Unity 2017.4 (Return of the Obra Dinn): framed, and H adds the index first: add x8, x8, w0, sxtw #3; ldr x0, [x8, #0xc0]
    return [0xA9BF7BFD, 0x910003FD, movz(0, 11), bl(at + 12, at + 24), 0xA8C17BFD, RET, ADRP(8, at + 24, CTX), ADDI(8, 8, CTX & 0xfff), 0x8B20CD08, LDRX(0, 8, 0xc0 // 8), RET]


GOT = 0xa200   # the relocated slots code registration loads the functions from


def register(names):
    """Unity 2019.4's registration from code: per name, adrp x1; ldr x1, [x1, #slot] (the function), adrp x0; add x0, x0, #lo (the name), bl the register call (at 'reg')"""
    def code(at, reg):
        w, s = [], STRINGS
        for i, name in enumerate(names):
            a = at + 4 * len(w)
            w += [ADRP(1, a, GOT), LDRX(1, 1, (GOT & 0xfff) // 8 + i), ADRP(0, a + 8, s), ADDI(0, 0, s & 0xfff), bl(a + 16, reg)]
            s += len(name) + 1
        return w + [RET]
    return code


def getter2021(at, ctx):
    return [0xA9BF7BFD, bl(at + 4, ctx), ldrsw(8, 0, 0x4c), movz(10, 0xa8), LDRX(9, 0, 0x30 // 8), madd(8, 8, 10, 9), ldr_w(0, 8, 0x68), 0xA8C17BFD, RET]


def getter6000_3(at, ctx):
    return [0xA9BF7BFD, 0x910003FD, bl(at + 8, ctx), ldrsw(8, 0, 0x64), movz(10, 0x108), LDRX(9, 0, 0x20 // 8), smaddl(8, 8, 10, 9), ldr_w(0, 8, 0x88), 0xA8C17BFD, RET]


def _build_image(funcs: dict, order, extra_blobs=()):
    """Allocate an image with MOD0/DYN headers, place functions in `order`, and apply optional rodata blobs."""
    img = bytearray(END)
    struct.pack_into('<I', img, 4, MOD0); img[MOD0:MOD0 + 4] = b'MOD0'; struct.pack_into('<i', img, MOD0 + 4, DYN - MOD0)
    at, placed = 0x1000, {}
    for name in order:
        f: Any = funcs.get(name)
        if f is None: continue
        code, refs = f if isinstance(f, tuple) else (f, [])
        words = code(at, *[placed[r] for r in refs])
        struct.pack_into('<' + 'I' * len(words), img, at, *words); placed[name] = at; at += 4 * len(words) + 0x20
    for off, blob in extra_blobs:
        img[off:off + len(blob)] = blob
    return img, placed


def _pack_rela(img, rel):
    struct.pack_into('<qQqQqQ', img, DYN, 7, RELA, 8, 24 * len(rel), 0, 0)
    for k, (off, val) in enumerate(rel): struct.pack_into('<QQq', img, RELA + 24 * k, off, 1027, val)   # R_AARCH64_RELATIVE


def image(funcs: dict, names=(unity_fps.TFR, OTHER, unity_fps.VSYNC), table=True, got=()):
    """funcs: {name: code(at) or (code(at, *refs), ref names)}; the name table at NAMES with the function table right after it (relative relocations); got: (slot, function
    name) relocated slots, as code registration reads them. Functions not named in names are placed first, in funcs' order, so later ones can refer to them"""
    order = tuple(k for k in funcs if k not in names) + tuple(names)
    img, placed = _build_image(funcs, order)
    rel, s = [], STRINGS
    for i, name in enumerate(names):
        img[s:s + len(name) + 1] = name.encode() + b'\0'
        rel.append((NAMES + 8 * i, s)); s += len(name) + 1
        if table: rel.append((NAMES + 8 * (len(names) + i), placed.get(name, 0x10)))
    rel += [(slot, placed[name]) for slot, name in got]
    _pack_rela(img, rel)
    return img


def reg_loop(offs_base, fns_base, count):
    """Unity 6000.3+ module registration loop over int32 self-relative name offsets and relocated function pointers."""
    return lambda at, reg: [
        movz(19, 0), ADRP(20, at + 4, offs_base), ADDI(20, 20, offs_base & 0xfff),
        ADRP(21, at + 12, fns_base), ADDI(21, 21, fns_base & 0xfff),
        ldrsw_idx(8, 20, 19), add_reg(0, 20, 8), ldrx_idx(1, 21, 19),
        bl(at + 32, reg), cmp_imm(19, count), RET,
    ]


def offset_image(funcs: dict, names, offs_base=0x8a00, fns_base=NAMES, extra_rel=(), extra_blobs=()):
    """Build a synthetic Unity 6000.3+ image with an int32 self-relative name-offset table and optional extra relocations/rodata blobs."""
    img, placed = _build_image(funcs, tuple(funcs.keys()), extra_blobs=extra_blobs)
    rel, s = list(extra_rel), STRINGS
    for i, name in enumerate(names):
        img[s:s + len(name) + 1] = name.encode() + b'\0'
        struct.pack_into('<i', img, offs_base + 4 * i, s - offs_base)
        s += len(name) + 1
        rel.append((fns_base + 8 * i, placed.get(name, placed['reg'])))
    _pack_rela(img, rel)
    return img


def find(img): return unity_fps.find(bytes(img), TEXT, RO, DATA)


class FindTest(unittest.TestCase):
    def test_unity6000(self):
        out, why = find(image({unity_fps.TFR: setter, unity_fps.VSYNC: getter6000}))
        self.assertEqual(out, {'target': TFR_G, 'qs': (QS_G, 0x64, 0x20, 0x100, 0x88)}, why)

    def test_unity6000_3_offset_table_and_smaddl(self):
        names = (unity_fps.TFR, OTHER, unity_fps.VSYNC)
        funcs = {'ctx': context, 'reg': lambda at: [RET], unity_fps.TFR: setter, unity_fps.VSYNC: (getter6000_3, ['ctx']),
                 'init': (reg_loop(0x8a00, NAMES, len(names)), ['reg'])}
        out, why = find(offset_image(funcs, names))
        self.assertEqual(out, {'target': TFR_G, 'qs': (CTX + 8 * 11, 0x64, 0x20, 0x108, 0x88)}, why)

    def test_unity6000_3_vsync_only_without_tfr(self):
        names = (OTHER, unity_fps.VSYNC)
        funcs = {'ctx': context, 'reg': lambda at: [RET], unity_fps.VSYNC: (getter6000_3, ['ctx']),
                 'init': (reg_loop(0x8a00, NAMES, len(names)), ['reg'])}
        out, why = find(offset_image(funcs, names))
        self.assertEqual(out, {'qs': (CTX + 8 * 11, 0x64, 0x20, 0x108, 0x88)}, why)

    def test_nvn_vsync_and_period_discovery(self):
        names = (unity_fps.TFR, OTHER, unity_fps.VSYNC)
        got_get_itv, vc_slot, vp_slot, vc_g, vp_g = 0xa300, 0xa308, 0xa310, 0xa820, 0xa824
        get_itv_name = b'nvnWindowGetPresentInterval\0'
        nvn_str_at = STRINGS + 0x400
        loader = lambda at: [
            ADRP(1, at, nvn_str_at), ADDI(1, 1, nvn_str_at & 0xfff), blr(19),
            ADRP(8, at + 12, got_get_itv), LDRX(8, 8, (got_get_itv & 0xfff) // 8), strx0(8), RET,
        ]
        def make_caller(vs, ps, with_scvtf=True, with_call=True):
            return lambda at: [
                ADRP(19, at, vs), LDRX(19, 19, (vs & 0xfff) // 8),
                ADRP(8, at + 8, got_get_itv), LDRX(8, 8, (got_get_itv & 0xfff) // 8), LDRX(8, 8, 0),
                blr(8) if with_call else movz(9, 0),
                str_w0(19, 0), scvtf(0, 0) if with_scvtf else movz(9, 0), movz_hi(8, 0x4270), fmov_s(1, 8),
                ADRP(8, at + 40, ps), LDRX(8, 8, (ps & 0xfff) // 8),
                fdiv_s(0, 0, 1), str_s0(8), RET,
            ]
        blobs = ((nvn_str_at - 1, b'\0' + get_itv_name),)
        funcs = {'ctx': context, 'reg': lambda at: [RET], 'ldr': loader, 'clr': make_caller(vc_slot, vp_slot),
                 unity_fps.TFR: setter, unity_fps.VSYNC: (getter6000_3, ['ctx']), 'init': (reg_loop(0x8a00, NAMES, len(names)), ['reg'])}
        out, why = find(offset_image(funcs, names, extra_rel=((vc_slot, vc_g), (vp_slot, vp_g)), extra_blobs=blobs))
        self.assertEqual(out, {'target': TFR_G, 'qs': (CTX + 8 * 11, 0x64, 0x20, 0x108, 0x88), 'nvn_vsync': vc_g, 'nvn_period': vp_g}, why)

        # Without scvtf or without a blr/bl call, nvn_vsync must not match
        for bad_kw in ({'with_scvtf': False}, {'with_call': False}):
            funcs_bad = dict(funcs, clr=make_caller(vc_slot, vp_slot, **bad_kw))
            out, why = find(offset_image(funcs_bad, names, extra_rel=((vc_slot, vc_g), (vp_slot, vp_g)), extra_blobs=blobs))
            self.assertNotIn('nvn_vsync', out, why)

        # Two callers writing distinct globals must fail closed
        vc_slot2, vp_slot2, vc_g2, vp_g2 = 0xa318, 0xa320, 0xa830, 0xa834
        funcs_ambig = dict(funcs, clr2=make_caller(vc_slot2, vp_slot2))
        out, why = find(offset_image(funcs_ambig, names, extra_rel=((vc_slot, vc_g), (vp_slot, vp_g), (vc_slot2, vc_g2), (vp_slot2, vp_g2)), extra_blobs=blobs))
        self.assertNotIn('nvn_vsync', out, why)

    def test_unity6000_3_duplicate_conflicting_registration_is_dropped(self):
        names = (unity_fps.TFR, unity_fps.VSYNC)
        funcs = {'ctx': context, 'reg': lambda at: [RET], 'alt': lambda at: [RET],
                 unity_fps.TFR: setter, unity_fps.VSYNC: (getter6000_3, ['ctx']),
                 'init1': (reg_loop(0x8a00, NAMES, len(names)), ['reg']),
                 'init2': (reg_loop(0x8a00, NAMES + 0x20, len(names)), ['reg'])}
        # init2 points to a second function table where TFR/VSYNC map to distinct functions
        img = offset_image(funcs, names, extra_rel=((NAMES + 0x20, 0x1008), (NAMES + 0x28, 0x1010)))
        out, why = find(img)
        self.assertNotIn('target', out, why)

    def test_unity2021_thunk_and_managers_array(self):
        thunk = (lambda at, real: [B(at, real)], [REAL])
        funcs = {'ctx': context, unity_fps.VSYNC: (getter2021, ['ctx']), REAL: setter, unity_fps.TFR: thunk}
        out, why = find(image(funcs, names=(REAL, unity_fps.TFR, OTHER, unity_fps.VSYNC)))
        self.assertEqual(out, {'target': TFR_G, 'qs': (CTX + 8 * 11, 0x4c, 0x30, 0xa8, 0x68)}, why)

    def test_unity2019_code_registration(self):
        names = (unity_fps.TFR, OTHER, unity_fps.VSYNC)
        for ctx, qs in ((context2019, CTX + 8 * 11), (context2017, CTX + 0xc0 + 8 * 11)):
            funcs = {'ctx': ctx, 'reg': lambda at: [RET], unity_fps.TFR: setter, OTHER: lambda at: [RET], unity_fps.VSYNC: (getter2021, ['ctx']),
                     'init': (register(names), ['reg'])}
            got = [(GOT + 8 * i, n) for i, n in enumerate(names)]
            out, why = find(image(funcs, names=names, table=False, got=got))
            self.assertEqual(out, {'target': TFR_G, 'qs': (qs, 0x4c, 0x30, 0xa8, 0x68)}, why)

    def test_code_registration_twice_is_none(self):
        # the same name registered with two functions: neither is taken
        names = (unity_fps.TFR, unity_fps.TFR + 'X', unity_fps.VSYNC)
        two = lambda at, reg: register((unity_fps.TFR,))(at, reg)[:-1] + [ADRP(1, at + 20, GOT), LDRX(1, 1, (GOT & 0xfff) // 8 + 1), ADRP(0, at + 28, STRINGS),
                                                                         ADDI(0, 0, STRINGS & 0xfff), bl(at + 36, reg), RET]
        funcs = {'reg': lambda at: [RET], 'other': lambda at: [RET], unity_fps.TFR: setter, 'init': (two, ['reg'])}
        out, why = find(image(funcs, names=names, table=False, got=[(GOT, unity_fps.TFR), (GOT + 8, 'other')]))
        self.assertNotIn('target', out, why)

    def test_unread_getter_is_red(self):
        out, why = find(image({unity_fps.TFR: setter, unity_fps.VSYNC: lambda at: [movz(0, 1), RET]}))
        self.assertEqual(out, {'target': TFR_G}, why)
        self.assertIn('[RED] vSyncCount getter', why)

    def test_names_without_functions(self):
        out, why = find(image({unity_fps.TFR: setter, unity_fps.VSYNC: getter6000}, table=False))
        self.assertEqual(out, {}, why)

    def test_not_unity(self):
        out, why = find(image({}, names=('Foo::bar',)))
        self.assertEqual(out, {}, why)


if __name__ == '__main__':
    unittest.main()
