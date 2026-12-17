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

For 0.5.0 (the extended tables and the `_or_libm` functions), after libtabby decided question
M1 and answered the questions below:

6. The spec at revision 3f0f978, §10.1 to §10.5: the trace now covering `exp2`, what geom 0.5.0
   provides, libtabby's builds, and §10.5's answers to the eight questions.
7. The spec's domain tool at 3f0f978, read and run on the reference Mac. It now also hashes
   the core ranges; all ten of its core hashes equal geom 0.4.0's pins.
8. The spec's new survive tool (a Python script with numpy and mpmath that checks whether a
   one-ulp difference reaches the player's pitch-envelope product or cutoff coefficients),
   read in full and run once on the reference Mac. Every cutoff difference it checks leaves the
   coefficients alone, and 31 neighbor pairs in the pitch envelope reach the product within
   periods of magnitude up to 2^25.

## Questions asked of the spec, with its answers

The questions as they were asked for 0.4.0, each followed by the answer from §10.5 at 3f0f978
and what geom 0.5.0 does with it.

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
   - *Answer:* the reference build called `exp2`; its player object imports no `pow`. The
     tables are right either way. *In 0.5.0:* the `_or_libm` functions call `exp2` through a
     volatile pointer. The libm option's ten functions keep calling `pow`, as in 0.4.0.
2. **The cutoff's rate factor.** §10.1 says the 2.x cutoff is multiplied by "the rate factor"
   and the 1.x one by the rate, then rounded to float, and §10.3 asks for a check at every rate
   4000..192000. Neither section gives the factor as a function of the rate. The generator
   proves the check only through equal doubles, which holds for every core cutoff entry; a
   differing entry fails it. The extended cutoff domain has 8 entries where `pow` differs
   (x = 794, 891, 1151, 1430, 1500, 1708 for c2; 658, 700 for c3) and 10 where `exp2` does,
   and those can't be checked until the factor is known.
   - *Answer:* 2.x uses rk = (float)rate times the float 0.0012169999536126852 in float
     arithmetic, stores (float)(rk × 2^(x C2)) for the normal range and (float)max(rk × 2^(x
     C3), 0.5) for the extended one. 1.x uses cb = (float)((2^(−x/24) × rate) × 0.001217) for
     the normal range, and for the extended range keeps c = max(cb × 2^(−x/120), 0.5) in double
     and stores three float filter coefficients from it and the resonance. *In 0.5.0:* the
     generator compares exactly those stored values at every rate, and for 1.x extended at
     every resonance. Every difference on the Mac and with glibc leaves them unchanged,
     including glibc's `exp2` at cut_120 x = 36.
3. **The periods.** "Every period the player can hold" is taken as 1..65535, from §10.2. Can
   the player hold a period of 0, or one above 65535 (after a slide, say)? The check and the
   M1 trim both depend on it.
   - *Answer:* periods are 32-bit signed integers and can be 0 or negative (period plus the
     vibrato and arpeggio offsets); Amiga-mode IT, S3M and MOD periods aren't clamped above.
     *In 0.5.0:* the generator checks every int32 period. A one-ulp difference does reach the
     product for large enough periods, so it finds the smallest period magnitude where it does
     and fails below §10.2's bounds. On the Mac that's 11,628,726 for the core table, equal to
     §10.2's figure, and 3,223,757 for the extended inputs. §10.2 gives 924,615 for those; the
     same neighbor method the survive tool uses, run over periods up to 2^25 with numpy, gives
     3,223,757 too, so §10.2's figure holds as a lower bound but isn't the first failing
     period. The extended pitch envelope now ends at pe 24832 rather than 13311: above it 2^t
     is below 2^-31, so even a period of −2^31 gives 0.
4. **Pins for the pitch envelope and the cutoff.** §10.3 item 4 asks for pins equal to the
   tool's hashes for the core domains, but the tool hashes the pitch envelope over
   pe -32768..32767 and the cutoff over x 0..2047, wider than the core tables. So only five
   pins (ln, sin, arpeggio, both resonance forms) can equal the tool's hashes. The generator
   reproduces all ten of the tool's hashes from its own values as a cross-check, and pins the
   core pitch envelope and cutoff tables with new hashes. Should the tool print the core
   ranges too, so libtabby can check those pins against it?
   - *Answer:* the domain tool now prints the core ranges too, and all ten equal geom's pins.
     Confirmed by running it.
5. **Table split.** §10.3's table lists the resonance as one 256-entry table and the cutoff as
   one 512-entry table. geom keeps them as two and four tables of 128, one per form, so each
   pin lines up with one of the tool's domains. Is that what libtabby expects to pin?
   - *Answer:* one table per form is fine; libtabby pins each table separately.
6. **Out of domain.** The spec doesn't say what an input outside a domain gives. geom returns
   a quiet NaN, with or without the libm option.
   - *Answer:* NaN stays for the ten functions. *In 0.5.0:* they're unchanged; the C library
     fallback is only in the `_or_libm` functions.
7. **The ln check.** The gain law adds integers to 20 ln n before truncating, and §10 doesn't
   give them, so the generator can't check a `log` difference against the player's state.
   There are none on the reference Mac, so nothing is lost today.
   - *Answer:* 2.x computes (int)(ln n × 20.0 + (double)(amp + level − 40)), 1.x
     (int)(20.0 × ln n + amp + level − 64.0 + 20.0) left to right, with amp 0..100 and the
     mixing level an integer. *In 0.5.0:* for any ln n that differs from the host's, the
     generator compares the gain under both laws for every amp 0..100 and level
     −32768..32767 (the level's full range isn't stated for MO3, so it takes 16 bits). No ln n
     differs on the Mac or with glibc.
8. **M1's option (a).** Trimmed, the pitch envelope still needs 34,046 entries (pe
   -22783..-1 and 2049..13311, about 272 KB), not a small table; with the cutoff's 7,680 it's
   41,726 entries, about 334 KB. The saturation end of that trim assumes a 32-bit `int`.
   - *Answer:* libtabby chose option (a) (decision 109), and restated the saturation end for
     int32: the first pe where 2^t ≥ 2^31. *In 0.5.0:* the extended set is pe −22783..−1 and
     2049..24832 plus x 128..2047 in four forms, 53,247 entries, 425,976 bytes, about 1.28
     times the 334 KB first quoted, because the period range grew.
