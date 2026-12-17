# Read log for the dtab module

The dtab module (`include/geom/dtab/`, `src/dtab/`, `scripts/gen_dtab_tables.py`,
`test/dtab/`) was written against section 10 of libtabby's player spec, at the spec's revision
3e0b5bd. The spec is a clean-room document: whoever writes from it reads only the spec and the
tools it names, never the player's source. This is everything that was read while writing the
module, in order. Nothing else from that project was opened, and no player source of any kind
was. Where the spec leaves something open, the question is at the end of this file and wasn't
looked up anywhere.

1. The player spec, §10.1 to §10.4 (the math library: the calls and their input domains, the
   trace of the reference Mac's libm, what geom provides, libtabby's math option).
2. The same spec, §11 and §12, which §10.3 points to for question M1 and which hold the
   checklist item for the math.
3. The spec's domain tool, which §10.2 and §10.3 name: a Python script that compares the host
   libm with 200-bit results over the domains and prints a sha256 per domain. Read in full,
   then run once on the reference Mac (macOS arm64, where mpmath was already installed) to get
   its ten hashes. Its output matched the table in §10.2.
4. A text search of the spec for "cutoff", "rate factor", "0.001217", "resonance", "period",
   "4000", "192000", "gain law" and "separation", looking for the multiplications that follow
   the cutoff and for the range of periods. The matching lines outside §10 were in §0, §2 (the
   field table rows for the channel count and the separation), §6.1, §6.6, §7 and §11, and
   none of them gives the cutoff's rate factor.
5. The spec's opening paragraph and §6.1 to §6.3 (output, pieces and call sizes, rate), read in
   case the rate section said how the filter constants follow the rate. It lists the filter
   constants among what the rate drives, without a formula.

## Questions the spec leaves open

1. **pow or exp2.** §10.1 says every `pow` call is a power of two, and §10.2's trace compares
   the correctly rounded values with Python's `math.pow`, which calls the C library's `pow`.
   Clang rewrites `pow(2.0, t)` as `exp2(t)` from -O1 up, and on macOS arm64 the two don't
   agree everywhere: in the core domains `pow` differs from the correctly rounded value at
   pe = 792, 1121, 1137 and r = 13 (resonance, c1), and `exp2` at pe = 320, 912, 1137; over the
   whole 16-bit pe range it's 77 inputs for `pow` and 36 for `exp2`. Which of the two did the
   reference renders' build call? The generator checks the player's state against both, and
   both pass, so the tables are right either way. It matters for what the libm option means
   and for M1's option (b). geom's libm option calls `pow` through a volatile pointer, so it's
   always `pow`.
2. **The cutoff's rate factor.** §10.1 says the 2.x cutoff is multiplied by "the rate factor"
   and the 1.x one by the rate, then rounded to float, and §10.3 asks for a check at every rate
   4000..192000. Neither section gives the factor as a function of the rate. The generator
   proves the check only through equal doubles, which holds for every core cutoff entry; a
   differing entry fails it. The extended cutoff domain has 8 entries where `pow` differs
   (x = 794, 891, 1151, 1430, 1500, 1708 for c2; 658, 700 for c3) and 10 where `exp2` does,
   and those can't be checked until the factor is known.
3. **The periods.** "Every period the player can hold" is taken as 1..65535, from §10.2. Can
   the player hold a period of 0, or one above 65535 (after a slide, say)? The check and the
   M1 trim both depend on it.
4. **Pins for the pitch envelope and the cutoff.** §10.3 item 4 asks for pins equal to the
   tool's hashes for the core domains, but the tool hashes the pitch envelope over
   pe -32768..32767 and the cutoff over x 0..2047, wider than the core tables. So only five
   pins (ln, sin, arpeggio, both resonance forms) can equal the tool's hashes. The generator
   reproduces all ten of the tool's hashes from its own values as a cross-check, and pins the
   core pitch envelope and cutoff tables with new hashes. Should the tool print the core
   ranges too, so libtabby can check those pins against it?
5. **Table split.** §10.3's table lists the resonance as one 256-entry table and the cutoff as
   one 512-entry table. geom keeps them as two and four tables of 128, one per form, so each
   pin lines up with one of the tool's domains. Is that what libtabby expects to pin?
6. **Out of domain.** The spec doesn't say what an input outside a domain gives. geom returns
   a quiet NaN, with or without the libm option.
7. **The ln check.** The gain law adds integers to 20 ln n before truncating, and §10 doesn't
   give them, so the generator can't check a `log` difference against the player's state.
   There are none on the reference Mac, so nothing is lost today.
8. **M1's option (a).** Trimmed, the pitch envelope still needs 34,046 entries (pe
   -22783..-1 and 2049..13311, about 272 KB), not a small table; with the cutoff's 7,680 it's
   41,726 entries, about 334 KB. The saturation end of that trim assumes a 32-bit `int`.
