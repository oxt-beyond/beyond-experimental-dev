# The tests' fonts, and the same with one thing changed in each
import importlib.util, os, struct, sys
sys.dont_write_bytecode = True
spec = importlib.util.spec_from_file_location('make_fonts', 'tests/lcs-input-files/fonts/make-fonts.py'); M = importlib.util.module_from_spec(spec); spec.loader.exec_module(M)
out = sys.argv[1]
WHAT = ('OXT Probe %s', 'Regular', M.ENGLISH, 400, 2000)
def rebuild(data, change):
    n = struct.unpack('>H', data[4:6])[0]; tables = {}
    for i in range(n):
        tag, c, o, l = struct.unpack('>4s3I', data[12 + 16 * i:28 + 16 * i]); tables[tag] = data[o:o + l]
    tables[b'head'] = tables[b'head'][:8] + b'\0' * 4 + tables[b'head'][12:]
    change(tables)
    count = len(tables); power = count.bit_length() - 1
    header = struct.pack('>I 4H', 0x10000, count, 16 << power, power, (count << 4) - (16 << power)); places, body = {}, b''
    for tag in sorted(tables):
        places[tag] = len(header) + 16 * count + len(body); body += M.padded(tables[tag])
    whole = header + b''.join(struct.pack('>4s 3I', t, M.checksum(tables[t]), places[t], len(tables[t])) for t in sorted(tables)) + body
    at = places[b'head'] + 8
    return whole[:at] + struct.pack('>I', (0xb1b0afba - M.checksum(whole)) & 0xffffffff) + whole[at + 4:]
def put(tag, at, fmt, *v):
    def change(t): t[tag] = t[tag][:at] + struct.pack(fmt, *v) + t[tag][at + struct.calcsize(fmt):]
    return change
def both_names(t):
    n = struct.unpack('>H', t[b'name'][2:4])[0]; s = struct.unpack('>H', t[b'name'][4:6])[0]; recs = []
    for i in range(n):
        p, e, l, k, ln, o = struct.unpack('>6H', t[b'name'][6 + 12 * i:18 + 12 * i]); text = t[b'name'][s + o:s + o + ln].decode('utf-16-be'); recs += [(1, 0, 0, k, text.encode('ascii')), (p, e, l, k, text.encode('utf-16-be'))]
    recs.sort(key=lambda r: r[:4]); r = body = b''
    for p, e, l, k, b in recs: r += struct.pack('>6H', p, e, l, k, len(b), len(body)); body += b
    t[b'name'] = struct.pack('>3H', 0, len(recs), 6 + len(r)) + r + body
def two_cmaps(t):
    sub = t[b'cmap'][12:]; t[b'cmap'] = struct.pack('>2H', 0, 2) + struct.pack('>2HI', 0, 3, 20) + struct.pack('>2HI', 3, 1, 20) + sub
def notdef(t):
    g = t[b'glyf']; t[b'glyf'] = g + g; t[b'loca'] = struct.pack('>3H', 0, len(g) // 2, len(g)); t[b'hmtx'] = struct.pack('>HhHh', 2000, 100, 2000, 100)
def longer_loca(t):
    g = len(t[b'glyf']); t[b'loca'] = struct.pack('>3I', 0, 0, g); put(b'head', 50, '>h', 1)(t)
def more(t): t[b'DSIG'] = struct.pack('>I2H', 1, 0, 0)
def gasp(t): t[b'gasp'] = struct.pack('>4H', 1, 1, 0xffff, 15)
def post2(t): t[b'post'] = struct.pack('>I', 0x20000) + t[b'post'][4:] + struct.pack('>3H', 2, 0, 36)
def big(t): t[b'name'] = t[b'name'] + b'\0' * 4096
def no_trail(t): t[b'glyf'] = t[b'glyf'][:-2]; t[b'glyf'] += b'\0' * (-len(t[b'glyf']) % 2); t[b'loca'] = struct.pack('>3H', 0, 0, len(t[b'glyf']) // 2)
def all_of(*c):
    def change(t):
        for x in c: x(t)
    return change
VARIANTS = dict(same=lambda t: None, mac_names=both_names, two_cmaps=two_cmaps, notdef=notdef, loca32=longer_loca, dsig=more, gasp=gasp, post2=post2, big=big,
    dates=put(b'head', 20, '>2q', 3800000000, 3800000000), zones=put(b'maxp', 14, '>H', 2), lowest=put(b'head', 46, '>H', 6), os2v3=put(b'OS/2', 0, '>H', 3), loca_exact=no_trail,
    lsb_flag=put(b'head', 16, '>H', 0), revision=put(b'head', 4, '>I', 0x10041), default_char=put(b'OS/2', 90, '>H', 0x20), no_loca_hint=put(b'head', 48, '>h', 1),
    everything=all_of(both_names, two_cmaps, notdef, gasp, post2, big, put(b'head', 20, '>2q', 3800000000, 3800000000), put(b'maxp', 14, '>H', 2)))
for name, change in VARIANTS.items():
    data = M.font(WHAT[0] % name, *WHAT[1:])
    with open(os.path.join(out, name + '.ttf'), 'wb') as f: f.write(rebuild(data, change))
