#!/usr/bin/env python3
"""Rewrites a project's C and C++ files from geom 2's names and includes to those of geom 3,
samebits and goalmath. docs/migrating-3.md has the same table in prose.

    python3 -I scripts/migrate3.py [--dry-run] FOLDER [FOLDER ...]

It changes the files in place: .c .h .cc .cpp .cxx .hh .hpp .hxx .inl .inc .ipp .m .mm. Folders
named local, .git, _deps or beginning with build are left alone wherever they are, and so are
symbolic links. --dry-run prints every line it would change and writes nothing. Running it a second
time changes nothing.

Names are matched as whole prefixes, in comments and strings too, so geom_f64_ becomes sb_f64_
wherever it begins a word. A project that has functions of its own beginning with geom_fx_,
geom_f64_ or geom_gf_ gets those renamed as well.

A file that uses the float functions gets #include "samebits/samebits.h" if it has no include of
that already, since geom/geom.h doesn't bring it in.

Build files (CMakeLists.txt, *.cmake, Makefile, *.mk, *.gn, meson.build) and shell scripts aren't
changed. The lines in them that mention something geom 3 doesn't have are listed at the end, with
the lines in the C files that need a person to look at them.
"""
import argparse
import io
import os
import re
import stat
import sys

SOURCE_EXT = ('.c', '.h', '.cc', '.cpp', '.cxx', '.hh', '.hpp', '.hxx', '.inl', '.inc', '.ipp', '.m', '.mm')
BUILD_NAMES = ('CMakeLists.txt', 'Makefile', 'makefile', 'GNUmakefile', 'meson.build')
BUILD_EXT = ('.cmake', '.mk', '.gn', '.gni', '.sh')

HEADERS = {
    'geom/trig.h': 'samebits/samebits.h',
    'geom/exp.h': 'samebits/samebits.h',
    'geom/fx/fx.h': 'samebits/fx.h',
    'geom/f64/f64.h': 'samebits/f64.h',
    'geom/gamefloat/gamefloat.h': 'goalmath/goalmath.h',
}
for _h in ('types', 'float', 'vec', 'mat', 'quat', 'trig', 'units'):
    HEADERS['geom/gamefloat/%s.h' % _h] = 'goalmath/%s.h' % _h

FLOAT_FUNCTIONS = 'sinf|cosf|sincosf|tanf|atanf|atan2f|asinf|acosf|exp2f'

NAMES = [(re.compile(p), r) for p, r in (
    (r'\bgeom_gf_', 'gm_'),
    (r'\bGEOM_GF_', 'GM_'),
    (r'\bGeomGf(?=[A-Z])', 'Gm'),
    (r'\bgeom_fx_', 'sb_fx_'),
    (r'\bGEOM_FX(?=_|\b)', 'SB_FX'),
    (r'\bgeom_f64_', 'sb_f64_'),
    (r'\bGEOM_F64(?=_|\b)', 'SB_F64'),
    (r'\bgeom_(%s)\b' % FLOAT_FUNCTIONS, r'sb_\1'),
    (r'\bGEOM_(PI|TAU|HALF_PI)\b', r'SB_\1'),
)]
# header paths, in #include lines and in comments
HEADER_RE = re.compile(r'(?<![\w])(%s)(?![\w])' % '|'.join(re.escape(h) for h in sorted(HEADERS, key=len, reverse=True)))

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]')
IF_RE = re.compile(r'^\s*#\s*(if|ifdef|ifndef)\b')
ENDIF_RE = re.compile(r'^\s*#\s*endif\b')

NEEDS_FLOAT = re.compile(r'\bsb_(%s|version)\b|\bSB_(PI|TAU|HALF_PI|F32_REVISION|VERSION\w*)\b' % FLOAT_FUNCTIONS)
CORE_NAME = re.compile(r'\bGeom(Vec3|Vec4|Quat|Mat4|Aabb|Sphere|Plane|Tri|Ray|Segment)\b|\bGEOM_STATIC_ASSERT\b')

NOTES = (
    (re.compile(r'\bGEOM_GAMEFLOAT\b'), "GEOM_GAMEFLOAT is gone: goalmath has no option, so the condition can go"),
    (re.compile(r'\bGEOM_F32_REVISION\b'), 'GEOM_F32_REVISION covers only what is left in geom; compare SB_F32_REVISION too'),
    (re.compile(r'\bgeom_\s*##'), 'a name put together with ##; check what it makes'),
)
BUILD_NOTE = re.compile(
    r'\bGEOM_(GAMEFLOAT|FX|F64|GF_VECTORS)\b|geom/(gamefloat|fx|f64|trig\.h|exp\.h)|src/(gamefloat|fx|f64)/|src/(trig|exp)\.c\b')


def skipped_dir(name):
    return name in ('local', '.git', '_deps') or name.startswith('build')


def include_of(line):
    m = INCLUDE_RE.match(line)
    return m.group(2) if m else None


def split_lines(text):
    """The lines with their ends. str.splitlines would also split at bytes that are part of a UTF-8
    character once they're read as latin-1."""
    return list(io.StringIO(text, newline=''))


def rename(line):
    for pattern, new in NAMES:
        line = pattern.sub(new, line)
    return HEADER_RE.sub(lambda m: HEADERS[m.group(1)], line)


def add_include(lines, eol):
    """Puts the samebits include after geom/geom.h's, or else before the least nested include.
    Returns the index of the new line, or None when the file has no include to go by."""
    depth, best = 0, None
    for i, line in enumerate(lines):
        name = include_of(line)
        if name == 'geom/geom.h':
            quote = INCLUDE_RE.match(line).group(1)
            where = i + 1
            break
        if name is not None and (best is None or depth < best[0]):
            best = (depth, i, INCLUDE_RE.match(line).group(1))
        if IF_RE.match(line):
            depth += 1
        elif ENDIF_RE.match(line):
            depth -= 1
    else:
        if best is None:
            return None
        where, quote = best[1], '"'
    text = '#include <samebits/samebits.h>' if quote == '<' else '#include "samebits/samebits.h"'
    if where and not lines[where - 1].endswith('\n'):
        lines[where - 1] += eol
    lines.insert(where, text + eol)
    return where


def migrate(text):
    """The new text, the changes as (line number, old, new), and the notes as (line number, text).
    Line numbers are the old file's for changes and the new file's for notes."""
    eol = '\r\n' if '\r\n' in text else '\n'
    old = split_lines(text)
    had_gamefloat = any((include_of(l) or '').startswith('geom/gamefloat/') for l in old)
    lines, changes, seen = [], [], set()
    depth = 0
    for n, line in enumerate(old, 1):
        new = rename(line)
        name = include_of(new)
        if name == 'samebits/samebits.h' and depth in seen and new != line:
            # geom/trig.h and geom/exp.h are one header now
            changes.append((n, line, None))
            continue
        if name == 'samebits/samebits.h':
            seen.add(depth)
        if IF_RE.match(line):
            depth += 1
        elif ENDIF_RE.match(line):
            seen.discard(depth)
            depth -= 1
        if new != line:
            changes.append((n, line, new))
        lines.append(new)
    body = ''.join(lines)
    notes = []
    if changes and NEEDS_FLOAT.search(body) and not any(include_of(l) == 'samebits/samebits.h' for l in lines):
        at = add_include(lines, eol)
        if at is None:
            notes.append((1, 'uses samebits\'s float functions and has no #include to put samebits/samebits.h beside'))
        else:
            changes.append((at + 1, None, lines[at]))
    if had_gamefloat and CORE_NAME.search(body) and not any((include_of(l) or '').startswith('geom/') for l in lines):
        notes.append((1, 'uses geom\'s own types, which the gamefloat headers brought in; include geom/types.h, '
                         'or use GM_STATIC_ASSERT'))
    for n, line in enumerate(lines, 1):
        notes += [(n, note) for pattern, note in NOTES if pattern.search(line)]
    return ''.join(lines), changes, notes


def files_under(folder):
    if os.path.isfile(folder):
        yield folder
        return
    for root, dirs, names in os.walk(folder):
        dirs[:] = sorted(d for d in dirs if not skipped_dir(d))
        for name in sorted(names):
            path = os.path.join(root, name)
            if not os.path.islink(path) and os.path.isfile(path):
                yield path


def write(path, text):
    """Replaces the file in one step, keeping its permissions."""
    temp = path + '.migrate3'
    with open(temp, 'w', encoding='latin-1', newline='') as f:
        f.write(text)
    os.chmod(temp, stat.S_IMODE(os.stat(path).st_mode))
    os.replace(temp, path)


def main():
    ap = argparse.ArgumentParser(description='Renames geom 2 names in C and C++ files for geom 3, samebits and goalmath.')
    ap.add_argument('folder', nargs='+')
    ap.add_argument('--dry-run', action='store_true', help='list the changes and write nothing')
    args = ap.parse_args()
    for folder in args.folder:
        if not os.path.exists(folder):
            sys.exit('migrate3: no such folder: %s' % folder)
    changed = total = 0
    todo = []
    for folder in args.folder:
        for path in files_under(folder):
            base = os.path.basename(path)
            source = base.lower().endswith(SOURCE_EXT)
            build = base in BUILD_NAMES or base.endswith(BUILD_EXT)
            if not source and not build:
                continue
            # latin-1 maps every byte to a character and back, whatever the file's encoding is
            with open(path, encoding='latin-1', newline='') as f:
                text = f.read()
            if build:
                todo += ['%s:%d: %s' % (path, n, line.strip()) for n, line in enumerate(split_lines(text), 1)
                         if BUILD_NOTE.search(line)]
                continue
            new, changes, notes = migrate(text)
            todo += ['%s:%d: %s' % (path, n, note) for n, note in notes]
            if not changes:
                continue
            changed += 1
            total += len(changes)
            if args.dry_run:
                for n, a, b in changes:
                    print('%s:%d' % (path, n))
                    if a is not None:
                        print('  - ' + a.rstrip('\r\n'))
                    if b is not None:
                        print('  + ' + b.rstrip('\r\n'))
            else:
                write(path, new)
                print('%s: %d lines' % (path, len(changes)))
    print('%s %d lines in %d files' % ('would change' if args.dry_run else 'changed', total, changed))
    if todo:
        print('\nto do by hand:')
        for line in todo:
            print('  ' + line)
    return 0


if __name__ == '__main__':
    sys.exit(main())
