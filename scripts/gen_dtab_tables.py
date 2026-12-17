#!/usr/bin/env python3
"""Generates the dtab module's tables: correctly rounded doubles of ln, sin and 2^t over the
fixed integer domains of libtabby's player spec (section 10), worked out in integer arithmetic.

    python3 -I scripts/gen_dtab_tables.py            write the tables and run the checks
    python3 -I scripts/gen_dtab_tables.py --check    the same, but compare with the files on
                                                     disk instead of writing them

It writes four files:
    src/dtab/dtab_tables.h          the core tables, as C doubles, for src/dtab/dtab.c
    src/dtab/dtab_tables_ext.h      the extended tables, for GEOM_DTAB_EXTENDED builds
    include/geom/dtab/sha256.h      each table's sha256 over its little-endian doubles
    test/dtab/dtab_expected.h       the core values as bit patterns, for test/dtab/test_dtab.c

How the values are computed. Every input is a double, so it's an exact binary fraction. ln 2
comes from 2 atanh(1/3) and ln n from k ln 2 + 2 atanh((n - 2^k) / (n + 2^k)), 2^t from
2^floor(t) times e^(f ln 2) by its Taylor series, and sin from its Taylor series, all as
fixed-point integers with w fraction bits and a generous bound on the accumulated error. The
value is rounded to double at both ends of that interval; when the two ends round differently,
w doubles and it starts over. None of these values sits exactly halfway between two doubles
(the exact cases, 2^integer, ln 1 and sin 0, are handled first), so this always ends.

Then it checks its values over each of the spec tool's ten domains, which are wider than the
core tables for the pitch envelope and the cutoff, against the hashes that tool printed. And
for every entry, core or extended, where the host's libm differs (through Python's math
module: pow, and exp2, which the player's reference build called for pow(2, t)), it works out
what the player does with each value (spec section 10.5):
    - the pitch envelope and the arpeggio: the truncated product with every int32 period. It
      finds the smallest period magnitude where the products differ and fails if that's below
      the spec's bound (11,628,726 for the core tables, 924,615 for the rest);
    - the cutoff: the stored filter values at every rate 4000..192000, and for the 1.x
      extended form the three filter coefficients for every resonance as well;
    - the resonance: the value rounded to float;
    - ln: the gain under both gain laws for every amp 0..100 and mixing level -32768..32767;
    - sin: nothing, since the player multiplies it by 0.
It also works out which pitch-envelope inputs the extended tables need, for question M1 of the
spec, and checks the extended ranges against that. The re-checks are meant for the spec's
reference platform (macOS arm64); elsewhere they compare with that host's libm instead.
"""
import hashlib
import math
import os
import struct
import sys
from array import array
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# Bound on the error of every fixed-point result below, in units of its last bit. The series
# here stay under a few thousand units; this leaves a wide margin.
ERR = 1 << 24
START_BITS = 160

# The player's periods are 32-bit signed integers, and any of them, 0 and negative ones
# included, can be multiplied by a pitch-envelope or arpeggio power (spec section 10.5,
# answers 3 and 8). The product converts to int32 with saturation.
INT_MIN, INT_MAX = -(1 << 31), (1 << 31) - 1
RATES = range(4000, 192001)      # every output rate the player accepts (spec section 10.3)
# Section 10.2's bounds: below these period magnitudes the correctly rounded powers give the
# reference's state. The core bound covers pe 0..2048, the other every pe.
PERIOD_BOUND_CORE = 11628726
PERIOD_BOUND = 924615
RK_FACTOR = 0.0012169999536126852    # the 2.x cutoff's float rate constant (answer 2)
CB_FACTOR = 0.001217                 # the 1.x cutoff's double rate constant (answer 2)


def f32(v):
    """v rounded to the nearest float, as a double."""
    return struct.unpack('<f', struct.pack('<f', v))[0]


# The constants, as the spec gives them. The float ones are rounded to float and widened back.
K = 0.024736950028266088
C1 = f32(-0.031143074855208397)
C = 0.031143076087580063
C2 = f32(-0.0416666679084301)
C3 = f32(-0.05000000074505806)


# ---- fixed-point series ---------------------------------------------------------------------

def atanh_fixed(p, q, w):
    """atanh(p/q) * 2^w for 0 <= p/q <= 1/3, within 2 units a term."""
    total, power, k = 0, (p << w) // q, 0
    p2, q2 = p * p, q * q
    while power:
        total += power // (2 * k + 1)
        power = power * p2 // q2
        k += 1
    return total


_ln2_cache = {}


def ln2_fixed(w):
    if w not in _ln2_cache:
        _ln2_cache[w] = 2 * atanh_fixed(1, 3, w)
    return _ln2_cache[w]


def ln_fixed(n, w):
    """ln n * 2^w for an integer n >= 2."""
    k = n.bit_length() - 1
    m = 1 << k
    return k * ln2_fixed(w) + 2 * atanh_fixed(n - m, n + m, w)


def exp_fixed(y, w):
    """e^(y / 2^w) * 2^w for 0 <= y < 2^w."""
    one = 1 << w
    total, term, n = one, one, 1
    while term:
        term = (term * y >> w) // n
        total += term
        n += 1
    return total


def exp2_fixed(t, w):
    """(a, e) with 2^t close to a * 2^e, for a double t that isn't an integer."""
    ft = Fraction(t)
    n = math.floor(ft)
    f = ft - n
    y = f.numerator * ln2_fixed(w) // f.denominator
    return exp_fixed(y, w), n - w


def sin_fixed(x, w):
    """(a, e) with sin x close to a * 2^e, for a double 0 < |x| < 4."""
    fx = Fraction(x)
    xf = (fx.numerator << w) // fx.denominator   # exact: the denominator is at most 2^w
    x2 = xf * xf >> w
    total, mag, k = xf, xf, 1
    while mag:
        mag = (mag * x2 >> w) // ((2 * k) * (2 * k + 1))
        total += -mag if k % 2 else mag
        k += 1
    return total, -w


def scaled(a, e):
    """a * 2^e rounded to the nearest double (Python's int to float and int / int both round
    correctly)."""
    return float(a << e) if e >= 0 else a / (1 << -e)


def correctly_rounded(fixed, x):
    w = START_BITS
    while True:
        a, e = fixed(x, w)
        lo, hi = scaled(a - ERR, e), scaled(a + ERR, e)
        if lo == hi:
            return lo
        w *= 2
        if w > 1 << 16:
            raise RuntimeError('no decision for %r' % (x,))


def cr_ln(n):
    n = int(n)
    if n == 1:
        return 0.0
    return correctly_rounded(lambda v, w: (ln_fixed(v, w), -w), n)


def cr_sin(x):
    if x == 0.0:
        return 0.0
    return correctly_rounded(sin_fixed, x)


def cr_exp2(t):
    if t == math.floor(t):
        return math.ldexp(1.0, int(t))
    return correctly_rounded(exp2_fixed, t)


# ---- the domains ----------------------------------------------------------------------------

class Domain:
    def __init__(self, name, kind, arg, first, last, base=None):
        self.name, self.kind, self.arg, self.first, self.last = name, kind, arg, first, last
        self.base = base or name   # the function it's a table of: 'penv' for 'penv_lo'

    def inputs(self):
        return range(self.first, self.last + 1)

    def args(self):
        return [self.arg(i) for i in self.inputs()]


ARG = {
    'ln': lambda n: float(n),
    'sin': lambda i: i * K,
    'arp': lambda k: -k / 12.0,
    'penv': lambda pe: -(pe - 1024) / 768.0,
    'res_c1': lambda r: r * C1,
    'res_c': lambda r: -r * C,
    'cut_c2': lambda x: x * C2,
    'cut_c3': lambda x: x * C3,
    'cut_24': lambda x: -x / 24.0,
    'cut_120': lambda x: -x / 120.0,
}
KIND = {'ln': 'ln', 'sin': 'sin'}

# The core tables, in the order of the header's GEOM_DTAB_TABLE_* ids.
CORE = [
    Domain('ln', 'ln', ARG['ln'], 1, 67),
    Domain('sin', 'sin', ARG['sin'], 0, 127),
    Domain('arp', 'pow2', ARG['arp'], 0, 15),
    Domain('penv', 'pow2', ARG['penv'], 0, 2048),
    Domain('res_c1', 'pow2', ARG['res_c1'], 0, 127),
    Domain('res_c', 'pow2', ARG['res_c'], 0, 127),
    Domain('cut_c2', 'pow2', ARG['cut_c2'], 0, 127),
    Domain('cut_c3', 'pow2', ARG['cut_c3'], 0, 127),
    Domain('cut_24', 'pow2', ARG['cut_24'], 0, 127),
    Domain('cut_120', 'pow2', ARG['cut_120'], 0, 127),
]

# The extended tables (GEOM_DTAB_EXTENDED), after the core ones in the id order: option (a) of
# the spec's question M1. For the pitch envelope that's only the pe where the player's product
# with some int32 period depends on the value: not 0 for every period, and not saturated for
# every nonzero one. main() works that out again and checks it against these ranges. For the
# cutoff it's all of x 128..2047.
EXTENDED = [
    Domain('penv_lo', 'pow2', ARG['penv'], -22783, -1, 'penv'),
    Domain('penv_hi', 'pow2', ARG['penv'], 2049, 24832, 'penv'),
    Domain('cut_c2_ext', 'pow2', ARG['cut_c2'], 128, 2047, 'cut_c2'),
    Domain('cut_c3_ext', 'pow2', ARG['cut_c3'], 128, 2047, 'cut_c3'),
    Domain('cut_24_ext', 'pow2', ARG['cut_24'], 128, 2047, 'cut_24'),
    Domain('cut_120_ext', 'pow2', ARG['cut_120'], 128, 2047, 'cut_120'),
]

# The spec tool's ten domains and the hashes it printed on the reference Mac. The pitch
# envelope and the four cutoff forms cover more than the core tables do.
TOOL = [
    ('ln', 1, 67, '545e4f5659bb05e679e910a6b8b3066dca3033a9582a0827d83d37f9370eb358'),
    ('sin', 0, 127, 'd28921a0d996503b7f39c7335067b6698f805c8ddef090fbc2eb96edee7f6f65'),
    ('arp', 0, 15, '4f0aa5e5aa5633879fd4af144fb55a52a6f638c7f7bd05b3b3a684a70ece0250'),
    ('penv', -32768, 32767, 'b60b585ef78df900624ee0e269dbb63cb0537e8abe0e5612a3d8c58349a39598'),
    ('res_c1', 0, 127, '620864c4074f622e81ba634693893b9347f94d375823d4d18ccafce2cb811691'),
    ('res_c', 0, 127, 'd4e39ffe04f29f02ef6593fc90a11d6835445d6873ac37b2c5237ca0450dda82'),
    ('cut_c2', 0, 2047, '58d2156837eb4eacad3b1840fc06a172f3f000f1a422829554762eb9eaeaddf7'),
    ('cut_c3', 0, 2047, 'e1cbb29a321797fc00362bfaa539d1184dd13f1c84501fc8813b5fe8588c299c'),
    ('cut_24', 0, 2047, '1af5238728e13be58c02cb4fce7a53b60d8b66bfb97f1e79bd2f175174968d60'),
    ('cut_120', 0, 2047, '2d5fc46c005294bd6f8bbe766b0d49870a79eccd48da7e6e50f14b41c42a1948'),
]

CR = {'ln': cr_ln, 'sin': cr_sin, 'pow2': cr_exp2}
HOST = {'ln': [('log', math.log)], 'sin': [('sin', math.sin)],
        'pow2': [('pow', lambda t: math.pow(2.0, t))]}
if hasattr(math, 'exp2'):
    HOST['pow2'].append(('exp2', math.exp2))


def kind_of(name):
    return KIND.get(name, 'pow2')


def sha256_doubles(values):
    h = hashlib.sha256()
    for v in values:
        h.update(struct.pack('<d', v))
    return h.hexdigest()


def bits(v):
    return struct.unpack('<Q', struct.pack('<d', v))[0]


# ---- the player's use of each value ---------------------------------------------------------

def period_product(period, v):
    """The player's truncated product with a period, saturated to int."""
    p = math.trunc(period * v)
    return INT_MIN if p < INT_MIN else INT_MAX if p > INT_MAX else p


def _first_mul_in(a, m, lo, hi):
    """The smallest x >= 0 with lo <= a x mod m <= hi, or None, for 0 <= lo <= hi < m. The usual
    Euclid-like recursion: if no multiple of a lands in [lo, hi] directly, the y with
    a x - m y in [lo, hi] solve the same problem one step down, with (m mod a, a)."""
    if lo == 0:
        return 0
    if a == 0:
        return None
    x = -(-lo // a)
    if a * x <= hi:
        return x
    y = _first_mul_in(m % a, a, (-hi) % a, (-lo) % a)
    if y is None:
        return None
    x = -(-(lo + m * y) // a)
    return x if a * x - m * y <= hi else None


def first_mod_in(a, b, m, lo, hi):
    """The smallest x >= 0 with lo <= (a x + b) mod m <= hi, or None."""
    if hi - lo + 1 >= m:
        return 0
    a %= m
    l2, h2 = (lo - b) % m, (hi - b) % m
    if l2 <= h2:
        return _first_mul_in(a, m, l2, h2)
    found = [x for x in (_first_mul_in(a, m, 0, h2), _first_mul_in(a, m, l2, m - 1)) if x is not None]
    return min(found) if found else None


def min_period(a, b):
    """The smallest period magnitude 1..2^31 at which the player's truncated products with the
    positive doubles a and b differ, or None. The product is odd in the period, so negative
    periods give the same answer, and period 0 gives 0 for both.

    Searching 2^31 periods one at a time is too slow here, so for each range [2^j, 2^(j+1)) it
    asks for the periods where an integer could fall between the two products, allowing half
    an ulp of rounding on each side. That's a linear congruence in exact integers, which
    first_mod_in solves; each period it finds is then checked with the real double products,
    and the search goes on past any that don't differ."""
    lo, hi = min(a, b), max(a, b)
    top = min(1 << 31, int(2.0 ** 31 / lo) + 2)   # past here both products saturate
    fl, fh = Fraction(lo), Fraction(hi)
    j = 0
    while True:
        p0, p1 = 1 << j, min(1 << (j + 1), top + 1)
        if p0 >= p1:
            return None
        eps = Fraction(2) ** (math.frexp(p1 * hi)[1] - 54)   # half an ulp of the largest product
        d = max(fl.denominator, fh.denominator, eps.denominator)
        h, w, e = int(fh * d), int((fh - fl) * d), int(eps * d)
        x0 = p0
        while x0 < p1:
            k = first_mod_in(h, (h * x0 + e) % d, d, 0, p1 * w + 2 * e)
            if k is None or x0 + k >= p1:
                break
            p = x0 + k
            if period_product(p, a) != period_product(p, b):
                return p
            x0 = p + 1
        j += 1


def forced(v):
    """Whether the player's product with v is the same for every int32 period whatever v's
    last bits are: 0 for every period, or saturated for every nonzero one. The product only
    grows with the period, so the ends decide it."""
    if period_product(INT_MIN, v) == 0 and period_product(INT_MAX, v) == 0:
        return True
    return period_product(1, v) == INT_MAX and period_product(-1, v) == INT_MIN


def f32_list(values):
    """Each double rounded to float, as doubles."""
    return list(array('f', values))


def cutoff_states(form, x, value, cut24):
    """What the player stores for cutoff input x at every rate, given the value of the form's
    power and, for the 1.x extended form, of 2^(-x/24) (spec section 10.5, answer 2). A list of
    floats for three of the forms; for 1.x extended, the double c, whose filter coefficients
    cutoff_coeffs_1x_ext works out."""
    if form in ('cut_c2', 'cut_c3'):
        rk = f32_list([r * f32(RK_FACTOR) for r in f32_list(list(RATES))])
        if form == 'cut_c2':
            return f32_list([k * value for k in rk])
        return f32_list([max(k * value, 0.5) for k in rk])
    cb = f32_list([(cut24 * r) * CB_FACTOR for r in RATES])
    if form == 'cut_24':
        return cb
    return [max(c * value, 0.5) for c in cb]


def coeffs_1x_ext(c, d):
    """The three stored filter coefficients for the 1.x extended form, from the double c and
    the resonance's float d (answer 2)."""
    e = f32(c * c)
    dd = f32((2 * d - (1 - 2 * d) / c) * c)
    g = 1 / ((e + dd) + 1)
    b = (e + e) + dd
    return f32(g), f32(b * g), f32((1 - g) - b * g)


def cutoff_differs(form, x, a, b, a24, b24, res_d):
    """The rates (and for 1.x extended, resonances) where the player's stored cutoff differs
    between two sets of values, as a count."""
    sa, sb = cutoff_states(form, x, a, a24), cutoff_states(form, x, b, b24)
    if form != 'cut_120':
        return sum(1 for u, v in zip(sa, sb) if u != v)
    n = 0
    for u, v in zip(sa, sb):
        if u != v:
            n += sum(1 for d in res_d if coeffs_1x_ext(u, d) != coeffs_1x_ext(v, d))
    return n


def gain_differs(a, b):
    """Whether two values of ln n give a different gain for some amp 0..100 and mixing level
    (taken as -32768..32767) under either gain law (spec section 10.5, answer 7)."""
    ya, yb = a * 20.0, b * 20.0
    za, zb = 20.0 * a, 20.0 * b
    if ya == yb and za == zb:
        return False
    for amp in range(101):
        for level in range(-32768, 32768):
            k = float(amp + level - 40)
            if math.trunc(ya + k) != math.trunc(yb + k):
                return True
            if math.trunc(((za + amp) + level - 64.0) + 20.0) != math.trunc(((zb + amp) + level - 64.0) + 20.0):
                return True
    return False


def recheck(d, label, lib, full, failures, bounds):
    """Compares the host's function with one table, and checks that every difference vanishes
    in what the player does with the value. full holds the correctly rounded values of every
    base function over the tool's domains."""
    cr = full[d.base]
    diff = [i for i in d.inputs() if lib(d.arg(i)) != cr[i]]
    note, bad = '', []
    if d.base in ('penv', 'arp'):
        # the smallest period magnitude at which each difference shows in the product
        found = [(min_period(cr[i], lib(d.arg(i))), i) for i in diff]
        found = [(p, i) for p, i in found if p is not None]
        limit = PERIOD_BOUND_CORE if d.name in ('penv', 'arp') else PERIOD_BOUND
        bad = [i for p, i in found if p < limit]
        if found:
            p, i = min(found)
            bounds.append((p, d.name, label, i))
            note = 'the product first differs at period magnitude %d (pe %d)' % (p, i)
        else:
            note = 'the product agrees for every int32 period' if diff else ''
        if bad:
            note += '; BELOW the spec\'s bound %d at %r' % (limit, bad)
    elif d.name.startswith('res_'):
        bad = [i for i in diff if f32(cr[i]) != f32(lib(d.arg(i)))]
        note = 'both round to the same float' if not bad else 'the floats DIFFER at %r' % bad
    elif d.base.startswith('cut_'):
        # every rate, and for 1.x extended every resonance, on what the player stores; the 1.x
        # extended form also takes 2^(-x/24) at the same x, compared the same way
        if d.base == 'cut_120':
            diff = [i for i in d.inputs() if lib(d.arg(i)) != cr[i] or lib(ARG['cut_24'](i)) != full['cut_24'][i]]
        res_d = [f32(full['res_c'][r]) for r in range(128)]
        for i in diff:
            n = cutoff_differs(d.base, i, cr[i], lib(d.arg(i)), full['cut_24'][i], lib(ARG['cut_24'](i)), res_d)
            if n:
                bad.append(i)
        rates = 'every rate %d..%d' % (RATES[0], RATES[-1])
        note = ('the stored coefficients agree at ' + rates) if not bad else 'the stored coefficients DIFFER at %r' % bad
    elif d.name == 'sin':
        note = 'the player multiplies by 2 * (50 - 50) = 0' if diff else ''
    else:
        bad = [i for i in diff if gain_differs(cr[i], lib(d.arg(i)))]
        note = 'the gain agrees for every amp and level' if not bad else 'the gain DIFFERS at %r' % bad
    if bad:
        failures.append('%s against host %s' % (d.name, label))
    shown = diff if len(diff) <= 12 else '%r ...' % diff[:12]
    print('  %-11s %-4s %d differ %s %s' % (d.name, label, len(diff), shown if diff else '', note))


# ---- output ---------------------------------------------------------------------------------

def c_array(ctype, name, values, fmt, per_line):
    lines = ['static const %s %s[%d] = {' % (ctype, name, len(values))]
    for i in range(0, len(values), per_line):
        lines.append('    ' + ', '.join(fmt(v) for v in values[i:i + per_line]) + ',')
    lines.append('};')
    return '\n'.join(lines)


def c_double(v):
    r = repr(v)
    return r if ('.' in r or 'e' in r) else r + '.0'


GENERATED = ('/* Generated by scripts/gen_dtab_tables.py from correctly rounded values worked out in\n'
             ' * integer arithmetic. Don\'t edit; run the script again. */\n')


def render(tables, hashes):
    """The generated files, keyed by their paths under the repository."""
    out = {}
    body = [GENERATED.rstrip('\n'),
            '/* The dtab module\'s tables, in the order of the GEOM_DTAB_TABLE_* ids. Included only by',
            ' * src/dtab/dtab.c. */',
            '#ifndef GEOM_DTAB_TABLES_H', '#define GEOM_DTAB_TABLES_H', '']
    for d in CORE:
        body.append('/* %s, %d..%d */' % (DESCRIBE[d.name], d.first, d.last))
        body.append(c_array('double', 'dtab_' + d.name, tables[d.name], c_double, 3))
        body.append('')
    body.append('#endif')
    out[os.path.join('src', 'dtab', 'dtab_tables.h')] = '\n'.join(body) + '\n'

    body = [GENERATED.rstrip('\n'),
            '/* The dtab module\'s extended tables, in the order of their GEOM_DTAB_TABLE_* ids. Included',
            ' * only by src/dtab/dtab.c, and only when it\'s built with GEOM_DTAB_EXTENDED. */',
            '#ifndef GEOM_DTAB_TABLES_EXT_H', '#define GEOM_DTAB_TABLES_EXT_H', '']
    for d in EXTENDED:
        body.append('/* %s, %d..%d */' % (DESCRIBE[d.base], d.first, d.last))
        body.append(c_array('double', 'dtab_' + d.name, tables[d.name], c_double, 3))
        body.append('')
    body.append('#endif')
    out[os.path.join('src', 'dtab', 'dtab_tables_ext.h')] = '\n'.join(body) + '\n'

    body = [GENERATED.rstrip('\n'),
            '/* geom/dtab/sha256.h: the sha256 of each dtab table, taken over its entries as',
            ' * little-endian doubles in domain order, as lowercase hexadecimal. The ln, sin, arpeggio',
            ' * and resonance pins equal the hashes libtabby\'s player spec gives for those domains;',
            ' * the spec hashes the pitch envelope and the cutoff over wider domains than the core',
            ' * tables cover. The _LO, _HI and _EXT pins are the extended tables\', built with',
            ' * GEOM_DTAB_EXTENDED. Included by geom/dtab/dtab.h. */',
            '#ifndef GEOM_DTAB_SHA256_H', '#define GEOM_DTAB_SHA256_H', '']
    for d in CORE + EXTENDED:
        body.append('#define GEOM_DTAB_SHA256_%s "%s"' % (d.name.upper(), hashes[d.name]))
    body += ['', '#endif']
    out[os.path.join('include', 'geom', 'dtab', 'sha256.h')] = '\n'.join(body) + '\n'

    body = [GENERATED.rstrip('\n'),
            '/* The generator\'s values as bit patterns, so the test checks the compiled tables against',
            ' * something that didn\'t go through the compiler\'s decimal conversion. */',
            '#ifndef GEOM_TEST_DTAB_EXPECTED_H', '#define GEOM_TEST_DTAB_EXPECTED_H', '',
            '#include <stdint.h>', '']
    consts = [('SIN_K', K), ('RES_C1', C1), ('RES_C', C), ('CUT_C2', C2), ('CUT_C3', C3)]
    for name, v in consts:
        body.append('#define DTAB_EXPECTED_%s 0x%016xull' % (name, bits(v)))
    body.append('')
    for d in CORE:
        body.append(c_array('uint64_t', 'dtab_expected_' + d.name, tables[d.name],
                            lambda v: '0x%016xull' % bits(v), 4))
        body.append('')
    body.append('#endif')
    out[os.path.join('test', 'dtab', 'dtab_expected.h')] = '\n'.join(body) + '\n'
    return out


DESCRIBE = {
    'ln': 'ln n',
    'sin': 'sin(i * K)',
    'arp': '2^(-k / 12)',
    'penv': '2^(-(pe - 1024) / 768)',
    'res_c1': '2^(r * C1)',
    'res_c': '2^(-r * C)',
    'cut_c2': '2^(x * C2)',
    'cut_c3': '2^(x * C3)',
    'cut_24': '2^(-x / 24)',
    'cut_120': '2^(-x / 120)',
}


# ---- main -----------------------------------------------------------------------------------

def main():
    check_only = '--check' in sys.argv[1:]
    failures = []

    # Every value over the tool's domains; the core tables are slices of them.
    full = {}
    for name, first, last, _ in TOOL:
        kind = kind_of(name)
        full[name] = {i: CR[kind](ARG[name](i)) for i in range(first, last + 1)}

    print('The spec tool\'s domains, hashed from this script\'s values:')
    for name, first, last, want in TOOL:
        got = sha256_doubles(full[name][i] for i in range(first, last + 1))
        ok = got == want
        if not ok:
            failures.append('tool hash %s' % name)
        print('  %-8s %6d..%-6d %s %s' % (name, first, last, got, 'matches the tool' if ok else 'DIFFERS from the tool ' + want))

    tables, hashes = {}, {}
    print('\nCore tables (%d entries, %d bytes as doubles):' % (
        sum(d.last - d.first + 1 for d in CORE), 8 * sum(d.last - d.first + 1 for d in CORE)))
    for d in CORE:
        tables[d.name] = [full[d.name][i] for i in d.inputs()]
        hashes[d.name] = sha256_doubles(tables[d.name])
        tool = [t for t in TOOL if t[0] == d.name][0]
        same = (tool[1], tool[2]) == (d.first, d.last)
        print('  %-8s %5d entries  %s%s' % (d.name, len(tables[d.name]), hashes[d.name],
                                             '  (= the tool\'s)' if same else ''))

    print('\nExtended tables (%d entries, %d bytes as doubles):' % (
        sum(d.last - d.first + 1 for d in EXTENDED), 8 * sum(d.last - d.first + 1 for d in EXTENDED)))
    for d in EXTENDED:
        tables[d.name] = [full[d.base][i] for i in d.inputs()]
        hashes[d.name] = sha256_doubles(tables[d.name])
        print('  %-11s %5d entries  %s' % (d.name, len(tables[d.name]), hashes[d.name]))

    # Re-checks against the host libm. A compiler may call exp2(t) where the source says
    # pow(2, t) (Clang does at -O1 and up), so the powers of two are checked against both.
    bounds = []
    print('\nAgainst the host libm (%s):' % sys.platform)
    for d in CORE + EXTENDED:
        for label, lib in HOST[kind_of(d.name)]:
            recheck(d, label, lib, full, failures, bounds)
    for label, _ in HOST['pow2']:
        core = [b for b in bounds if b[2] == label and b[1] in ('penv', 'arp')]
        rest = [b for b in bounds if b[2] == label]
        print('  host %s: the smallest period magnitude where a pitch-envelope product differs is %s in the'
              ' core and %s overall (the spec\'s bounds: %d and %d)' % (
                  label, min(core)[0] if core else 'none', min(rest)[0] if rest else 'none',
                  PERIOD_BOUND_CORE, PERIOD_BOUND))

    # Question M1: which extended inputs the player needs
    print('\nQuestion M1, option (a), over every int32 period:')
    lo_need = [pe for pe in range(-32768, 0) if not forced(full['penv'][pe])]
    hi_need = [pe for pe in range(2049, 32768) if not forced(full['penv'][pe])]
    ext = 32768 + 32767 - 2048
    need = len(lo_need) + len(hi_need)
    print('  pitch envelope: the whole extended range is %d entries, %d bytes' % (ext, ext * 8))
    print('  needed: pe %d..%d and %d..%d, %d entries, %d bytes' % (
        lo_need[0], lo_need[-1], hi_need[0], hi_need[-1], need, need * 8))
    print('    pe below %d: 2^t >= 2^31, so every nonzero period saturates' % lo_need[0])
    print('    pe above %d: 2^t < 2^-31, so every period gives 0' % hi_need[-1])
    need_set = set(lo_need) | set(hi_need)
    gaps = [pe for pe in list(range(lo_need[0], lo_need[-1] + 1)) + list(range(hi_need[0], hi_need[-1] + 1))
            if pe not in need_set]
    if gaps:
        failures.append('%d inputs inside the needed ranges are forced' % len(gaps))
    penv_ext = [(d.first, d.last) for d in EXTENDED if d.base == 'penv']
    if penv_ext != [(lo_need[0], lo_need[-1]), (hi_need[0], hi_need[-1])]:
        failures.append('the extended pitch envelope ranges %r aren\'t the needed ones' % penv_ext)
    cut_ext = 4 * (2048 - 128)
    print('  cutoff, x 128..2047 in four forms: %d entries, %d bytes, all kept' % (cut_ext, cut_ext * 8))
    total = need + cut_ext
    print('  extended set in all: %d entries, %d bytes' % (total, total * 8))

    # Write or compare
    files = render(tables, hashes)
    print()
    for rel, text in files.items():
        path = os.path.join(ROOT, rel)
        if check_only:
            try:
                with open(path) as f:
                    old = f.read()
            except OSError:
                old = None
            if old != text:
                failures.append('%s differs from the generator' % rel)
                print('%s: DIFFERS from what the generator writes' % rel)
            else:
                print('%s: matches' % rel)
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write(text)
            print('wrote %s' % rel)

    if failures:
        print('\nFAILED: ' + '; '.join(failures))
        return 1
    print('\nall checks pass')
    return 0


if __name__ == '__main__':
    sys.exit(main())
